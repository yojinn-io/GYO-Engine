#pragma once

// The way a monster walks to where it goes (monster-path declaration 3.4, 3.5): found on the surface of the arena's map
// that its body fits (world/WalkableGround.hpp), kept, and found again only when it no longer does.
//
//   FixedUpdate/Update      RouteMonsters   after ThinkMonsters, before WalkMonsters: which corner each comes to next, and
//                                           a new way for those that need one, the longest waiting first, as many as the
//                                           arena's limits let a step look for (sim::ArenaNav)
//
// The authority's alone, as MonsterMind.hpp's. A monster that fits no surface goes straight at the place.

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

enum class RouteKind : std::uint8_t {
    // It has none yet, and stands until it has.
    None,
    // There is nothing to find one on (it fits no surface, or stands off it): straight at the goal.
    Straight,
    // It ends at the goal, or as near as its body can stand to it.
    Reaches,
    // The search came to its limit: it ends at the nearest it had looked at, and is looked for again from there.
    Unfinished,
    // It cannot get to the goal: it ends at the nearest it can.
    Nearest,
};

// Decision data, never rolled back, not replicated.
struct MonsterRoute final {
    RouteKind kind = RouteKind::None;
    // The place it was found for.
    Math::Vec3 goal{};
    // From where it was found to its end (None, Straight: empty), and which of them it goes to.
    std::vector<Math::Vec3> corners{};
    std::uint32_t next = 0;
    // It is at the end, or as near as those who stand there let it.
    bool ended = false;
    // When it was found, and where the monster stood.
    std::uint64_t foundTick = 0;
    Math::Vec3 foundAt{};
    // Since when it waits for a new one (nothing: it does not).
    std::optional<std::uint64_t> waitsSince{};
};
void HashValue(K::Hasher& h, const MonsterRoute& v);

// Whether a body of that height with its feet there has come to place: it is within sim::kArriveMetres over the ground
// and on the same floor, or at the end of a way that was found for place and gets as near as it can stand.
[[nodiscard]] bool HasArrived(const MonsterRoute& route, const Math::Vec3& feet, float height, const Math::Vec3& place);

// Where its legs go now on the way to place. Nothing: it is at the way's end, or has none yet.
[[nodiscard]] std::optional<Math::Vec3> NextPoint(const MonsterRoute& route, const Math::Vec3& place);

struct RouteMonstersSystem final {
    static constexpr std::string_view kName = "RouteMonsters";
};

// The component and the System, in every World.
void RegisterMonsterRoutes(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
