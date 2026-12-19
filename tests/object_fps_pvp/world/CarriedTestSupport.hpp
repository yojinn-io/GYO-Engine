#pragma once

// Trees of carried items for the tests of the World, the wire and the save.

#include "object_fps_pvp/world/Carried.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

inline world::CarriedItem Entry(std::string item, std::string slot, const std::uint32_t rounds, const std::uint32_t count,
                                std::vector<world::CarriedItem> contents = {}) {
    return world::CarriedItem{std::move(item), std::move(slot), rounds, count, std::move(contents)};
}

// The deepest a tree goes (the top 1; 0: empty).
inline std::uint32_t Depth(const std::span<const world::CarriedItem> list) {
    std::uint32_t deepest = 0;
    for (const world::CarriedItem& item : list) deepest = std::max(deepest, 1 + Depth(item.contents));
    return deepest;
}

} // namespace object_fps_pvp::test
