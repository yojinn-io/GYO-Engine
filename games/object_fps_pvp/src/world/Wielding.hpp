#pragma once

// What a player holds, as a System reads it (inventory-i1 declaration 3.5): the one way to find "the player's weapon"
// -- its ActiveItem's slot, the held item whose ItemIn names that slot (never HeldItems' order), and the rules it acts
// with (FinalWeaponRules). The Systems that act on a player's weapon read it through these.

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"

#include <optional>

namespace object_fps_pvp::world {

// The Queries a System reads a player's items through: its ActiveItem, its HeldItems (the kernel's list), and each
// item's Item and ItemIn.
using ActiveQuery = K::Query<K::Read<ActiveItem>>;
using HeldQuery = K::Query<K::Read<HeldItems>>;
using ItemQuery = K::Query<K::Read<Item>, K::Read<ItemIn>>;

// The item in a holder's slot (0: none): the held item whose ItemIn names the slot.
inline K::EntityId SlotItem(const HeldQuery& held, const ItemQuery& items, const K::EntityId holder, const std::uint32_t slot) {
    const HeldItems* list = held.Get<HeldItems>(holder);
    if (list == nullptr || slot == 0) return 0;
    for (const K::EntityId id : *list) {
        const ItemIn* in = items.Get<ItemIn>(id);
        if (in != nullptr && in->slot == slot) return id;
    }
    return 0;
}

inline StatView ViewOf(const GameRules& rules, const ItemQuery& items) {
    return StatView{rules, [&items](const K::EntityId id) { return items.Get<Item>(id); }};
}

// The weapon a player holds and the rules it acts with: the item in its ActiveItem's slot, when that is a weapon.
struct Wielded final {
    K::EntityId item = 0;
    sim::WeaponRules rules;
};
inline std::optional<Wielded> WieldedBy(const GameRules& rules, const ActiveQuery& active, const HeldQuery& held, const ItemQuery& items,
                                 const K::EntityId player) {
    const ActiveItem* slot = active.Get<ActiveItem>(player);
    if (slot == nullptr) return std::nullopt;
    const K::EntityId item = SlotItem(held, items, player, slot->slot);
    if (item == 0) return std::nullopt;
    auto final = FinalWeaponRules(ViewOf(rules, items), item, player);
    if (!final) return std::nullopt;
    return Wielded{item, std::move(*final)};
}

} // namespace object_fps_pvp::world
