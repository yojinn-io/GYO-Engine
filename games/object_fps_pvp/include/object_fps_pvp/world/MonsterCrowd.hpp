#pragma once

// Monsters do not stand in one another (monster-path declaration 3.6): those that come after one player go round one
// corner. A way knows nothing of the others; they are pushed apart as they walk.

#include "object_fps_pvp/sim/GroundPoint.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <span>
#include <vector>

namespace object_fps_pvp::world {

// A living monster among the others: an upright cylinder.
struct CrowdBody final {
    K::EntityId id = 0;
    Math::Vec3 feet{};
    float height = 0.0F;
    float radius = 0.0F;
    // One that does not stands fast: the other goes all the way.
    bool moves = false;
};

// How far each goes over the ground to be out of the others, in their order: half of what two overlap by, summed over
// those it overlaps. Two in one place go apart along X, the lower id toward +X.
[[nodiscard]] std::vector<sim::GroundPoint> PushedApart(std::span<const CrowdBody> bodies);

} // namespace object_fps_pvp::world
