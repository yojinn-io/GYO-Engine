#pragma once

// What a player enters a match carrying (inventory-i1 declaration 3.4; integration declaration S7): a list of items,
// each its definition's id, the equipment slot it goes in (by name), its state (a weapon's magazine, a stack's count)
// and, for a container, the items inside it (a tree: inventory-i4-data declaration 4.4). The Match's way in (single
// player the same): when a player is made, its list (CarriedAtEntry, by user) is made into item entities in its slots
// (SeatPlayers, SpawnLocalPlayer). Who fills the list is not the World's: the save
// batch does (from the wire or the disk); until then every player enters with nothing.

#include "object_fps_pvp/world/Components.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

struct CarriedItem final {
    std::string item;                     // the item definition's id
    std::string slot;                     // the slot's name: the character's at the top, its container's inside one
    std::uint32_t rounds = 0;             // a weapon's Magazine (0 for items without a magazine)
    std::uint32_t count = 0;              // a stackable item's Stack (0 for others)
    std::vector<CarriedItem> contents{};  // the items inside it (a container's; empty for others)
    friend bool operator==(const CarriedItem&, const CarriedItem&) = default;
};

// The deepest a tree of carried items goes (the top is depth 1), and the most items in one tree: what the save and the
// wire read, against broken data making the walk endless (not how much a player may carry).
inline constexpr std::uint32_t kMaxCarriedDepth = 8;
inline constexpr std::size_t kMaxCarriedItems = 65535;

// The items of a tree, each counted with what is inside it.
[[nodiscard]] std::size_t CarriedCount(std::span<const CarriedItem> list);
// How deep a tree goes (0: empty; 1: no item holds another).
[[nodiscard]] std::size_t CarriedHeight(std::span<const CarriedItem> list);

// An entry of a list that was not made: whose, which (its item and slot, and its place in the tree: index is its
// number in pre-order, each item before what is inside it, from 0), and why. The rest of the list is made; what is
// inside a refused item is not; what to do about it is not the World's (the errors say what happened, the caller
// decides).
struct CarriedRefusal final {
    std::uint64_t userId = 0;
    std::string item;
    std::string slot;
    std::string reason;
    std::uint32_t index = 0;
    friend bool operator==(const CarriedRefusal&, const CarriedRefusal&) = default;
};

// The lists by user (a Resource; empty: every player enters with nothing; a list is taken out when its user's player
// is made from it), and the entries refused so far (appended then). Not decision data: the items it makes are.
struct CarriedAtEntry final {
    static constexpr bool kInSummary = false;
    std::map<std::uint64_t, std::vector<CarriedItem>> byUser;
    std::vector<CarriedRefusal> refused;
};

// One item a list makes: its Item, its holder (parent: the place in the plan of the container it goes in, before it;
// nullopt: the player), its slot (in its holder's list), whether it is a weapon (WeaponTiming), its Magazine (a weapon
// with a magazine) and its Stack (a stackable item).
struct PlannedItem final {
    Item item;
    std::optional<std::uint32_t> parent;
    std::uint32_t slot = 0;
    bool weapon = false;
    std::optional<Magazine> magazine;
    std::optional<Stack> stack;
};

// One item as a list or a placement gives it (its definition and its state), checked against the rules: what an item
// entity is made with, wherever it goes (a slot, the ground).
struct ItemInstance final {
    Item item;
    bool weapon = false;
    std::optional<Magazine> magazine;
    std::optional<Stack> stack;
};

// The index of the item whose id this is (nullopt: none).
[[nodiscard]] std::optional<std::uint32_t> FindItem(const ItemTables& tables, std::string_view id);
[[nodiscard]] std::optional<std::uint32_t> FindItem(const GameRules& rules, std::string_view id);

// The instance of the item `definition` (an index into the item table) with this state. nullopt with the reason: rounds
// above the magazine's capacity or given to an item without a magazine; count 0 or above the stack for a stackable
// item, or given to one that does not stack. The one check a list's entry (PlanCarried) and a placement on the ground
// (the pickups set) pass.
[[nodiscard]] std::optional<ItemInstance> PlanInstance(const ItemTables& tables, std::uint32_t definition, std::uint32_t rounds,
                                                       std::uint32_t count, std::string& reason);
