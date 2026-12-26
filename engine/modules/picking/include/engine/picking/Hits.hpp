#pragma once

// What backends report (docs/architecture/target/v2/picking.zh-Hant.md; Bevy bevy_picking backend.rs): for one
// pointer, the entities under it with their hit data, in one sorting group. A backend reads where the pointer is and
// writes PointerHits; it does not sort, block or look at Pickable (StepPicking does).

#include <compare>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "engine/kernel/World.hpp" // Kernel::EntityId
#include "engine/math/linear/Vec3.hpp"
#include "engine/picking/Pointer.hpp"

namespace GYO::Engine::Picking {

// Bevy's HitData (backend.rs). depth is compared only within one PickOrder.
struct HitData final {
    Kernel::EntityId camera = 0;
    float depth = 0.0F;
    std::optional<Math::Vec3> position;
    std::optional<Math::Vec3> normal;
};

// How an entity takes part (Bevy's Pickable, lib.rs:199). An entity without it is hoverable and blocks (PK-3).
struct Pickable final {
    static constexpr bool kInSummary = false;
    bool blocksLower = true;
    bool hoverable = true;
};

// A group's place in the sorting, the larger first, compared member by member (Bevy's f32 order, without its +0.5).
struct PickOrder final {
    std::int32_t camera = 0; // the camera's order
    std::int32_t layer = 0;  // 0: the camera's world; 1: UI drawn over it
    std::int32_t within = 0; // UI: the root's order

    friend auto operator<=>(const PickOrder&, const PickOrder&) = default;
};

// Bevy's PointerHits (backend.rs:93-116); a Message in world_picking.
struct PointerHits final {
    static constexpr bool kInSummary = false;
    PointerId pointer;
    PickOrder order;
    std::vector<std::pair<Kernel::EntityId, HitData>> picks; // unordered
};

// An entity a pointer is on, with the hit that put it there.
struct Hover final {
    Kernel::EntityId entity = 0;
    HitData hit;
};

} // namespace GYO::Engine::Picking
