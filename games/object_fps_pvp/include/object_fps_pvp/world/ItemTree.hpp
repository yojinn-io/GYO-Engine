#pragma once

// The tree of what a holder carries (a player, a corpse, a loot chest, a container on the ground), as the item rules read it: each
// item with its slot and the holder it is in, the places in their one order, how deep a holder is and how deep an
// item's own tree goes. The bottom of the item rules: the plans (world/ItemPlans.hpp), the moves (MoveItems), the
// search (world/Search.hpp) and a reload's rounds read it; none of them walks HeldItems itself.
//
// Depth (flecs' ecs_get_depth): a player's root is 0 (OfPlayer), and so is that of a holder that stands where it is and is
// never picked up, a corpse or a loot chest (OfStanding); a container on the ground's is 1, where it goes when it is picked up (OfGround);
// an item is one deeper than the holder it is in. A tree may go no deeper than
// kMaxCarriedDepth: an item of height h fits in a holder of depth d when d + h <= kMaxCarriedDepth.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace object_fps_pvp::world {

// One item of a tree: its entity, its slot, its item, its stack's count (none: it does not stack) and the holder it is
// in (the root, or a container in the tree), whose slot list numbers slot.
struct HeldEntry final {
    K::EntityId id = 0;
    std::uint32_t slot = 0;
    Item item;
    std::optional<std::uint32_t> count;
    K::EntityId in = 0;
};

// A place an item can be put in: a slot (from 1) of a holder (the root, or a container in the tree), the slot's kind
// and the holder's depth.
struct HeldPlace final {
    K::EntityId holder = 0;
    std::uint32_t slot = 0;
    std::string_view kind;
    std::uint32_t depth = 0;
};

// The Queries a tree is read through by a System (a World reads it as well: each a Get<T>(id)).
using PickupHeldQuery = K::Query<K::Read<HeldItems>>;
using PickupInQuery = K::Query<K::Read<Item>, K::Read<ItemIn>>;

// The character a corpse's player played: its equipment slots and its rig (none: the content has no character). 0 is
// the players' (rules.slots, rules.character), the only character there is until a character table is read.
struct CorpseCharacter final {
    std::span<const sim::EquipmentSlot> slots;
    const character::CharacterRig* rig = nullptr;
};
[[nodiscard]] CorpseCharacter CharacterOf(const GameRules& rules, const Corpse& corpse);
// A corpse's slot list: its character's (CharacterOf).
[[nodiscard]] inline std::span<const sim::EquipmentSlot> CorpseSlots(const GameRules& rules, const Corpse& corpse) { return CharacterOf(rules, corpse).slots; }

// The slot list of a holder that stands where it is and is searched there (never picked up); nullopt: the entity is none.
// The one place that says which kinds there are: the search, the moves and the Client's page all ask here, so a new kind
// is a line here. holders gives each kind's component (a Get<T>(id): StandingHolders, or a World).
template <class Holders>
[[nodiscard]] std::optional<std::span<const sim::EquipmentSlot>> StandingSlots(const GameRules& rules, const Holders& holders, const K::EntityId id) {
    if (const Corpse* corpse = holders.template Get<Corpse>(id)) return CorpseSlots(rules, *corpse);
    if (const LootChest* chest = holders.template Get<LootChest>(id)) return ChestSlots(*chest);
    return std::nullopt;
}

// The standing holders as a System reads them, as one parameter (a named struct; target/kernel DI-KS 1).
struct StandingHolders final {
    using ParamFields = K::TypeList<K::Query<K::Read<Corpse>>, K::Query<K::Read<LootChest>>>;
    K::Query<K::Read<Corpse>> corpses;
    K::Query<K::Read<LootChest>> chests;
    template <class T>
    [[nodiscard]] const T* Get(const K::EntityId id) const {
        if constexpr (std::is_same_v<T, LootChest>) {
            return chests.template Get<T>(id);
        } else {
            return corpses.template Get<T>(id);
        }
    }
};

