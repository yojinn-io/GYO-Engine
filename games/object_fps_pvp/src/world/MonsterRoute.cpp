#include "object_fps_pvp/world/MonsterRoute.hpp"

#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <tuple>
#include <utility>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace Nav = GYO::Engine::Navigation;
namespace RB = GYO::Engine::Rollback;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const MonsterRoute& v) {
    const auto place = [&](const Math::Vec3& at) {
        for (const float value : {at.x, at.y, at.z}) HashValue(h, value);
    };
    HashValue(h, static_cast<std::uint8_t>(v.kind));
    place(v.goal);
    HashValue(h, static_cast<std::uint64_t>(v.corners.size()));
    for (const Math::Vec3& corner : v.corners) place(corner);
    HashValue(h, v.next);
    HashValue(h, v.foundTick);
    HashValue(h, static_cast<std::uint8_t>(v.waitsSince ? 1 : 0));
    HashValue(h, v.waitsSince.value_or(0));
}

namespace {

using sim::OverGround;

// How near a corner it turns to the next, and its way's end is the end: more than a step of it, less than its arrival.
constexpr float kCornerMetres = 0.1F;
// How far the place may move before its way is looked for again: a runner has gone that far in a sixth of a second.
constexpr float kGoalMoved = 0.5F;
// How far it may be from its way: others push it a little all the time.
constexpr float kOffWay = 1.0F;
// Held on its way for so long, it looks for another, not more often than so. (A brain gives up later than that.)
constexpr double kHeldSeconds = 0.25;
constexpr double kLeastAgeSeconds = 1.0;
// How far over the ground a place off the surface is still the place: who stands at a wall is nearer to it than the
// monster can be. And how far one is still worth going near.
constexpr float kAtPlace = 0.5F;
constexpr float kNearPlace = 2.0F;
// One stopped by the search's limit is looked for again at its end, and gone on only if the new end is this much nearer.
constexpr float kNearer = 0.5F;
// What the shortest search counts as, in polygons: finding the surface at both ends costs something too.
constexpr std::uint32_t kLeastSearch = 64;

bool Same(const Math::Vec3& a, const Math::Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
bool OnFloorOf(const Math::Vec3& feet, const float height, const Math::Vec3& place) { return std::abs(feet.y - place.y) < height; }

bool AtEnd(const MonsterRoute& route, const Math::Vec3& feet, const float height) {
    return !route.corners.empty() && OverGround(feet, route.corners.back()) <= kCornerMetres && OnFloorOf(feet, height, route.corners.back());
}

Math::Vec2 Aside(const Math::Vec3& from, const Math::Vec3& to) { return {to.x - from.x, to.z - from.z}; }

// How far over the ground it is from the stretch of its way it walks. (Not up or down: over a stair the floor leaves the
// straight between two corners.)
float FromWay(const MonsterRoute& route, const Math::Vec3& feet) {
    const Math::Vec3& to = route.corners[route.next];
    const Math::Vec3& from = route.corners[route.next == 0 ? 0 : route.next - 1];
    const Math::Vec2 stretch = Aside(from, to), off = Aside(from, feet);
    const float squared = Math::Dot(stretch, stretch);
    const float along = squared > 0.0F ? std::clamp(Math::Dot(off, stretch) / squared, 0.0F, 1.0F) : 0.0F;
    return Math::Length(off - stretch * along);
}

// Turns to the next corner at this one, or past it: pushed over it, it does not go back for it.
void PassCorners(MonsterRoute& route, const Math::Vec3& feet) {
    while (route.next + 1 < route.corners.size()) {
        const Math::Vec3& corner = route.corners[route.next];
        const bool past = route.next == 0 || Math::Dot(Aside(corner, feet), Aside(route.corners[route.next - 1], corner)) >= 0.0F;
        if (!past && OverGround(feet, corner) > kCornerMetres) return;
        ++route.next;
    }
}

// A living monster on its way to a place.
struct Walks final {
    Math::Vec3 feet{};
    float height = 0.0F;
    Math::Vec3 place{};
    std::uint64_t now = 0;
    std::uint64_t stepNanos = 0;
};

// Whether the way it has will not do any more. One that cannot get there and stands at its end asks only when the place moves.
bool NeedsWay(const MonsterRoute& route, const Walks& walks, const std::uint64_t progressTick) {
    if (route.kind == RouteKind::None || Math::Distance(route.goal, walks.place) > kGoalMoved) return true;
    const bool atEnd = AtEnd(route, walks.feet, walks.height);
    if (atEnd && route.kind == RouteKind::Unfinished) return true;
    // It came to where the place was, and that is not yet where the place is.
    if (atEnd && route.kind == RouteKind::Reaches && !Same(route.goal, walks.place)) return true;
    if (!route.corners.empty() && FromWay(route, walks.feet) > kOffWay) return true;
    return !atEnd && walks.now >= progressTick + sim::TicksFor(kHeldSeconds, walks.stepNanos) &&
           walks.now >= route.foundTick + sim::TicksFor(kLeastAgeSeconds, walks.stepNanos);
}

// Finds route anew. Gives how many polygons that looked at.
Nav::NavigationResult<std::uint32_t> FindWay(const Nav::NavMesh& surface, Nav::PathSearch& search, const std::uint32_t mostPolygons,
                                             const Walks& walks, MonsterRoute& route) {
    // Half over a step its feet are a step off the floor under it; a hair more for the rounding of the baked heights.
    const Nav::SearchReach at{kAtPlace, surface.Body().maxStep * 1.125F};
    const Nav::PathOptions options{.maxPolygons = mostPolygons};
    bool beside = false;
    auto found = Nav::FindPath(surface, search, walks.feet, walks.place, at, options);
    if (!found && found.error().code == Nav::NavigationErrorCode::GoalNotWalkable) {
        // No higher than the body the surface is for: not onto another floor.
        auto near = Nav::NearestPoint(surface, walks.place, {kNearPlace, surface.Body().height});
        if (!near) return Base::Err(std::move(near).error());
        if (*near) {
            beside = true;
            found = Nav::FindPath(surface, search, walks.feet, **near, at, options);
        }
    }
    const MonsterRoute before = std::exchange(route, MonsterRoute{.goal = walks.place, .foundTick = walks.now});
    if (!found) {
        if (found.error().code == Nav::NavigationErrorCode::StartNotWalkable) {
            route.kind = RouteKind::Straight;
            return 0U;
        }
        if (found.error().code != Nav::NavigationErrorCode::GoalNotWalkable) return Base::Err(std::move(found).error());
        // Nowhere near the place can be stood: what way it had it walks to its end.
        route.kind = RouteKind::Nearest;
        route.corners = before.corners.empty() ? std::vector{walks.feet} : before.corners;
        route.next = before.next;
        return 0U;
    }
    // Looked for again where the last one stopped: walked on only if it gets nearer, or it would wander for ever.
    if (before.kind == RouteKind::Unfinished && found->end != Nav::PathEnd::Goal && AtEnd(before, walks.feet, walks.height) &&
        Math::Distance(before.goal, walks.place) <= kGoalMoved &&
        Math::Distance(found->points.back(), walks.place) > Math::Distance(before.corners.back(), walks.place) - kNearer) {
        route.kind = RouteKind::Nearest;
        route.corners = before.corners;
        route.next = before.next;
        return found->lookedAt;
    }
    switch (found->end) {
        case Nav::PathEnd::Goal: route.kind = beside ? RouteKind::Nearest : RouteKind::Reaches; break;
        case Nav::PathEnd::NearestReachable: route.kind = RouteKind::Nearest; break;
        case Nav::PathEnd::SearchLimit: route.kind = RouteKind::Unfinished; break;
    }
    route.corners = std::move(found->points);
    PassCorners(route, walks.feet);
    return found->lookedAt;
}

using Travellers = K::Query<K::Write<MonsterRoute>, K::Read<MonsterIntent>, K::Read<MonsterFooting>, K::Read<MonsterBody>, K::Read<MonsterHealth>,
                            K::Read<CharacterKindId>>;

K::SystemResult RouteMonsters(Travellers travellers, K::Res<WalkableGround> ground, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                              K::Res<WT::ActiveTime> time, K::Local<Nav::PathSearch> search) {
    const std::uint64_t now = tick->value;
    const auto nanos = static_cast<std::uint64_t>(time->delta);
    if (nanos == 0 || !IsPlaying(*info, now)) return {};
    struct Waiting final {
        std::uint64_t since;
        K::EntityId monster;
        const Nav::NavMesh* surface;
        Walks walks;
    };
    std::vector<Waiting> waiting;
    travellers.ForEach([&](const K::EntityId id, K::Mut<MonsterRoute> route, const MonsterIntent& intent, const MonsterFooting& footing,
                           const MonsterBody& body, const MonsterHealth& health, const CharacterKindId& kindId) {
        const character::CharacterDefinition& kind = KindOf(*rules, kindId);
        if (!health.Alive() || !kind.movementAbility) return;
        const WalkShape shape{sim::BodyHeight(kind.bodySize, false), kind.bodySize.radius};
        const Walks walks{body.feet, shape.height, intent.place, now, nanos};
        const auto rests = [&] {
            if (route.Read().waitsSince) route->waitsSince.reset();
        };
        if (intent.aim != MonsterAim::Go || HasArrived(route.Read(), body.feet, shape.height, intent.place)) return rests();
        const Nav::NavMesh* surface = SurfaceFor(*ground, shape, kind.movementAbility->stepHeight);
        if (surface == nullptr) {
            if (route.Read().kind != RouteKind::Straight) *route = MonsterRoute{.kind = RouteKind::Straight};
            return;
        }
        if (route.Read().next + 1 < route.Read().corners.size()) PassCorners(route.Get(), body.feet);
        if (!NeedsWay(route.Read(), walks, footing.progressTick)) return rests();
        if (!route.Read().waitsSince) route->waitsSince = now;
        waiting.push_back({*route.Read().waitsSince, id, surface, walks});
    });
    if (waiting.empty()) return {};
    // An arena with a surface has its limits (sim::ArenaNav).
    const sim::ArenaNav limits = rules->arena.nav.value_or(sim::ArenaNav{});
    std::ranges::sort(waiting, {}, [](const Waiting& one) { return std::tuple(one.since, one.monster); });
    std::uint32_t looked = 0;
    for (const Waiting& one : waiting) {
        if (looked >= limits.stepPolygons) break;
        auto found = FindWay(*one.surface, *search, limits.searchPolygons, one.walks, *travellers.GetMut<MonsterRoute>(one.monster));
        if (!found) {
            return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a monster's way: " + Base::Describe(found.error())));
        }
        looked += std::max(*found, kLeastSearch);
    }
    return {};
}

} // namespace

bool HasArrived(const MonsterRoute& route, const Math::Vec3& feet, const float height, const Math::Vec3& place) {
    if (OverGround(feet, place) <= sim::kArriveMetres && OnFloorOf(feet, height, place)) return true;
    return route.kind == RouteKind::Reaches && Same(route.goal, place) && AtEnd(route, feet, height);
}

std::optional<Math::Vec3> NextPoint(const MonsterRoute& route, const Math::Vec3& feet, const float height, const Math::Vec3& place) {
    if (route.kind == RouteKind::Straight) return place;
    if (route.kind == RouteKind::None || AtEnd(route, feet, height)) return std::nullopt;
    return route.corners[route.next];
}

void RegisterMonsterRoutes(O::WorldSetup& setup) {
    A::AuthorityEntry(setup).Component<MonsterRoute>("MonsterRoute", {.rollback = A::RollbackChoice::NoRollback});
    // A writer of decision data that does not roll back: never resimulated (as SpawnMonsters).
    K::SystemOptions route = FixedSystem(std::string(RouteMonstersSystem::kName), std::string(O::DefaultSchedules::update), {ThinkMonstersSystem{}},
                                         Networked(setup));
    RB::RollbackEntry(setup).SkipDuringResimulation(route);
    setup.Registrar().AddSystem<&RouteMonsters>(std::move(route));
}

} // namespace object_fps_pvp::world
