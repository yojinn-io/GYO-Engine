#pragma once

// Where the bodies that find their own way can walk on a World's map: the surfaces its arena names (sim::ArenaNav), read
// and built with the map (world/ArenaLoad.hpp). The authority's alone; a Client has none, and an arena that names none has
// none anywhere.

#include "object_fps_pvp/world/WalkBody.hpp"

#include "engine/navigation/NavMesh.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace object_fps_pvp::world {

// Not decision data: what the ways found on it are is.
struct WalkableGround final {
    static constexpr bool kInSummary = false;
    // In the arena's order. Set before the World has generated, and the same from then on.
    std::vector<GYO::Engine::Navigation::NavMesh> surfaces;
};

// The surface a body finds its way on: of those it fits, the one baked for the narrowest body (of equals the lowest, then
// the one with the highest steps); nullptr when it fits none, and it goes straight. It fits a surface baked for a body no
// narrower than it, that asks for no higher step than it takes, and higher than it is on its toes: going up a step it has
// its head a step higher while it is still over the lower floor, and with no more room than exactly that it stops
// (WalkBody; monster-brain declaration 3.3).
[[nodiscard]] const GYO::Engine::Navigation::NavMesh* SurfaceFor(const WalkableGround& ground, const WalkShape& body, float stepHeight);

// The one of these bodies whose surface it would find its way on, by the same rule (its place among them); nullopt when it
// fits none.
[[nodiscard]] std::optional<std::size_t> BodyFor(std::span<const GYO::Engine::Navigation::NavBody> bodies, const WalkShape& body, float stepHeight);

// How far up or down a place is still on the same floor: a player's jump, a step half climbed.
inline constexpr float kSameFloor = 0.625F;
// How far from a place off the surface it is still worth going near.
inline constexpr float kNearPlace = 2.0F;
// How far from the surface the ends of a way on it may be. Who stands at a wall is nearer to it than the body the surface is
// for can be, by no more than its radius. Half over a step feet are a step off the floor under them.
[[nodiscard]] GYO::Engine::Navigation::SearchReach ReachOfEnds(const GYO::Engine::Navigation::NavMesh& surface);

} // namespace object_fps_pvp::world