class ItemTree final {
public:
    // root: the holder; own: its slot list (a player's: the character's; a container's: its definition's); depth: the
    // root's; entries: its items, each in the root or in another of them.
    ItemTree(const GameRules& rules, K::EntityId root, std::span<const sim::EquipmentSlot> own, std::uint32_t depth,
             std::vector<HeldEntry> entries);

    // A player's tree, read once down its HeldItems in pre-order: held gives HeldItems, items gives Item and ItemIn,
    // stacks gives Stack. An item without Item or ItemIn is not in the tree; none deeper than kMaxCarriedDepth.
    template <class Held, class Items, class Stacks>
    [[nodiscard]] static ItemTree OfPlayer(const GameRules& rules, const Held& held, const Items& items, const Stacks& stacks,
                                           K::EntityId player) {
        return Of(rules, held, items, stacks, player, rules.slots, 0);
    }
    // A standing holder's tree (slots: its slot list, StandingSlots), read as OfPlayer's.
    template <class Held, class Items, class Stacks>
    [[nodiscard]] static ItemTree OfStanding(const GameRules& rules, const Held& held, const Items& items, const Stacks& stacks,
                                             K::EntityId holder, std::span<const sim::EquipmentSlot> slots) {
        return Of(rules, held, items, stacks, holder, slots, 0);
    }
    // A container on the ground's tree (definition: the container's, which the rules know), read as OfPlayer's.
    template <class Held, class Items, class Stacks>
    [[nodiscard]] static ItemTree OfGround(const GameRules& rules, const Held& held, const Items& items, const Stacks& stacks,
                                           K::EntityId holder, std::uint32_t definition) {
        return Of(rules, held, items, stacks, holder, rules.items[definition].container, 1);
    }

    [[nodiscard]] K::EntityId Root() const noexcept { return root_; }
    [[nodiscard]] const GameRules& Rules() const noexcept { return *rules_; }
    // An item's definition (nullptr: one the rules do not know, as a save may name): the one place the item rules look
    // a definition up. An item the rules do not know has no slots, goes into none and is no ammunition.
    [[nodiscard]] const sim::ItemDefinition* DefinitionOf(const Item& item) const;
    [[nodiscard]] const std::vector<HeldEntry>& Entries() const noexcept { return entries_; }
    [[nodiscard]] const HeldEntry* Find(K::EntityId id) const;
    // Whether the holder is the root or an item in the tree.
    [[nodiscard]] bool Holds(K::EntityId holder) const { return holder == root_ || Find(holder) != nullptr; }
    // A holder's slot list (empty: an item that is no container, or one that is shut where it is, HoldsIn).
    [[nodiscard]] std::span<const sim::EquipmentSlot> SlotsOf(K::EntityId holder) const;
    // The item in a holder's slot (none: the slot is free).
    [[nodiscard]] const HeldEntry* In(K::EntityId holder, std::uint32_t slot) const;
    // How deep a holder in the tree is (the holder: the root or an item in the tree, as Holds says).
    [[nodiscard]] std::uint32_t DepthOf(K::EntityId holder) const;
    // How deep an item's own tree goes (1: it holds nothing); the root's: its whole tree.
    [[nodiscard]] std::uint32_t HeightOf(K::EntityId item) const;
    // Whether the holder is the item or inside it (the holder: as DepthOf's).
    [[nodiscard]] bool Within(K::EntityId holder, K::EntityId item) const;
    // The places in the one order items are put into them and taken from them (inventory-i4-move declaration 4.4; the
    // user's Q1 B): the root's own slots in their order; then its containers in pre-order -- at each level by slot, a
    // container's own slots (in its container list's order) before the containers inside it. A container with no slots
    // (SlotsOf) has no places; no place an item would go deeper than kMaxCarriedDepth from.
    [[nodiscard]] std::vector<HeldPlace> Places() const;
    // The items in the places' order.
    [[nodiscard]] std::vector<const HeldEntry*> InPlaceOrder() const;

