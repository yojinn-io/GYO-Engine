#pragma once

// The values the rules act with (inventory-i1 declaration 2.5; integration declaration S10): each owner keeps base
// values -- a weapon its rules (weapon.json), a character its health and movement ability (character.json), the rules their tables (world/Rules.hpp) -- and
// whatever acts on them reads the final value here: the base value, and later what modifies it (a modifier is a
// component on an item, found by these functions; none yet, so the base value is the final one). Final values are
// not kept: they are computed when used.

#include "object_fps_pvp/sim/Movement.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include <functional>
#include <optional>

namespace object_fps_pvp::world {

// What the final values are read from: the rules, and an entity's Item.
struct StatView final {
    const GameRules& rules;
    // The Item of an entity (nullptr: it has none).
    std::function<const Item*(K::EntityId)> item;
};

// The rules a weapon (an item entity) acts with in its holder's hands; nullopt when the entity is not a weapon.
[[nodiscard]] std::optional<sim::WeaponRules> FinalWeaponRules(const StatView& view, K::EntityId weapon, K::EntityId holder);

// The values a character (a player entity) acts with.
[[nodiscard]] sim::CharacterStats FinalCharacterStats(const StatView& view, K::EntityId character);

// What a character (a player entity) moves with: its movement ability under the world's movement rules
// (sim::MovementOf; movement-split declaration 3.1).
[[nodiscard]] sim::Movement FinalMovement(const StatView& view, K::EntityId character);

// The weapon table's rules an item definition names (nullptr: the item is not a weapon). The base values: rules act
// with FinalWeaponRules.
[[nodiscard]] const sim::WeaponRules* BaseWeaponRules(const GameRules& rules, const Item& item);
[[nodiscard]] const sim::WeaponRules* BaseWeaponRules(const ItemTables& tables, const Item& item);

} // namespace object_fps_pvp::world
