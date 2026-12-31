#include "object_fps_pvp/world/MonsterPatrol.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/sim/SplitMix64.hpp"
#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <tuple>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace Nav = GYO::Engine::Navigation;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

namespace {

void HashPlace(K::Hasher& h, const Math::Vec3& v) {
    for (const float value : {v.x, v.y, v.z}) HashValue(h, value);
}
void HashFlag(K::Hasher& h, const bool v) { HashValue(h, static_cast<std::uint8_t>(v ? 1 : 0)); }

} // namespace

void HashValue(K::Hasher& h, const MonsterHabits& v) {
    HashValue(h, static_cast<std::uint64_t>(v.behaviours.to_ullong()));
    HashFlag(h, v.route.has_value());
    if (!v.route) return;
    HashValue(h, static_cast<std::uint64_t>(v.route->points.size()));
    for (const PatrolPoint& point : v.route->points) HashPlace(h, point.at);
    HashValue(h, static_cast<std::uint8_t>(v.route->atEnd));
    HashFlag(h, v.route->restSeconds.has_value());
    HashValue(h, v.route->restSeconds.value_or(0.0));
    HashValue(h, v.route->restToSeconds);
}

void HashValue(K::Hasher& h, const MonsterPatrol& v) {
    HashValue(h, v.point);
    HashPlace(h, v.post);
    HashValue(h, v.stop);
    HashFlag(h, v.back);
    HashFlag(h, v.setOut);
    HashValue(h, v.restUntil);
    HashValue(h, v.restYaw);
    HashFlag(h, v.restedAt.has_value());
    if (v.restedAt) HashPlace(h, *v.restedAt);
    HashValue(h, static_cast<std::uint8_t>(v.postState));
    HashValue(h, v.lookedSince);
    HashValue(h, v.tries);
}

namespace {

using sim::OverGround;

// How far aside of the place it drew it may stand instead.
constexpr float kAsideMetres = 1.0F;
// How many polygons one look for a post may look at: past it the place is too far around, and a step takes no longer on a
// large map than on a small one.
constexpr std::uint32_t kPostPolygons = 256;
// How many places it draws before it gives up.
constexpr std::uint32_t kMostPostTries = 8;

std::uint64_t RestEnd(const std::optional<PatrolRoute>& route, const Resting& resting) {
    const sim::Rest& rest = resting.rest;
    const bool own = route && route->restSeconds;
    const double seconds = sim::DrawnSeconds(own ? *route->restSeconds : rest.seconds, own ? route->restToSeconds : rest.toSeconds, resting.monster, resting.now);
    return resting.now + sim::TicksFor(seconds, resting.stepNanos);
}

void LookForPost(MonsterPatrol& patrol, const std::uint64_t now) {
    patrol.postState = PostState::Looking;
    patrol.lookedSince = now;
    patrol.tries = 0;
}

// The stop after the one it is at.
void NextStop(MonsterPatrol& patrol, const PatrolRoute& route, const Math::Vec3& home) {
    const auto last = static_cast<std::uint32_t>(route.points.size());
    if (route.atEnd == PatrolEnd::Loop) {
        patrol.stop = patrol.stop == last ? 0 : patrol.stop + 1;
    } else {
        if (patrol.stop == last) patrol.back = true;
        if (patrol.stop == 0) patrol.back = false;
        patrol.stop = patrol.back ? patrol.stop - 1 : patrol.stop + 1;
    }
    patrol.post = patrol.stop == 0 ? home : route.points[patrol.stop - 1].at;
}

// A place within radius of home over the ground, as likely in any part of it as in another as large. Drawn from the monster
// and the step, not by a generator (as sim::DrawnSeconds).
Math::Vec3 DrawnPlace(const Math::Vec3& home, const float radius, const K::EntityId monster, const std::uint64_t tick) {
    std::uint64_t state = sim::MixBits(sim::MixBits(monster) + tick);
    const auto away = radius * static_cast<float>(std::sqrt(sim::ShareOf(sim::NextRandom(state))));
    const auto turn = static_cast<float>(2.0 * std::numbers::pi * sim::ShareOf(sim::NextRandom(state)));
    return {home.x + away * std::cos(turn), home.y, home.z + away * std::sin(turn)};
}

// Who looks for a post.
struct Seeker final {
    std::uint64_t since = 0;
    K::EntityId monster = 0;
    const Nav::NavMesh* surface = nullptr;
    const sim::Wander* wander = nullptr;
    Math::Vec3 home{};
    Math::Vec3 feet{};
    float height = 0.0F;
};

// Draws one place. nullopt: it will not do. The way is from home, not from where it stands: two ways one after another would
// lead it around into the next room.
Nav::NavigationResult<std::optional<Math::Vec3>> DrawPost(const Seeker& seeker, const Area* const area, Nav::PathSearch& search, const std::uint64_t now) {
    using Post = std::optional<Math::Vec3>;
    const Nav::NavMesh& surface = *seeker.surface;
    auto stands = Nav::NearestPoint(surface, DrawnPlace(seeker.home, seeker.wander->radius, seeker.monster, now), {kAsideMetres, seeker.height});
    if (!stands) return Base::Err(std::move(stands).error());
    if (!*stands || OverGround(**stands, seeker.home) > seeker.wander->radius || OverGround(**stands, seeker.feet) < seeker.wander->least) return Post{};
    // A point may be over the floor its monster drops to.
    const auto from = Nav::NearestPoint(surface, seeker.home, {kNearPlace, seeker.height});
    if (!from) return Base::Err(from.error());
    if (!*from) return Post{};
    const auto way = Nav::FindPath(surface, search, **from, **stands, ReachOfEnds(surface), {.maxPolygons = kPostPolygons});
    if (!way) return Base::Err(way.error());
    if (way->end != Nav::PathEnd::Goal || way->length > seeker.wander->way) return Post{};
    // As high as its feet are as it walks there: an area that begins at the floor holds who stands on it.
    const Math::Vec3 feet{0.0F, StandingGap(), 0.0F};
    if (area != nullptr && !std::ranges::all_of(way->points, [&](const Math::Vec3& corner) { return area->Holds(corner + feet); })) return Post{};
    return *stands;
}

using Seekers = K::Query<K::Write<MonsterPatrol>, K::Read<MonsterBrain>, K::Read<MonsterRoute>, K::Read<MonsterBody>, K::Read<MonsterHealth>, K::Read<CharacterKindId>>;

// One place of one monster a step, whoever they are: a look costs as much as a way.
K::SystemResult PickPosts(Seekers seekers, Areas areas, K::Res<WalkableGround> ground, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                          K::Local<Nav::PathSearch> search) {
    const std::uint64_t now = tick->value;
    if (!IsPlaying(*info, now)) return {};
    std::optional<Seeker> first;
    // It found none: it goes home, or, there, stays until its rest is over (KeepResting).
    const auto givesUp = [](MonsterPatrol& patrol, const bool atHome, const Math::Vec3& home) {
        patrol.postState = atHome ? PostState::Nowhere : PostState::Known;
        if (!atHome) patrol.post = home;
    };
    const auto atHome = [](const MonsterRoute& route, const Math::Vec3& feet, const float height, const Math::Vec3& home) { return HasArrived(route, feet, height, home); };
    seekers.ForEach([&](const K::EntityId id, K::Mut<MonsterPatrol> patrol, const MonsterBrain& mind, const MonsterRoute& route, const MonsterBody& body,
                        const MonsterHealth& health, const CharacterKindId& kindId) {
        if (!health.Alive() || patrol.Read().postState != PostState::Looking) return;
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        const float height = sim::BodyHeight(kind.bodySize, false);
        // (Who has no legs has no brain that rests: ParseMonsterSpawn.)
        const Nav::NavMesh* const surface = SurfaceFor(*ground, {height, kind.bodySize.radius}, kind.movementAbility->stepHeight);
        if (surface == nullptr) return givesUp(patrol.Get(), atHome(route, body.feet, height, mind.home), mind.home);
        const Seeker seeker{patrol.Read().lookedSince, id, surface, &*rules->brains[mind.brain].wander, mind.home, body.feet, height};
        if (!first || std::tie(seeker.since, seeker.monster) < std::tie(first->since, first->monster)) first = seeker;
    });
    if (!first) return {};
    auto post = DrawPost(*first, AreaAt(areas, first->home), *search, now);
    if (!post) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a monster's post: " + Base::Describe(post.error())));
    MonsterPatrol& patrol = *seekers.GetMut<MonsterPatrol>(first->monster);
    if (*post) {
        patrol.post = **post;
        patrol.postState = PostState::Known;
    } else if (++patrol.tries == kMostPostTries) {
        givesUp(patrol, atHome(*seekers.Get<MonsterRoute>(first->monster), first->feet, first->height, first->home), first->home);
    }
    return {};
}

} // namespace