    // The changes a tree takes; each keeps its indexes (an entry's holder and slot change only through Move, Graft).
    void Add(const HeldEntry& entry);
    // The item (in the tree) goes into the holder's slot, what is inside it with it.
    void Move(K::EntityId item, K::EntityId holder, std::uint32_t slot);
    // A stack's count (the item: a stack in the tree).
    void SetCount(K::EntityId item, std::uint32_t count);
    // The item and what is inside it leave the tree: they are returned, the item first.
    std::vector<HeldEntry> Take(K::EntityId item);
    // An item and what is inside it (subtree, the item first, as Take returns it) join the tree in a holder's slot: only
    // the item's holder and slot change.
    void Graft(std::vector<HeldEntry> subtree, K::EntityId holder, std::uint32_t slot);

    // What a System or a World reads of where an item is, without the whole tree (each a Get<T>(id), as Of reads):
    // the item in a holder's slot (0: none), the held item whose ItemIn names the slot -- never HeldItems' order;
    template <class Held, class Items>
    [[nodiscard]] static K::EntityId InSlot(const Held& held, const Items& items, K::EntityId holder, std::uint32_t slot);
    // and an item's outermost holder (the item itself when it is in none; a tree is no deeper than kMaxCarriedDepth).
    template <class Items>
    [[nodiscard]] static K::EntityId RootOf(const Items& items, K::EntityId item);

private:
    template <class Held, class Items, class Stacks>
    [[nodiscard]] static ItemTree Of(const GameRules& rules, const Held& held, const Items& items, const Stacks& stacks, K::EntityId root,
                                     std::span<const sim::EquipmentSlot> own, std::uint32_t depth);

    HeldEntry& At(K::EntityId id);
    // The items directly in a holder, by slot.
    [[nodiscard]] const std::vector<K::EntityId>& ChildrenOf(K::EntityId holder) const;
    void Link(const HeldEntry& entry);
    void Unlink(const HeldEntry& entry);
    void Index();

    const GameRules* rules_;
    K::EntityId root_;
    std::span<const sim::EquipmentSlot> own_;
    std::uint32_t depth_;
    std::vector<HeldEntry> entries_;
    // Each item's place in entries_, and each holder's items by slot (Bevy's Children: a holder's own list, so no
    // query walks every entry).
    std::map<K::EntityId, std::size_t> at_;
    std::map<K::EntityId, std::vector<K::EntityId>> children_;
};

template <class Held, class Items, class Stacks>
ItemTree ItemTree::Of(const GameRules& rules, const Held& held, const Items& items, const Stacks& stacks, const K::EntityId root,
                      const std::span<const sim::EquipmentSlot> own, const std::uint32_t depth) {
    std::vector<HeldEntry> entries;
    // at: the depth of the holder's items.
    const auto walk = [&](const auto& self, const K::EntityId holder, const std::uint32_t at) -> void {
        const HeldItems* list = held.template Get<HeldItems>(holder);
        if (list == nullptr || at > kMaxCarriedDepth) return;
        for (const K::EntityId id : *list) {
            const Item* item = items.template Get<Item>(id);
            const ItemIn* place = items.template Get<ItemIn>(id);
            if (item == nullptr || place == nullptr) continue;
            HeldEntry entry{id, place->slot, *item, std::nullopt, holder};
            if (const Stack* stack = stacks.template Get<Stack>(id)) entry.count = stack->count;
            entries.push_back(entry);
            self(self, id, at + 1);
        }
    };
    walk(walk, root, depth + 1);
    return ItemTree(rules, root, own, depth, std::move(entries));
}

template <class Held, class Items>
K::EntityId ItemTree::InSlot(const Held& held, const Items& items, const K::EntityId holder, const std::uint32_t slot) {
    const HeldItems* list = held.template Get<HeldItems>(holder);
    if (list == nullptr || slot == 0) return 0;
    for (const K::EntityId id : *list) {
        const ItemIn* in = items.template Get<ItemIn>(id);
        if (in != nullptr && in->slot == slot) return id;
    }
    return 0;
}

template <class Items>
K::EntityId ItemTree::RootOf(const Items& items, K::EntityId item) {
    for (std::uint32_t depth = 0; depth <= kMaxCarriedDepth; ++depth) {
        const ItemIn* up = items.template Get<ItemIn>(item);
        if (up == nullptr) break;
        item = up->holder;
    }
    return item;
}

} // namespace object_fps_pvp::world
