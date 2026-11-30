#include "object_fps_pvp/world/FinalStats.hpp"

namespace object_fps_pvp::world {

const sim::WeaponRules* BaseWeaponRules(const GameRules& rules, const Item& item) {
    if (item.definition >= rules.items.size()) return nullptr;
    const std::optional<std::uint32_t>& weapon = rules.items[item.definition].weapon;
    if (!weapon || *weapon >= rules.weapons.size()) return nullptr;
    return &rules.weapons[*weapon].rules;
}

std::optional<sim::WeaponRules> FinalWeaponRules(const StatView& view, const K::EntityId weapon, K::EntityId) {
    const Item* item = view.item(weapon);
    if (item == nullptr) return std::nullopt;
    const sim::WeaponRules* base = BaseWeaponRules(view.rules, *item);
    if (base == nullptr) return std::nullopt;
    return *base;
}

sim::CharacterStats FinalCharacterStats(const StatView& view, K::EntityId) { return view.rules.stats; }

} // namespace object_fps_pvp::world
