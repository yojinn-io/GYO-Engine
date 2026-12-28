#pragma once

// What a player holds, as a System reads it (inventory-i1 declaration 3.5): the one way to find "the player's weapon"
// -- its ActiveItem's slot, the held item whose ItemIn names that slot (never HeldItems' order), and the rules it acts
// with (FinalWeaponRules). The Systems that act on a player's weapon read it through these.

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

// The Queries a System reads a player's items through: what its hands do (its ActiveItem, its ItemUse), its HeldItems
// (the kernel's list), and each item's Item and ItemIn.
using ActiveQuery = K::Query<K::Read<ActiveItem>, K::Read<ItemUse>>;
using HeldQuery = K::Query<K::Read<HeldItems>>;
using ItemQuery = K::Query<K::Read<Item>, K::Read<ItemIn>>;

// Each function reads through any source with Get<T>(entity) -> const T* (a System's K::Query, or a K::World): the
// Systems and the World's readers (PvpWorld.hpp HeldWeapon, ItemInSlot) share one rule.

template <class Items>
StatView ViewOf(const GameRules& rules, Items& items) {
    return StatView{rules, [&items](const K::EntityId id) { return items.template Get<Item>(id); }};
}

// The weapon in one of a holder's slots and its final rules (FinalStats.hpp Wielded): slot 0 is no slot, the holder's
// default weapon; another slot, the item in it when that is a weapon (none: the slot is empty, holds no weapon, or only
// carries -- CanWield).
template <class Held, class Items>
std::optional<Wielded> WeaponInSlot(const GameRules& rules, Held& held, Items& items, const K::EntityId holder, const std::uint32_t slot) {
    if (slot == 0) return Wielded{0, holder, *FinalWeaponRules(ViewOf(rules, items), 0, holder), rules.defaultWeapon};
    if (!CanWield(rules, slot)) return std::nullopt;
    const K::EntityId item = ItemTree::InSlot(held, items, holder, slot);
    if (item == 0) return std::nullopt;
    auto final = FinalWeaponRules(ViewOf(rules, items), item, holder);
    if (!final) return std::nullopt;
    // A weapon's final rules come from its base rules: its definition names a weapon of the table.
    return Wielded{item, item, std::move(*final), *rules.items[items.template Get<Item>(item)->definition].weapon};
}

template <class Active, class Held, class Items>
std::optional<Wielded> WieldedBy(const GameRules& rules, Active& active, Held& held, Items& items, const K::EntityId player) {
    const ActiveItem* slot = active.template Get<ActiveItem>(player);
    if (slot == nullptr) return std::nullopt;
    return WeaponInSlot(rules, held, items, player, slot->slot);
}

// A weapon's reload in progress is dropped (its magazine and the carried rounds untouched).
inline void StopReload(K::Query<K::Write<WeaponTiming>>& timings, const K::EntityId weapon) {
    auto timing = timings.GetMut<WeaponTiming>(weapon);
    if (timing && timing.Read().reloadEndTick != 0) timing->reloadEndTick = 0;
}

// A change of weapons begins at now toward slot to: the one way a change begins, and only SwitchWeapons begins one (a
// select, a weapon picked up empty-handed, the slot in hand holding no weapon any more). The weapon in hand stops its
// reload (inHand: what keeps its state, Wielded's state; 0: none in hand); SwitchWeapons puts it away and takes the new
// one out.
inline void BeginChange(ActiveItem& active, const std::uint32_t to, const std::uint64_t now, const K::EntityId inHand,
                        K::Query<K::Write<WeaponTiming>>& timings) {
    active.target = to;
    active.since = now;
    if (inHand != 0) StopReload(timings, inHand);
}

// The end of a change, or of a use: the weapon in slot (0: the default weapon) is in hand and taken out over its
// drawSeconds from now.
inline void TakeOut(ActiveItem& active, const std::uint32_t slot, const Wielded& weapon, const std::uint64_t now, const std::uint64_t step) {
    active.slot = slot;
    active.target = slot;
    active.readyTick = now + sim::TicksFor(weapon.rules.drawSeconds, step);
}

// Whether a player's hands are free at now: no weapon put away or taken out, no item in use.
inline bool HandsFree(const ActiveItem& active, const ItemUse& use, const std::uint64_t now) { return active.Ready(now) && !use.Using(); }

// A use of an item begins at now, over seconds (JudgeUse has said it may): the weapon in hand (0: none keeps a state)
// stops its reload; the pose puts it away from the use itself (HeldChangeOf).
inline void BeginUse(ItemUse& use, const K::EntityId item, const std::uint32_t definition, const double seconds, const K::EntityId inHand,
                     K::Query<K::Write<WeaponTiming>>& timings, const std::uint64_t now, const std::uint64_t step) {
    if (inHand != 0) StopReload(timings, inHand);
    use = ItemUse{item, definition, now, now + sim::TicksFor(seconds, step)};
}
// A use, if there is one, ends, done or not.
inline void EndUse(K::Mut<ItemUse>& use) {
    if (use.Read().Using()) use.Get() = ItemUse{};
}

// The weapons of a player moved between its slots: the hand goes with them (pvp-inventory-ui-layout declaration 11.9).
// Only the numbers of the slots change, so a hide or a draw under way goes on; what begins or carries on a change is
// SwitchWeapons alone. nowIn: the slot the weapon that was in a slot is in now (the slot itself: it is in no weapon slot
// of the player any more, or none was in it).
template <class NowIn>
void FollowWeapons(ActiveItem& active, const NowIn& nowIn) {
    active.slot = nowIn(active.slot);
    active.target = nowIn(active.target);
}

// The stacks a player carries of a caliber, in the one order items are put in and taken from (ItemTree::Places: the
// character's slots, then the worn containers'; inventory-i4-move declaration 4.8, the user's Q1 B): what a reload of a
// weapon of that caliber takes from. Stacks: any source of Stack.
template <class Held, class Items, class Stacks>
std::vector<K::EntityId> RoundStacks(const GameRules& rules, Held& held, Items& items, Stacks& stacks, const K::EntityId holder,
                                     const std::string& caliber) {
    std::vector<K::EntityId> found;
    const ItemTree tree = ItemTree::OfPlayer(rules, held, items, stacks, holder);
    for (const HeldEntry* entry : tree.InPlaceOrder()) {
        const sim::ItemDefinition* definition = tree.DefinitionOf(entry->item);
        if (!entry->count || definition == nullptr) continue;
        if (definition->ammoCaliber && *definition->ammoCaliber == caliber) found.push_back(entry->id);
    }
    return found;
}

} // namespace object_fps_pvp::world
