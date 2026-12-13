#pragma once

// The item rules as pure plans over holders' trees (world/ItemTree.hpp): whether an item goes into a place, what picking
// an item up does, what a player's request to move an item does. None reads the World: the authority carries a plan out
// (MoveItems); a Client's prompt, a merchant and the stash read the same plans.

#include "object_fps_pvp/world/ItemOps.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <optional>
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
//   NoSuchSlot  the holder has no such slot (or is no holder in the tree)
//   WrongKind   the slot's kind is none the item goes in
//   Cycle       the holder is the item or inside it
//   TooDeep     the item's tree would go deeper than kMaxCarriedDepth from there
//   Taken       another item is in the slot
enum class PlaceProblem : std::uint8_t { NoSuchSlot, WrongKind, Cycle, TooDeep, Taken };

// The one check of a place: the first problem in the order above (none: the item goes there).
[[nodiscard]] std::optional<PlaceProblem> CheckPlace(const ItemTree& into, const Placing& what, K::EntityId holder, std::uint32_t slot);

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

// What a request does to the trees:
//   PlaceItem   the item and what is inside it go into the holder's free slot
//   MoveCount   count of a stack goes onto another stack of the same item (the stack it leaves at 0 is gone)
//   SplitNew    count of a stack becomes a new stack in the holder's free slot
//   DetachItem  the item and what is inside it leave the trees (a drop)
// None (std::monostate): nothing changes (the item is already in the slot).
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
struct DetachItem final {
    K::EntityId item = 0;
};
using MoveEffect = std::variant<std::monostate, PlaceItem, MoveCount, SplitNew, DetachItem>;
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
//   - an item that does not stack goes whole into the first free place of a kind it goes in;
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

// What a request does: its effect, the trees the item comes from and goes into, and left (a merge: the count that did
// not go).
struct MovePlan final {
    MoveEffect effect;
    Reached from = Reached::Own;
    Reached into = Reached::Own;
    std::uint32_t left = 0;
};
// The item is in no tree reached: whether it is gone or out of reach only the World tells.
struct NotHeld final {};
// A request decided: not held, refused (the order of ItemRefusal's list from OutOfReach on), or its plan.
using MoveDecision = std::variant<NotHeld, ItemRefusal, MovePlan>;
[[nodiscard]] MoveDecision PlanMove(const MoveReach& reach, const ItemOp& op);

// A plan's effect on the trees (from and into: the plan's; the same tree when they are): made is the id of a SplitNew's
// new stack (unread for the other effects). Returns the items new to the tree into (a subtree from the other tree, a
// new stack). A stack a merge leaves at 0 leaves the tree.
std::vector<K::EntityId> ApplyToTree(const MovePlan& plan, ItemTree& from, ItemTree& into, K::EntityId made);

} // namespace object_fps_pvp::world
