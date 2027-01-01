#pragma once

// The item rules as pure plans over holders' trees (world/ItemTree.hpp): whether an item goes into a place, what picking
// an item up does, what a player's request to move an item does. None reads the World: the authority carries a plan out
// (MoveItems); a Client's prompt, a merchant and the stash read the same plans.

#include "object_fps_pvp/world/ItemOps.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

// What has been revealed to a searcher (world/Search.hpp): read through a reference only, so the plans do not bring the
// search's wire forms and registration with them.
struct Revealed;

// What goes into a place: the item, its id in the tree it is in (none: in no tree, an item on the ground), and how deep
// its own tree goes (1: nothing inside it; ItemTree::HeightOf).
struct Placing final {
    Item item;
    std::optional<K::EntityId> id;
    std::uint32_t height = 1;
};

// Why an item does not go into a holder's slot, checked in this order:
//   NoSuchSlot  the holder has no such slot (or is no holder in the tree: ItemTree::AllSlotsOf)
//   WrongKind   the slot's kind is none the item goes in (an item the rules do not know goes in none)
//   Cycle       the holder is the item or inside it
//   TooDeep     the item's tree would go deeper than kMaxCarriedDepth from there
//   Taken       another item is in the slot
enum class PlaceProblem : std::uint8_t { NoSuchSlot, WrongKind, Cycle, TooDeep, Taken };

// The one check of a place: the first problem in the order above (none: the item goes there).
[[nodiscard]] std::optional<PlaceProblem> CheckPlace(const ItemTree& into, const Placing& what, K::EntityId holder, std::uint32_t slot);
// How many of count go onto a stack of the same item that has there of them (none: it is full, or does not stack).
[[nodiscard]] std::uint32_t StackTakes(const sim::ItemDefinition& definition, std::uint32_t there, std::uint32_t count);

// What one holder takes of an item, first onto its stacks of the same item by slot, each up to the item's stack, then
// what is left whole into its first free slot (what a Stow does, and a pickup at each holder it comes to). problem:
// nothing goes in, and why -- of the slot that came nearest to taking it (the last problem in PlaceProblem's order).
struct HolderTakes final {
    struct Onto final {
        K::EntityId stack = 0;
        std::uint32_t count = 0;
    };
    std::optional<PlaceProblem> problem;
    std::vector<Onto> onto;
    std::uint32_t slot = 0;  // where what is left goes (0: nowhere, or nothing is left)
    std::uint32_t left = 0;  // of a stack, what does not go in
};
// count: how many of a stack (none: the item does not stack). revealed: what the one who puts it there knows of a tree it
// searches (nullptr: all of it) -- an item not revealed only takes up its slot, so nothing is told of it.
[[nodiscard]] HolderTakes TakenBy(const ItemTree& into, const Placing& what, std::optional<std::uint32_t> count, K::EntityId holder,
                                  const Revealed* revealed = nullptr);

// The trees a player's request reaches: its own and (inventory-i4-search) the tree of the holder it searches, with what
// has been revealed to it.
struct SearchedReach final {
    const ItemTree& tree;
    const Revealed& revealed;
};
struct MoveReach final {
    const ItemTree& own;
    std::optional<SearchedReach> searched;  // none: it searches nothing
};
// Which of the reached trees.
enum class Reached : std::uint8_t { Own, Searched };

// One change a request makes to the trees:
//   PlaceItem   the item and what is inside it go into the holder's free slot
//   MoveCount   count of a stack goes onto another stack of the same item (the stack it leaves at 0 is gone)
//   SplitNew    count of a stack becomes a new stack in the holder's free slot
//   SwapItems   the item and the one in the slot it was put on, each with what is inside it, take each other's place
//               (not between two holders where either is worn, sim::EquipmentSlot::wear)
//   DetachItem  the item and what is inside it leave the trees (a drop)
struct PlaceItem final {
    K::EntityId item = 0;
    K::EntityId holder = 0;
    std::uint32_t slot = 0;
};
struct MoveCount final {
    K::EntityId from = 0;
    K::EntityId onto = 0;
    std::uint32_t count = 0;
};
struct SplitNew final {
    K::EntityId from = 0;
    K::EntityId holder = 0;
    std::uint32_t slot = 0;
    std::uint32_t count = 0;
    Item item;
};
struct SwapItems final {
    K::EntityId item = 0;
    K::EntityId with = 0;
};
struct DetachItem final {
    K::EntityId item = 0;
};
using MoveEffect = std::variant<PlaceItem, MoveCount, SplitNew, SwapItems, DetachItem>;
// One function for each kind of MoveEffect, for std::visit: a kind no function takes does not compile.
template <class... Each>
struct EachEffect final : Each... {
    using Each::operator()...;
};
template <class... Each>
EachEffect(Each...) -> EachEffect<Each...>;

// Why an item stays on the ground: a weapon (an item that does not stack) has no free slot of its kinds; a stack fits
// in no stack of its own kind and no free slot.
enum class PickupRefusal : std::uint8_t { NoSlot = 0, NoRoom = 1 };