[[nodiscard]] std::optional<ItemInstance> PlanInstance(const GameRules& rules, std::uint32_t definition, std::uint32_t rounds,
                                                       std::uint32_t count, std::string& reason);

// What a list makes: the items in pre-order (a container before what is inside it), the entries refused, and the
// player's ActiveItem (the first of the character's slots, in its order, that holds a weapon; 0: none).
struct CarriedPlan final {
    std::vector<PlannedItem> items;
    std::vector<CarriedRefusal> refused;
    ActiveItem active;
};

// The items as a plan that puts each in the next slot of its holder, from the first (a loot chest's, a monster's corpse's).
[[nodiscard]] CarriedPlan PlanFromFirstSlot(std::vector<ItemInstance> items);

// Checks a user's list against the rules, each item where it is in the tree. An entry is refused when its id is no
// item's, its holder (the character at the top, the container it is inside) has no slot of its name, the item does not
// go in that kind of slot, an earlier entry of the holder took the slot, rounds is above the magazine's capacity or
// given to an item without a magazine, count is 0 or above the stack for a stackable item or given to one that does not
// stack, or it has contents but is not a container. A refused entry is refused with what is inside it (one refusal).
[[nodiscard]] CarriedPlan PlanCarried(const GameRules& rules, std::uint64_t userId, std::span<const CarriedItem> list);

// One item with what is inside it, brought into the World by itself: the plan's first item, its slot whoever brings it
// chooses (0 here), checked as an entry of a list is. nullopt: it or something inside it is refused (nothing of a brought
// item is left out).
[[nodiscard]] std::optional<CarriedPlan> PlanBrought(const GameRules& rules, const CarriedItem& item);

// Whether a weapon in this slot of the character can be held in hand (EquipmentSlot::wield): the one rule for a select, a
// weapon picked up, an entry and a respawn. A weapon in another slot (a pocket) is carried until it is moved. Slot 0 is no
// slot: false.
[[nodiscard]] bool CanWield(const GameRules& rules, std::uint32_t slot);

// Whether an item of this definition is open in the slot (nullptr: in none, as in the stash), taking items and showing
// its slots: one the character can wear (it goes in a slot of EquipmentSlot::wear) only in such a slot; any other
// container anywhere. Off the body such a container is shut: nothing is put into it or taken out of it unless it is named
// (ItemTree::AllSlotsOf); on the ground it is in no holder and this is not asked.
[[nodiscard]] bool HoldsIn(const GameRules& rules, const sim::ItemDefinition& item, const sim::EquipmentSlot* slot);

// Whether an item goes out of the World as it is, to be kept outside it (a stash): empty, or a container that is open there
// (HoldsIn in no slot) -- what is in a shut one could not be seen or taken out.
[[nodiscard]] bool CanPutAway(const GameRules& rules, const sim::ItemDefinition& item, bool empty);

// The first slot, in the character's order, among the slots given that holds a weapon and can wield it (0: none): a
// player's ActiveItem when it is made and when it respawns. The slots given are the character's (what is inside a container is not held
// in hand).
[[nodiscard]] std::uint32_t FirstWeaponSlot(const GameRules& rules, std::span<const std::pair<std::uint32_t, Item>> held);

// What a planned item's kind has, given to its entity (insert(entity, component)): the one place that says it. A new state
// is one PlanWear tells two items of a kind apart by too (world/WearItems.cpp).
template <class Insert>
void InsertStates(const PlannedItem& item, const K::EntityId id, Insert&& insert) {
    if (item.weapon) insert(id, WeaponTiming{});
    if (item.magazine) insert(id, *item.magazine);
    if (item.stack) insert(id, *item.stack);
}

// What a plan's items are made of, the one mapping both ways of making them use: each item, in the plan's order (a
// container before what is inside it), is spawned with its Item and its ItemIn (spawn(Item, ItemIn) -> Result<EntityId,
// KernelError>; its holder the player or the container made for its parent), then given what its kind has
// (InsertStates): a weapon its WeaponTiming, one with a magazine its Magazine, a stackable item its Stack.
template <class Spawn, class Insert>
GYO::Engine::Base::Result<void, K::KernelError> MakeCarried(const CarriedPlan& plan, const K::EntityId holder, Spawn&& spawn, Insert&& insert) {
    std::vector<K::EntityId> made;
    made.reserve(plan.items.size());
    for (const PlannedItem& item : plan.items) {
        GYO_ASSERT(!item.parent || *item.parent < made.size());  // a plan puts a container before what is inside it
        auto id = spawn(item.item, ItemIn{item.parent ? made[*item.parent] : holder, item.slot});
        if (!id) return GYO::Engine::Base::Err(std::move(id).error());
        made.push_back(*id);
        InsertStates(item, *id, insert);
    }
    return {};
}

