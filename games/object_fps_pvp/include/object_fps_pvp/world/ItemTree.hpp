#pragma once

// The tree of what a holder carries (a player, or a container on the ground), as the item rules read it: each item
// with its slot and the container it is in, the places in their one order, and how deep a tree goes. The bottom of
// the item rules: the plans (world/ItemPlans.hpp), the moves (MoveItems), the search (world/Search.hpp) and a reload's
// rounds read it.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// One item a holder has, as PlanPickup reads it: its entity, its slot, its item, its stack's count (none: it does not
// stack) and what holds it: in, the container among the holder's items it is inside (0: the holder itself), whose
// slot list slot numbers (inventory-i4-move declaration 4.4).
struct HeldEntry final {
    K::EntityId id = 0;
    std::uint32_t slot = 0;
    Item item;
    std::optional<std::uint32_t> count;
    K::EntityId in = 0;
};

// A place an item can be put in: a slot (from 1) of the holder itself (in 0) or of a container among its items, the
// slot's kind, and how deep an item put there is (1: the holder's own slot; what is inside a container one deeper).
struct HeldPlace final {
    K::EntityId in = 0;
    std::uint32_t slot = 0;
    std::string_view kind;
    std::uint32_t depth = 1;
};

// The places of a holder in the one order items are put into them and taken from them (inventory-i4-move declaration
// 4.4; the user's Q1 B): the holder's own slots in their order; then its containers in pre-order -- at each level by
// slot, a container's own slots (in its container list's order) before the containers inside it. A container whose
// definition the rules do not know has no places; none deeper than kMaxCarriedDepth. The holder's own slots are the
// character's (a player); own gives another holder's (a container on the ground: its definition's container list).
[[nodiscard]] std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, std::span<const HeldEntry> held);
[[nodiscard]] std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, std::span<const HeldEntry> held,
                                                   std::span<const sim::EquipmentSlot> own);

// The holder's items as PlanPickup reads them -- its own and, down its containers, what is inside them (each with the
// container it is in) -- through whatever reads them (a System's Queries, or a World): held gives HeldItems, items
// gives Item and ItemIn, stacks gives Stack (each a Get<T>(id)). No deeper than kMaxCarriedDepth.
using PickupHeldQuery = K::Query<K::Read<HeldItems>>;
using PickupInQuery = K::Query<K::Read<Item>, K::Read<ItemIn>>;
template <class Held, class Items, class Stacks>
[[nodiscard]] std::vector<HeldEntry> HeldEntries(const Held& held, const Items& items, const Stacks& stacks, const K::EntityId holder) {
    std::vector<HeldEntry> entries;
    const auto walk = [&](const auto& self, const K::EntityId at, const K::EntityId in, const std::uint32_t depth) -> void {
        const HeldItems* list = held.template Get<HeldItems>(at);
        if (list == nullptr || depth > kMaxCarriedDepth) return;
        for (const K::EntityId id : *list) {
            const Item* item = items.template Get<Item>(id);
            const ItemIn* place = items.template Get<ItemIn>(id);
            if (item == nullptr || place == nullptr) continue;
            HeldEntry entry{id, place->slot, *item, std::nullopt, in};
            if (const Stack* stack = stacks.template Get<Stack>(id)) entry.count = stack->count;
            entries.push_back(entry);
            self(self, id, id, depth + 1);
        }
    };
    walk(walk, holder, 0, 1);
    return entries;
}

// How deep an item's own tree goes (1: it holds nothing), down its HeldItems; no deeper than kMaxCarriedDepth + 1 (a
// tree that deep fits nowhere anyway).
template <class Held>
[[nodiscard]] std::uint32_t HeldHeight(const Held& held, const K::EntityId item, const std::uint32_t depth = 1) {
    std::uint32_t height = 1;
    const HeldItems* list = held.template Get<HeldItems>(item);
    if (list == nullptr || depth > kMaxCarriedDepth) return height;
    for (const K::EntityId inner : *list) height = std::max(height, 1 + HeldHeight(held, inner, depth + 1));
    return height;
}

} // namespace object_fps_pvp::world
