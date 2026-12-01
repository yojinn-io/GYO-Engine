#pragma once

// What a player enters a match carrying (inventory-i1 declaration 3.4; integration declaration S7): a list of items,
// each its definition's id, the equipment slot it goes in (by name) and its state (a weapon's magazine, a stack's
// count). The Match's way in (single player the same): when a player is made, its list (CarriedAtEntry, by user) is
// made into item entities in its slots (SeatPlayers, SpawnLocalPlayer). Who fills the list is not the World's: the save
// batch does (from the wire or the disk); until then every player enters with nothing.

#include "object_fps_pvp/world/Components.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

struct CarriedItem final {
    std::string item;          // the item definition's id
    std::string slot;          // the equipment slot's name
    std::uint32_t rounds = 0;  // a weapon's Magazine (0 for items without a magazine)
    std::uint32_t count = 0;   // a stackable item's Stack (0 for others)
    friend bool operator==(const CarriedItem&, const CarriedItem&) = default;
};

// An entry of a list that was not made: whose, which, and why. The rest of the list is made; what to do about it is not
// the World's (the errors say what happened, the caller decides).
struct CarriedRefusal final {
    std::uint64_t userId = 0;
    std::string item;
    std::string slot;
    std::string reason;
    friend bool operator==(const CarriedRefusal&, const CarriedRefusal&) = default;
};

// The lists by user (a Resource; empty: every player enters with nothing; a list is taken out when its user's player
// is made from it), and the entries refused so far (appended then). Not decision data: the items it makes are.
struct CarriedAtEntry final {
    std::map<std::uint64_t, std::vector<CarriedItem>> byUser;
    std::vector<CarriedRefusal> refused;
};
void HashValue(K::Hasher&, const CarriedAtEntry&);

// One item a list makes: its Item, its slot, whether it is a weapon (WeaponTiming), its Magazine (a weapon with a
// magazine) and its Stack (a stackable item).
struct PlannedItem final {
    Item item;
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

// What a list makes: the items in the list's order, the entries refused, and the player's ActiveItem (the first slot,
// in the character's order, that holds a weapon; 0: none).
struct CarriedPlan final {
    std::vector<PlannedItem> items;
    std::vector<CarriedRefusal> refused;
    ActiveItem active;
};

// Checks a user's list against the rules. An entry is refused when its id is no item's, the character has no slot of
// its name, the item does not go in that kind of slot, an earlier entry took the slot, rounds is above the magazine's
// capacity or given to an item without a magazine, or count is 0 or above the stack for a stackable item, or given to
// one that does not stack.
[[nodiscard]] CarriedPlan PlanCarried(const GameRules& rules, std::uint64_t userId, std::span<const CarriedItem> list);

// The first slot, in the character's order, among the slots given that holds a weapon (0: none): a player's ActiveItem
// when it is made and when it respawns.
[[nodiscard]] std::uint32_t FirstWeaponSlot(const GameRules& rules, std::span<const std::pair<std::uint32_t, Item>> held);

// What a plan's items are made of, the one mapping both ways of making them use: each item is spawned with its Item and
// its ItemIn (spawn(Item, ItemIn) -> Result<EntityId, KernelError>), then given what its kind has (insert(entity,
// component)): a weapon its WeaponTiming, one with a magazine its Magazine, a stackable item its Stack.
template <class Spawn, class Insert>
GYO::Engine::Base::Result<void, K::KernelError> MakeCarried(const CarriedPlan& plan, const K::EntityId holder, Spawn&& spawn, Insert&& insert) {
    for (const PlannedItem& item : plan.items) {
        auto id = spawn(item.item, ItemIn{holder, item.slot});
        if (!id) return GYO::Engine::Base::Err(std::move(id).error());
        if (item.weapon) insert(*id, WeaponTiming{});
        if (item.magazine) insert(*id, *item.magazine);
        if (item.stack) insert(*id, *item.stack);
    }
    return {};
}

// Puts a plan's items into a World at the ids from nextId on (advanced) and sets the holder's ActiveItem: what the
// entry does (MakeCarried), for a test or a script that puts its players in itself.
void PutCarried(K::World& world, K::EntityId holder, const CarriedPlan& plan, K::EntityId& nextId);

// The entry's list of a user, taken out of the lists (it is used once) and planned; its refusals appended to the
// lists' (CarriedAtEntry::refused). nullopt: the user has no list.
[[nodiscard]] std::optional<CarriedPlan> TakeCarried(const GameRules& rules, CarriedAtEntry& carried, std::uint64_t userId);

} // namespace object_fps_pvp::world