// Puts a plan's items into a World at the ids from nextId on (advanced) and sets the holder's ActiveItem: what the
// entry does (MakeCarried), for a test or a script that puts its players in itself.
void PutCarried(K::World& world, K::EntityId holder, const CarriedPlan& plan, K::EntityId& nextId);

// The entry's list of a user, taken out of the lists (it is used once) and planned; its refusals appended to the
// lists' (CarriedAtEntry::refused). nullopt: the user has no list.
[[nodiscard]] std::optional<CarriedPlan> TakeCarried(const GameRules& rules, CarriedAtEntry& carried, std::uint64_t userId);

namespace detail {

// The items holder holds, named by its slots (its list), each container's down to depth kMaxCarriedDepth.
template <class Held, class Items, class States>
[[nodiscard]] std::vector<CarriedItem> CarriedIn(const GameRules& rules, const Held& held, const Items& items, const States& states,
                                                 const K::EntityId holder, const std::span<const sim::EquipmentSlot> slots,
                                                 const std::uint32_t depth) {
    std::vector<std::pair<std::uint32_t, CarriedItem>> found;
    if (const HeldItems* list = held.template Get<HeldItems>(holder)) {
        for (const K::EntityId id : *list) {
            const Item* item = items.template Get<Item>(id);
            const ItemIn* in = items.template Get<ItemIn>(id);
            if (item == nullptr || in == nullptr) continue;
            const sim::ItemDefinition& definition = rules.items[item->definition];
            GYO_ASSERT(in->slot >= 1 && in->slot <= slots.size());  // an ItemIn names a slot of its holder's list
            CarriedItem entry{definition.id, slots[in->slot - 1].name, 0, 0, {}};
            if (const Magazine* magazine = states.template Get<Magazine>(id)) entry.rounds = magazine->rounds;
            if (const Stack* stack = states.template Get<Stack>(id)) entry.count = stack->count;
            if (!definition.container.empty() && depth < kMaxCarriedDepth) {
                entry.contents = CarriedIn(rules, held, items, states, id, definition.container, depth + 1);
            }
            found.emplace_back(in->slot, std::move(entry));
        }
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<CarriedItem> carried;
    carried.reserve(found.size());
    for (auto& [slot, entry] : found) carried.push_back(std::move(entry));
    return carried;
}

} // namespace detail

// What a holder carries, as a list of the entry's kind (integration declaration S7; what a save keeps and a settlement
// gives back): each held item with an ItemIn as its definition's id, its slot's name, its Magazine's rounds, its Stack's
// count (0 when it has none) and, for a container, what it holds the same way (inventory-i4-data declaration 4.7), each
// level in its slots' order (the holder's list, never HeldItems' order). A holder with an Item is an item (its slots its
// container's); one without is a player (the character's). Read through any source with Get<T>(entity) -> const T*:
// held gives HeldItems, items gives Item and ItemIn, states gives Magazine and Stack (a System's Queries, or a World).
template <class Held, class Items, class States>
[[nodiscard]] std::vector<CarriedItem> CarriedOf(const GameRules& rules, const Held& held, const Items& items, const States& states,
                                                 const K::EntityId holder) {
    const Item* self = items.template Get<Item>(holder);
    const std::span<const sim::EquipmentSlot> slots = self != nullptr ? std::span<const sim::EquipmentSlot>(rules.items[self->definition].container)
                                                                      : std::span<const sim::EquipmentSlot>(rules.characters.Player().equipmentSlots);
    return detail::CarriedIn(rules, held, items, states, holder, slots, 1);
}

// A player's CarriedOf in a World, by the World's GameRules (none: nothing).
[[nodiscard]] std::vector<CarriedItem> CarriedOf(K::World& world, K::EntityId player);

} // namespace object_fps_pvp::world
