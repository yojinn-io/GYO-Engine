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
#include "engine/base/Assert.hpp"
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
#include <variant>
#include <vector>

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
void HashPick(K::Hasher& h, const RingPick& v) {
    HashValue(h, v.place);
    HashValue(h, v.keeper);
    HashValue(h, v.keptSince);
    HashFlag(h, v.at.has_value());
    if (v.at) HashPlace(h, *v.at);
    HashValue(h, v.lookedSince);
    HashValue(h, v.tries);
    HashFlag(h, v.setOut);
    HashValue(h, v.restUntil);
    HashValue(h, v.restYaw);
}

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
    HashFlag(h, v.pick.has_value());
    if (v.pick) HashPick(h, *v.pick);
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

// When a rest that begins now is over.
std::uint64_t RestEnd(const double least, const double most, const K::EntityId monster, const std::uint64_t now, const std::uint64_t stepNanos) {
    return now + sim::TicksFor(sim::DrawnSeconds(least, most, monster, now), stepNanos);
}
// ... of its patrol's: as long as its route says, if that does.
std::uint64_t RestEnd(const std::optional<PatrolRoute>& route, const Resting& resting) {
    const sim::Rest& rest = resting.rest;
    const bool own = route && route->restSeconds;
    return RestEnd(own ? *route->restSeconds : rest.seconds, own ? route->restToSeconds : rest.toSeconds, resting.monster, resting.now, resting.stepNanos);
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

// Where a place may be: from from to to away from about over the ground, at least least from where the monster stands, and
// at the end of a way from start no longer than way.
struct Bounds final {
    Math::Vec3 about{};
    float from = 0.0F;
    float to = 0.0F;
    float least = 0.0F;
    float way = 0.0F;
    Math::Vec3 start{};
    // How far from start its way may begin.
    Nav::SearchReach startReach{};
};

// A post's way is from home, not from where it stands: two ways one after another would lead it around into the next room.
// (A point may be over the floor its monster drops to.)
Bounds BoundsOf(const sim::Wander& wander, const Math::Vec3& home, const float height) {
    return {.about = home, .to = wander.radius, .least = wander.least, .way = wander.way, .start = home, .startReach = {kNearPlace, height}};
}
// A pick's is the one it walks. From outside the ring it has to come to it first, however far that is.
Bounds BoundsOf(const sim::RingPlace& ring, const Math::Vec3& about, const Math::Vec3& feet, const Nav::NavMesh& surface) {
    const float outside = std::max(OverGround(feet, about) - ring.to, 0.0F);
    return {.about = about, .from = ring.from, .to = ring.to, .least = ring.least, .way = ring.way + outside, .start = feet, .startReach = ReachOfEnds(surface)};
}

// A place in the ring, as likely in any part of it as in another as large. Drawn from the monster and the step, not by a
// generator (as sim::DrawnSeconds).
Math::Vec3 DrawnPlace(const Bounds& bounds, const K::EntityId monster, const std::uint64_t tick) {
    std::uint64_t state = sim::MixBits(sim::MixBits(monster) + tick);
    const double inside = static_cast<double>(bounds.from) * bounds.from / (static_cast<double>(bounds.to) * bounds.to);
    const auto away = bounds.to * static_cast<float>(std::sqrt(inside + (1.0 - inside) * sim::ShareOf(sim::NextRandom(state))));
    const auto turn = static_cast<float>(2.0 * std::numbers::pi * sim::ShareOf(sim::NextRandom(state)));
    return {bounds.about.x + away * std::cos(turn), bounds.about.y, bounds.about.z + away * std::sin(turn)};
}

// How near a way comes to place over the ground: between its corners it may be nearer than at any of them.
float NearestOnWay(const std::vector<Math::Vec3>& corners, const Math::Vec3& place) {
    float nearest = OverGround(corners.front(), place);
    for (std::size_t i = 1; i < corners.size(); ++i) {
        const Math::Vec3& from = corners[i - 1];
        const Math::Vec3 stretch = corners[i] - from, off = place - from;
        const float squared = stretch.x * stretch.x + stretch.z * stretch.z;
        const float along = squared > 0.0F ? std::clamp((off.x * stretch.x + off.z * stretch.z) / squared, 0.0F, 1.0F) : 0.0F;
        nearest = std::min(nearest, OverGround(from + stretch * along, place));
    }
    return nearest;
}

// Whether a way comes nearer to the middle than its places may be. One that begins in there may, but no nearer than it began.
bool CutsInside(const Nav::Path& way, const Bounds& bounds) {
    const float mayBe = std::min(bounds.from, OverGround(way.points.front(), bounds.about));
    return NearestOnWay(way.points, bounds.about) < mayBe;
}

// Who looks for a post, or for the place its brain has it pick.
struct Seeker final {
    std::uint64_t since = 0;
    K::EntityId monster = 0;
    const Nav::NavMesh* surface = nullptr;
    bool picks = false;
    Bounds bounds{};
    Math::Vec3 home{};
    bool atHome = false;
    Math::Vec3 feet{};
    float height = 0.0F;
};

// Draws one place. nullopt: it will not do.
Nav::NavigationResult<std::optional<Math::Vec3>> DrawPost(const Seeker& seeker, const Area* const area, Nav::PathSearch& search, const std::uint64_t now) {
    using Post = std::optional<Math::Vec3>;
    const Nav::NavMesh& surface = *seeker.surface;
    const Bounds& bounds = seeker.bounds;
    auto stands = Nav::NearestPoint(surface, DrawnPlace(bounds, seeker.monster, now), {kAsideMetres, seeker.height});
    if (!stands) return Base::Err(std::move(stands).error());
    if (!*stands || OverGround(**stands, seeker.feet) < bounds.least) return Post{};
    if (const float away = OverGround(**stands, bounds.about); away < bounds.from || away > bounds.to) return Post{};
    const auto from = Nav::NearestPoint(surface, bounds.start, bounds.startReach);
    if (!from) return Base::Err(from.error());
    if (!*from) return Post{};
    const auto way = Nav::FindPath(surface, search, **from, **stands, ReachOfEnds(surface), {.maxPolygons = kPostPolygons});
    if (!way) return Base::Err(way.error());
    if (way->end != Nav::PathEnd::Goal || way->length > bounds.way) return Post{};
    if (CutsInside(*way, bounds)) return Post{};
    // As high as its feet are as it walks there: an area that begins at the floor holds who stands on it.
    const Math::Vec3 feet{0.0F, StandingGap(), 0.0F};
    if (area != nullptr && !std::ranges::all_of(way->points, [&](const Math::Vec3& corner) { return area->Holds(corner + feet); })) return Post{};
    return *stands;
}

// It found none: it goes home, or, there, stays until its rest is over (KeepResting). A pick is where it stands then, so it
// is there at once and looks about once more.
void GiveUp(MonsterPatrol& patrol, const Seeker& seeker) {
    if (seeker.picks) {
        patrol.pick->at = seeker.feet;
        return;
    }
    patrol.postState = seeker.atHome ? PostState::Nowhere : PostState::Known;
    if (!seeker.atHome) patrol.post = seeker.home;
}

// What a place is about (nullopt: it knows of nobody).
std::optional<Math::Vec3> CentreOf(const sim::RingPlace& ring, const MonsterBrain& mind) {
    switch (ring.about) {
        case sim::RingCentre::LastKnown: return mind.lastKnown;
    }
    GYO_ASSERT(false && "every centre is above");
    return std::nullopt;
}

using Seekers = K::Query<K::Write<MonsterPatrol>, K::Read<MonsterBrain>, K::Read<MonsterRoute>, K::Read<MonsterBody>, K::Read<MonsterHealth>, K::Read<CharacterKindId>>;

// One place of one monster a step, whoever they are: a look costs as much as a way.
K::SystemResult PickPosts(Seekers seekers, Areas areas, K::Res<WalkableGround> ground, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                          K::Local<Nav::PathSearch> search) {
    const std::uint64_t now = tick->value;
    if (!IsPlaying(*info, now)) return {};
    std::optional<Seeker> first;
    seekers.ForEach([&](const K::EntityId id, K::Mut<MonsterPatrol> patrol, const MonsterBrain& mind, const MonsterRoute& route, const MonsterBody& body,
                        const MonsterHealth& health, const CharacterKindId& kindId) {
        const std::optional<RingPick>& pick = patrol.Read().pick;
        const bool picks = pick && !pick->at;
        if (!health.Alive() || (!picks && patrol.Read().postState != PostState::Looking)) return;
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        const float height = sim::BodyHeight(kind.bodySize, false);
        // (Who has no legs has no brain that rests: ParseMonsterSpawn.)
        const Nav::NavMesh* const surface = SurfaceFor(*ground, {height, kind.bodySize.radius}, kind.movementAbility->stepHeight);
        Seeker seeker{.since = picks ? pick->lookedSince : patrol.Read().lookedSince, .monster = id, .surface = surface, .picks = picks, .home = mind.home,
                      .atHome = HasArrived(route, body.feet, height, mind.home), .feet = body.feet, .height = height};
        if (surface == nullptr) return GiveUp(patrol.Get(), seeker);
        const sim::Brain& brain = rules->brains[mind.brain];
        if (picks) {
            const sim::RingPlace& ring = brain.places[pick->place];
            // As it is known now: it may have heard somebody elsewhere since it began to look.
            const std::optional<Math::Vec3> about = CentreOf(ring, mind);
            if (!about) return GiveUp(patrol.Get(), seeker);
            seeker.bounds = BoundsOf(ring, *about, body.feet, *surface);
        } else {
            seeker.bounds = BoundsOf(*brain.wander, mind.home, height);
        }
        if (!first || std::tie(seeker.since, seeker.monster) < std::tie(first->since, first->monster)) first = seeker;
    });
    if (!first) return {};
    auto post = DrawPost(*first, AreaAt(areas, first->home), *search, now);
    if (!post) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a monster's post: " + Base::Describe(post.error())));
    MonsterPatrol& patrol = *seekers.GetMut<MonsterPatrol>(first->monster);
    if (!*post) {
        if (++(first->picks ? patrol.pick->tries : patrol.tries) == kMostPostTries) GiveUp(patrol, *first);
    } else if (first->picks) {
        patrol.pick->at = **post;
    } else {
        patrol.post = **post;
        patrol.postState = PostState::Known;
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

void TendPick(K::Mut<MonsterPatrol>& patrol, const Picking& picking) {
    const sim::BrainDecision& decision = picking.decision;
    if (const std::optional<RingPick>& pick = patrol.Read().pick) {
        const bool left = sim::CameTo(picking.brain, decision.standing, pick->keeper) != pick->keptSince;
        const bool usedUp = pick->setOut && picking.there && decision.begins;
        if (left || usedUp) patrol->pick.reset();
    }
    const std::uint32_t keeper = sim::KeeperOf(picking.brain, decision.standing);
    const auto lookFor = [&](const std::uint32_t place) {
        return RingPick{.place = place, .keeper = keeper, .keptSince = *sim::CameTo(picking.brain, decision.standing, keeper), .lookedSince = picking.now};
    };
    const auto* const rest = std::get_if<sim::Rest>(&decision.action);
    if (rest != nullptr && rest->next && decision.begins) {
        RingPick pick = lookFor(*rest->next);
        pick.restUntil = RestEnd(rest->seconds, rest->toSeconds, picking.monster, picking.now, picking.stepNanos);
        // From the way to where somebody was, whichever way it came. Right there no way leads to it.
        const std::optional<Math::Vec3> about = CentreOf(picking.brain.places[pick.place], picking.mind);
        const bool aside = about && OverGround(picking.feet, *about) > sim::kArriveMetres;
        pick.restYaw = aside ? sim::YawTo(picking.feet, *about).value_or(picking.yaw) : picking.yaw;
        patrol->pick = pick;
    }
    const auto* const goes = std::get_if<sim::GoTo>(&decision.action);
    if (goes != nullptr && goes->place == sim::BrainPlace::Picked) {
        const std::optional<RingPick>& pick = patrol.Read().pick;
        if (!pick || pick->place != goes->picked || pick->keeper != keeper) patrol->pick = lookFor(goes->picked);
        if (!patrol.Read().pick->setOut) patrol->pick->setOut = true;
    }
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
