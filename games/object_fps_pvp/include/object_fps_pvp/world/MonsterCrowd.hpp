#pragma once

// Monsters do not stand in one another (monster-path declaration 3.6): those that come after one player go round one
// corner. A way knows nothing of the others; they are pushed apart as they walk.

#include "object_fps_pvp/sim/GroundPoint.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace object_fps_pvp::world {

// Who makes room for whom: of two the one more ready to, all of it; two alike half each, and two Fixed ones none.
enum class CrowdStance : std::uint8_t {
    // It has no legs.
    Fixed,
    // It faces somebody, strikes, or is where it goes: who comes after it does not push it into him, or from there.
    Stands,
    Goes,
};

// A living monster among the others: an upright cylinder.
struct CrowdBody final {
    K::EntityId id = 0;
    Math::Vec3 feet{};
    float height = 0.0F;
    float radius = 0.0F;
    CrowdStance stance = CrowdStance::Fixed;
};

// How far each goes over the ground to be out of the others, in their order: its share of what two overlap by, summed
// over those it overlaps. Two in one place go apart along X, the lower id toward +X.
[[nodiscard]] std::vector<sim::GroundPoint> PushedApart(std::span<const CrowdBody> bodies);

// What is left of the step one of them is about to walk: as far toward each other one as there is room, and none toward one
// it is well inside. Being pushed out of them is not enough: a wall beside takes its part of the push, and between it and
// one who stands it would press through him little by little.
[[nodiscard]] sim::GroundPoint ShortOfOthers(std::span<const CrowdBody> bodies, std::size_t self, sim::GroundPoint step);

} // namespace object_fps_pvp::world