// What picking an item up does (the one rule: the authority's pickup, the Client's prompt, a merchant's and the stash's
// placing into a save; inventory-i2 declaration 4.5, inventory-i4-move declaration 4.4), through the places in their
// order (ItemTree::Places):
//   - an item that does not stack goes whole into the first free place of a kind it goes in, a container first into one
//     where it is open (world::HoldsIn: a pack is worn before it is put in a pocket);
//   - a stack adds its rounds to the holder's stacks of the same item, in the places' order, each up to the item's
//     stack; what is left goes whole into the first free place of its kinds; what is left after that stays where it
//     was (the same entity, its count the rest).
// id: the item's own id (it is in none of the tree's holders; the effects name it by it). height: how deep the item's own
// tree goes (1: nothing inside it; ItemTree::HeightOf). A place is free for the item when CheckPlace finds no problem
// there. refused: nothing moves. Otherwise effects, in order: a MoveCount from the item onto each held stack it adds to,
// then a PlaceItem of the item into its place when it goes in whole; left, the count that stays (0: none stays, or it
// moved whole).
struct PickupPlan final {
    std::optional<PickupRefusal> refused;
    std::vector<MoveEffect> effects;
    std::uint32_t left = 0;
};
[[nodiscard]] PickupPlan PlanPickup(const ItemTree& tree, K::EntityId id, const Item& item, std::optional<std::uint32_t> count,
                                    std::uint32_t height);

// What comes into a slot of the root emptied of a definition's last: the first other stack of it, whole, in the places'
// order (none: the slot has an item again, or the tree holds no more of it).
[[nodiscard]] std::optional<PlaceItem> PlanRefill(const ItemTree& tree, std::uint32_t slot, std::uint32_t definition);

// What a request does: its effects in order (none: the item is there already; more than one: a Stow's stacks added to,
// then the slot the rest goes into), the trees the item comes from and goes into, and left (the count that did not go).
struct MovePlan final {
    std::vector<MoveEffect> effects;
    Reached from = Reached::Own;
    Reached into = Reached::Own;
    std::uint32_t left = 0;
};
// The item is in no tree reached: whether it is gone or out of reach only the World tells.
struct NotHeld final {};
// A request decided: not held, refused (the order of ItemRefusal's list from OutOfReach on), or its plan.
using MoveDecision = std::variant<NotHeld, ItemRefusal, MovePlan>;
[[nodiscard]] MoveDecision PlanMove(const MoveReach& reach, const ItemOp& op);

// What an item brought from outside the World does (it is in no tree and on no ground): how many of a stack go onto the
// stacks there; where what is left of it goes whole (none: nowhere, or nothing is left); the item whose place it takes,
// which leaves the World; and how many of a stack do not go in.
struct BringPlan final {
    std::vector<HolderTakes::Onto> onto;
    std::optional<ItemIn> place;
    std::optional<K::EntityId> out;
    std::uint32_t left = 0;
};
// op: a TakeOut's holder and slot (both 0: where a pickup puts it, PlanPickup); what's id: none.
[[nodiscard]] std::variant<ItemRefusal, BringPlan> PlanBring(const ItemTree& tree, const Placing& what, std::optional<std::uint32_t> count, const ItemOp& op);

// An item brought from outside the World, checked (PlanBrought): what it makes, and how it is judged where it goes.
struct Brought final {
    CarriedPlan plan;
    Placing what;
    std::optional<std::uint32_t> count;
};
// nullopt: BadItem.
[[nodiscard]] std::optional<Brought> CheckBrought(const GameRules& rules, const CarriedItem& item);
// What it makes once it is known where it goes: its first item in its place, and of a stack what the stacks there did not take.
[[nodiscard]] CarriedPlan Placed(const Brought& brought, const BringPlan& bring);
// Those items as a tree has them, once each has its id (ids: in the plan's order).
[[nodiscard]] std::vector<HeldEntry> EntriesOf(const CarriedPlan& plan, std::span<const K::EntityId> ids, K::EntityId holder);

// Why parts of the tree do not leave the World, of the first that does not (none: all of them do).
using PartsRefused = std::variant<NotHeld, ItemRefusal>;
[[nodiscard]] std::optional<PartsRefused> JudgeParts(const ItemTree& own, std::span<const ItemPart> parts);
// How many of the entry a part of it takes when more are left (none: it goes whole).
[[nodiscard]] std::optional<std::uint32_t> SomeOf(const HeldEntry& entry, const ItemPart& part);

// A Give decided: the parts leave first, so that the places they leave are free for what is brought, each item where a
// pickup puts it with those before it there already. Tried on a copy of the tree, whole or not at all: refused, for the
// first part or item that does not go; or what is brought, checked, in its order. Who asks for it shows by this, and the
// authority carries out what it decides.
struct TradePlan final {
    std::vector<Brought> brought;
    // The copy as it leaves it, with ids no item has for what is brought, and where each went in it.
    ItemTree after;
    std::vector<BringPlan> places;
};
using TradeDecision = std::variant<NotHeld, ItemRefusal, TradePlan>;
[[nodiscard]] TradeDecision PlanTrade(const ItemTree& own, std::span<const ItemPart> parts, std::span<const CarriedItem> brought);

} // namespace object_fps_pvp::world
