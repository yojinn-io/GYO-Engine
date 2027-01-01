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
// And between the World and what its asker keeps outside it, which the authority knows nothing of (a stash, a shelf). What
// leaves the World goes back with the answer; what comes in is in the request (world/ItemRequests.hpp):
//   PutAway  the request's parts leave the World, all of them or none;
//   TakeOut  the item the request brings into the holder's slot, onto the stack of the same item there or in the place of
//            the item there, which leaves the World; slot 0: into the container holder as a Stow; holder 0 too: where a
//            pickup puts it. What of a stack does not go in goes back;
//   Give     a trade: the request's parts leave the World for good (nothing of them goes back), then the items it brings go
//            each where a pickup puts it, all of it or none. No parts: what it brings is free.
enum class ItemOpKind : std::uint8_t { Move = 0, Split = 1, Drop = 2, Stow = 3, Use = 4, PutAway = 5, TakeOut = 6, Give = 7 };
inline constexpr std::uint8_t kItemOpKinds = static_cast<std::uint8_t>(ItemOpKind::Give) + 1;
// Whether an operation moves items between the World and outside it.
[[nodiscard]] constexpr bool CrossesTheWorld(const ItemOpKind kind) noexcept {
    return kind == ItemOpKind::PutAway || kind == ItemOpKind::TakeOut || kind == ItemOpKind::Give;
}

struct ItemOp final {
    ItemOpKind kind = ItemOpKind::Move;
    K::EntityId item = 0;
    K::EntityId holder = 0;   // Move, Split, Stow, TakeOut
    std::uint32_t slot = 0;   // Move, Split, TakeOut
    std::uint32_t count = 0;  // Split, Stow
    friend bool operator==(const ItemOp&, const ItemOp&) = default;
};

// What a PutAway or a Give names: an item of the player's own tree, and how many of a stack (0: the item whole, with what is
// in it).
struct ItemPart final {
    K::EntityId item = 0;
    std::uint32_t count = 0;
    friend bool operator==(const ItemPart&, const ItemPart&) = default;
};

// Why a request did nothing (what happened, not what to do about it), checked in this order:
//   NoPlayer     the user has no player here
//   NotPlaying   the game has not begun
//   NotAlive     the player is dead
//   NotAllowedHere the stage does not let its players do it (sim/PlayerActionRules.hpp)
//   Gone         the item is not there, or is not an item
//   OutOfReach   the item, or the holder it goes into, is in neither the player's own tree nor the tree of the
//                holder it is searching
//   NotRevealed  the item, or the holder it goes into, is in the tree of the holder the player is searching and has
//                not been revealed to it (inventory-i4-search declaration 4.5)
//   NoSuchSlot   the holder has no such slot (a Stow: it is no container carried in a tree reached)
//   WrongKind    the slot's kind is none the item goes in
//   NotEmpty     the item, or the one it would change places with, has others in it, and leaves the World only empty
//                (CanPutAway)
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
// And before all of them:
//   OtherLeg     it was asked in another World of the match (the leg before), whose items these are not, and was not
//                carried out there
// And of what a request brings, before where it goes:
//   BadItem      the rules know no such item, or its state is none of its own (PlanBrought)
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
    // 12 was a refusal that is gone.
    NotEmpty = 13,
    NotAllowedHere = 14,
    HandsBusy = 15,
    UseDoesNothing = 16,
    OtherLeg = 17,
    BadItem = 18,
};
inline constexpr std::uint8_t kItemRefusals = static_cast<std::uint8_t>(ItemRefusal::BadItem) + 1;

} // namespace object_fps_pvp::world
