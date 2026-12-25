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
        // The character's file named it (LoadGameContent): an index into the table.
        GYO_ASSERT(view.rules.defaultWeapon < view.rules.weapons.size());
        return view.rules.weapons[view.rules.defaultWeapon].rules;
    }
    const Item* item = view.item(weapon);
    if (item == nullptr) return std::nullopt;
    const sim::WeaponRules* base = BaseWeaponRules(view.rules, *item);
    if (base == nullptr) return std::nullopt;
    return *base;
}

sim::CharacterStats FinalCharacterStats(const StatView& view, K::EntityId, const CharacterKindId kind) { return KindOf(view.rules, kind).stats; }

std::optional<sim::BodyPart> FinalBodyPart(const StatView& view, K::EntityId, const CharacterKindId kind, const sim::HitPart part) {
    const sim::BodyPart* base = KindOf(view.rules, kind).parts.Find(part);
    if (base == nullptr) return std::nullopt;
    return *base;
}

std::optional<PartHealth> WholePartHealth(const StatView& view, const K::EntityId character, const CharacterKindId kind) {
    PartHealth whole;
    bool any = false;
    const std::size_t parts = KindOf(view.rules, kind).parts.list.size();
    for (std::size_t number = 1; number <= parts; ++number) {
        const std::optional<std::uint32_t> own = FinalBodyPart(view, character, kind, static_cast<sim::HitPart>(number))->maximumHp;
        whole.hp.push_back(own.value_or(0));
        any = any || own.has_value();
    }
    if (!any) return std::nullopt;
    return whole;
}

std::optional<PartHealth> WholePartHealth(const GameRules& rules, const K::EntityId character, const CharacterKindId kind) {
    return WholePartHealth(StatView{rules, [](K::EntityId) -> const Item* { return nullptr; }}, character, kind);
}

sim::Movement FinalMovement(const StatView& view, K::EntityId, const CharacterKindId kind) {
    constexpr sim::MovementAbility kStill{.movementSpeed = 0.0F, .crouchSpeedScale = 0.0F, .jumpSpeed = 0.0F, .sprintSpeedScale = 0.0F};
    return sim::MovementOf(KindOf(view.rules, kind).movementAbility.value_or(kStill), view.rules.tables.movement);
}

} // namespace object_fps_pvp::world
