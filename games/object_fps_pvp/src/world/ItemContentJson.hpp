#pragma once

// How the game's content names an item: its id, and the state it must name with it (a pickup point's and a merchant's
// item name one value, a loot table's entry a range; which of them is there is one rule).

#include "object_fps_pvp/world/ItemTables.hpp"

#include "engine/json/Document.hpp"

#include <cstdint>
#include <string>

namespace object_fps_pvp::world {

// The index of the item what.item names, once what has the state members the item takes: a weapon with a magazine names
// rounds (an empty one too) and an item that stacks names count; neither names the other's, not even as 0. Throws
// std::runtime_error naming the member under `at`.
[[nodiscard]] std::uint32_t ReadItemNamed(const GYO::Engine::Json::ObjectView& what, const ItemTables& tables, const std::string& at);

} // namespace object_fps_pvp::world
