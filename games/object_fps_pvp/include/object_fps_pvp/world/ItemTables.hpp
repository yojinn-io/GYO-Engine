#pragma once

// The game's weapon and item tables as what names an item reads them (a scene's pickup point, a list a player enters
// with): only the two tables, so a reader that is handed them cannot reach for rules it was not given.

#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include <span>

namespace object_fps_pvp::world {

struct ItemTables final {
    std::span<const sim::WeaponDefinition> weapons;
    std::span<const sim::ItemDefinition> items;
};

} // namespace object_fps_pvp::world