void BeginRest(MonsterPatrol& patrol, const std::optional<PatrolRoute>& route, const Resting& resting) {
    patrol.restUntil = RestEnd(route, resting);
    // Resting again where it did it looks about from the same way as then: from how it stood each time, it would turn on and on.
    const bool again = patrol.restedAt && OverGround(*patrol.restedAt, resting.feet) <= sim::kArriveMetres;
    if (resting.atHome) {
        patrol.restYaw = resting.homeYaw;
    } else if (!again) {
        patrol.restYaw = resting.yaw;
    }
    if (!again) patrol.restedAt = resting.feet;
    if (!std::exchange(patrol.setOut, false)) return;
    if (route) {
        NextStop(patrol, *route, resting.home);
    } else {
        LookForPost(patrol, resting.now);
    }
}

void KeepResting(MonsterPatrol& patrol, const std::optional<PatrolRoute>& route, const Resting& resting) {
    if (patrol.postState != PostState::Nowhere || resting.now < patrol.restUntil) return;
    patrol.restUntil = RestEnd(route, resting);
    LookForPost(patrol, resting.now);
}

void RegisterMonsterPatrols(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<MonsterHabits>({.name = "MonsterHabits"});
    A::AuthorityEntry(setup).Component<MonsterPatrol>("MonsterPatrol", {.rollback = A::RollbackChoice::NoRollback});
    // A writer of decision data that does not roll back: never resimulated (as SpawnMonsters).
    K::SystemOptions pick = FixedSystem(std::string(PickPostsSystem::kName), std::string(O::DefaultSchedules::update), {ThinkMonstersSystem{}}, Networked(setup));
    pick.mounts.front().before = {RouteMonstersSystem{}};
    RB::RollbackEntry(setup).SkipDuringResimulation(pick);
    r.AddSystem<&PickPosts>(std::move(pick));
}

} // namespace object_fps_pvp::world
