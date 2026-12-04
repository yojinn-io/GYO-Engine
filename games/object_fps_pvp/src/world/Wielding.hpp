#pragma once

// What a player holds, as a System reads it (inventory-i1 declaration 3.5): the one way to find "the player's weapon"
// -- its ActiveItem's slot, the held item whose ItemIn names that slot (never HeldItems' order), and the rules it acts
// with (FinalWeaponRules). The Systems that act on a player's weapon read it through these.

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

// The Queries a System reads a player's items through: its ActiveItem, its HeldItems (the kernel's list), and each
// item's Item and ItemIn.
using ActiveQuery = K::Query<K::Read<ActiveItem>>;
using HeldQuery = K::Query<K::Read<HeldItems>>;
using ItemQuery = K::Query<K::Read<Item>, K::Read<ItemIn>>;

// Each function reads through any source with Get<T>(entity) -> const T* (a System's K::Query, or a K::World): the
// Systems and the World's readers (PvpWorld.hpp HeldWeapon, ItemInSlot) share one rule.

// The item in a holder's slot (0: none): the held item whose ItemIn names the slot.
template <class Held, class Items>
K::EntityId SlotItem(Held& held, Items& items, const K::EntityId holder, const std::uint32_t slot) {
    const HeldItems* list = held.template Get<HeldItems>(holder);
    if (list == nullptr || slot == 0) return 0;
    for (const K::EntityId id : *list) {
        const ItemIn* in = items.template Get<ItemIn>(id);
        if (in != nullptr && in->slot == slot) return id;
    }
    return 0;
}

template <class Items>
StatView ViewOf(const GameRules& rules, Items& items) {
    return StatView{rules, [&items](const K::EntityId id) { return items.template Get<Item>(id); }};
}

// The weapon a player holds and the rules it acts with: the item in its ActiveItem's slot, when that is a weapon (its
// final rules: FinalWeaponRules decides), and its index in the weapon table.
struct Wielded final {
    K::EntityId item = 0;
    sim::WeaponRules rules;
    std::uint32_t weapon = 0;
};
// The weapon in one of a holder's slots and its final rules (none: the slot is empty or holds no weapon).
template <class Held, class Items>
std::optional<Wielded> WeaponInSlot(const GameRules& rules, Held& held, Items& items, const K::EntityId holder, const std::uint32_t slot) {
    const K::EntityId item = SlotItem(held, items, holder, slot);
    if (item == 0) return std::nullopt;
    auto final = FinalWeaponRules(ViewOf(rules, items), item, holder);
    if (!final) return std::nullopt;
    // A weapon's final rules come from its base rules: its definition names a weapon of the table.
    return Wielded{item, std::move(*final), *rules.items[items.template Get<Item>(item)->definition].weapon};
}

template <class Active, class Held, class Items>
std::optional<Wielded> WieldedBy(const GameRules& rules, Active& active, Held& held, Items& items, const K::EntityId player) {
    const ActiveItem* slot = active.template Get<ActiveItem>(player);
    if (slot == nullptr) return std::nullopt;
    return WeaponInSlot(rules, held, items, player, slot->slot);
}

// The stacks a holder carries of a caliber, by slot (the character's order, never HeldItems' order): what a reload of
// a weapon of that caliber takes from. Stacks: any source of Stack.
template <class Held, class Items, class Stacks>
std::vector<std::pair<std::uint32_t, K::EntityId>> RoundStacks(const GameRules& rules, Held& held, Items& items, Stacks& stacks,
                                                               const K::EntityId holder, const std::string& caliber) {
    std::vector<std::pair<std::uint32_t, K::EntityId>> found;
    const HeldItems* list = held.template Get<HeldItems>(holder);
    if (list == nullptr) return found;
    for (const K::EntityId id : *list) {
        const Item* item = items.template Get<Item>(id);
        const ItemIn* in = items.template Get<ItemIn>(id);
        if (item == nullptr || in == nullptr || stacks.template Get<Stack>(id) == nullptr || item->definition >= rules.items.size()) continue;
        const std::optional<std::string>& ammo = rules.items[item->definition].ammoCaliber;
        if (ammo && *ammo == caliber) found.emplace_back(in->slot, id);
    }
    std::sort(found.begin(), found.end());
    return found;
}

} // namespace object_fps_pvp::world
