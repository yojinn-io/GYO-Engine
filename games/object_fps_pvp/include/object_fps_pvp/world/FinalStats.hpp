#pragma once

// The values the rules act with (inventory-i1 declaration 2.5; integration declaration S10): each owner keeps base
// values -- a weapon its rules (weapon.json), a character its health and movement ability (character.json), the rules their tables (world/Rules.hpp) -- and
// whatever acts on them reads the final value here: the base value, and what modifies it (the effects on a body:
// world/Effects.hpp; an item modifies none yet). Final values are not kept: they are computed when used.

#include "object_fps_pvp/sim/Movement.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include <functional>
#include <optional>

namespace object_fps_pvp::world {

// What the final values are read from: the rules, an entity's Item, and a body's effects.
struct StatView final {
    const GameRules& rules;
    // The Item of an entity (nullptr: it has none).
    std::function<const Item*(K::EntityId)> item;
    // The effects of a character (nullptr: it has none, or this end is not told of them). FinalMovement alone asks: who
    // reads no movement need not give it.
    std::function<const BodyEffects*(K::EntityId)> effects{};
};

// The rules a weapon (an item entity) acts with in its holder's hands; nullopt when the entity is not a weapon. Weapon
// 0: the holder's default weapon (GameRules::defaultWeapon), which is no item.
[[nodiscard]] std::optional<sim::WeaponRules> FinalWeaponRules(const StatView& view, K::EntityId weapon, K::EntityId holder);

// The weapon a holder acts with (world/Wielding.hpp finds it) and the rules it acts with (FinalWeaponRules).
struct Wielded final {
    // The item in hand (0: the holder's default weapon, which is no item).
    K::EntityId item = 0;
    // What keeps the weapon's state (WeaponTiming, and Magazine when it has one): the item, or for the default weapon
    // the holder itself.
    K::EntityId state = 0;
    sim::WeaponRules rules;
    // Its index in the weapon table.
    std::uint32_t weapon = 0;
};

// The values a character of a kind acts with.
[[nodiscard]] sim::CharacterStats FinalCharacterStats(const StatView& view, K::EntityId character, CharacterKindId kind);

// What a hit on a part of a character does (its kind's row; nullopt: the kind has no part of that number).
[[nodiscard]] std::optional<sim::BodyPart> FinalBodyPart(const StatView& view, K::EntityId character, CharacterKindId kind, sim::HitPart part);

// The parts' own HP of a character that begins a life (nullopt: no part of its kind has any).
[[nodiscard]] std::optional<PartHealth> WholePartHealth(const StatView& view, K::EntityId character, CharacterKindId kind);
// ... of one just made, which has no items yet.
[[nodiscard]] std::optional<PartHealth> WholePartHealth(const GameRules& rules, K::EntityId character, CharacterKindId kind);

// What a character moves with: its kind's movement ability under the world's movement rules (sim::MovementOf;
// movement-split declaration 3.1), and its walking speed by its effects': their changes' sum, never below standing still. A
// kind without one neither walks nor jumps.
[[nodiscard]] sim::Movement FinalMovement(const StatView& view, K::EntityId character, CharacterKindId kind);

// The weapon table's rules an item definition names (nullptr: the item is not a weapon). The base values: rules act
// with FinalWeaponRules.
[[nodiscard]] const sim::WeaponRules* BaseWeaponRules(const GameRules& rules, const Item& item);
[[nodiscard]] const sim::WeaponRules* BaseWeaponRules(const ItemTables& tables, const Item& item);

} // namespace object_fps_pvp::world
