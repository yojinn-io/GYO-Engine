#include "object_fps_pvp/world/FinalStats.hpp"

#include "engine/base/Assert.hpp"

namespace object_fps_pvp::world {

const sim::WeaponRules* BaseWeaponRules(const ItemTables& tables, const Item& item) {
    if (item.definition >= tables.items.size()) return nullptr;
    const std::optional<std::uint32_t>& weapon = tables.items[item.definition].weapon;
    if (!weapon || *weapon >= tables.weapons.size()) return nullptr;
    return &tables.weapons[*weapon].rules;
}

const sim::WeaponRules* BaseWeaponRules(const GameRules& rules, const Item& item) { return BaseWeaponRules(TablesOf(rules), item); }

std::optional<sim::WeaponRules> FinalWeaponRules(const StatView& view, const K::EntityId weapon, K::EntityId) {
    if (weapon == 0) {
        // The character's file named it (LoadCharacterRig): an index into the table.
        GYO_ASSERT(view.rules.defaultWeapon < view.rules.weapons.size());
        return view.rules.weapons[view.rules.defaultWeapon].rules;
    }
    const Item* item = view.item(weapon);
    if (item == nullptr) return std::nullopt;
    const sim::WeaponRules* base = BaseWeaponRules(view.rules, *item);
    if (base == nullptr) return std::nullopt;
    return *base;
}

sim::CharacterStats FinalCharacterStats(const StatView& view, K::EntityId) { return view.rules.stats; }

sim::Movement FinalMovement(const StatView& view, K::EntityId) { return sim::MovementOf(view.rules.movementAbility, view.rules.tables.movement); }

} // namespace object_fps_pvp::world
