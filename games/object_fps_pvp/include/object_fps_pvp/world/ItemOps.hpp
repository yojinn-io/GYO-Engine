#pragma once

// What a player's request asks of an item it carries (ItemOp) and why the authority refuses one (ItemRefusal): the item
// rules' own words (world/ItemPlans.hpp reads them), without the messages that carry them (world/ItemRequests.hpp).

#include "engine/kernel/Kernel.hpp"

#include <cstdint>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;

// What a request does to an item of the player's own tree:
//   Move   the item into the holder's slot (the player itself or a container in its tree; slot from 1, in the holder's
//          slot list): whole into a free slot, or as much of a stack as fits onto a stack of the same item there;
//   Split  count of a stack (1 to its count - 1) into the holder's slot: a new item in a free slot, or onto a stack of
//          the same item there;
//   Drop   the item (whole: a stack all of it, a container with what is inside it) to the ground before the player;
//   Stow   the item, or count of a stack (0: all of it), into the container holder, the authority choosing where: first
//          onto its stacks of the same item, then into its first free slot (slot: 0). A Client cannot choose: a slot it
//          sees as empty may hold an item not revealed to it;
//   Use    the item: the player begins to use one of the stack (world/UseItems.hpp).
enum class ItemOpKind : std::uint8_t { Move = 0, Split = 1, Drop = 2, Stow = 3, Use = 4 };
inline constexpr std::uint8_t kItemOpKinds = static_cast<std::uint8_t>(ItemOpKind::Use) + 1;

struct ItemOp final {
    ItemOpKind kind = ItemOpKind::Move;
    K::EntityId item = 0;
    K::EntityId holder = 0;   // Move, Split, Stow
    std::uint32_t slot = 0;   // Move, Split
    std::uint32_t count = 0;  // Split, Stow
    friend bool operator==(const ItemOp&, const ItemOp&) = default;
};

// Why a request did nothing (what happened, not what to do about it), checked in this order:
//   NoPlayer     the user has no player here
//   NotPlaying   the game has not begun
//   NotAlive     the player is dead
//   WornFromSave the stage's players wear the save's items: only a change of the save moves them (sim::CarriedEntry::Worn)
//   NotAllowedHere the stage does not let its players do it (sim/PlayerActionRules.hpp)
//   Gone         the item is not there, or is not an item
//   OutOfReach   the item, or the holder it goes into, is in neither the player's own tree nor the tree of the
//                holder it is searching
//   NotRevealed  the item, or the holder it goes into, is in the tree of the holder the player is searching and has
//                not been revealed to it (inventory-i4-search declaration 4.5)
//   NoSuchSlot   the holder has no such slot (a Stow: it is no container carried in a tree reached)
//   WrongKind    the slot's kind is none the item goes in
//   NotEmpty     the item, or the one it would change places with, has others in it, and goes only empty where it would go
//                (no request is refused so any more; the stash's words still: client/Stash.hpp)
//   Cycle        the holder is the item, or inside it
//   TooDeep      the item's tree would go deeper than kMaxCarriedDepth
//   SlotTaken    another item is in the slot, nothing of the item goes onto it, and the two do not change places (that
//                one does not go where the item was; one is worn and the other another holder's; a split changes no
//                places); a Stow: the container has no room for any of it
//   BadCount     the count of a split, or of a Stow of some of a stack, is not 1 to the stack's count - 1, or the item is
//                not a stack
// And of a Use alone, after OutOfReach and Gone (JudgeUse):
//   HandsBusy    the player uses an item already, or puts a weapon away or takes one out
//   UseDoesNothing the item is not one that is used, or it would do nothing now
enum class ItemRefusal : std::uint8_t {
    NoPlayer = 0,
    NotPlaying = 1,
    NotAlive = 2,
    Gone = 3,
    OutOfReach = 4,
    NoSuchSlot = 5,
    WrongKind = 6,
    Cycle = 7,
    TooDeep = 8,
    SlotTaken = 9,
    BadCount = 10,
    // Added after the others: the codec's numbers stay (0: done; otherwise the reason + 1).
    NotRevealed = 11,
    WornFromSave = 12,
    NotEmpty = 13,
    NotAllowedHere = 14,
    HandsBusy = 15,
    UseDoesNothing = 16,
};
inline constexpr std::uint8_t kItemRefusals = static_cast<std::uint8_t>(ItemRefusal::UseDoesNothing) + 1;

} // namespace object_fps_pvp::world
