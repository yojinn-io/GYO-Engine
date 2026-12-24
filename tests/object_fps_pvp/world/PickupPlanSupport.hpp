#pragma once

// A pickup plan's effects spread out the way the tests read them (ItemPlanTests, PickupTests).

#include "object_fps_pvp/world/ItemPlans.hpp"

#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::test {

// The held stacks the item adds to and how much (in the effects' order), and the place it goes into whole (slot 0: it
// goes nowhere).
struct PickedUp final {
    std::vector<std::pair<GYO::Kernel::EntityId, std::uint32_t>> merges;
    GYO::Kernel::EntityId into = 0;
    std::uint32_t slot = 0;
};

inline PickedUp Spread(const object_fps_pvp::world::PickupPlan& plan) {
    namespace PW = object_fps_pvp::world;
    PickedUp spread;
    for (const PW::MoveEffect& effect : plan.effects) {
        if (const auto* added = std::get_if<PW::MoveCount>(&effect)) spread.merges.emplace_back(added->onto, added->count);
        if (const auto* whole = std::get_if<PW::PlaceItem>(&effect)) {
            spread.into = whole->holder;
            spread.slot = whole->slot;
        }
    }
    return spread;
}

} // namespace object_fps_pvp::test
