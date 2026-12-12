#pragma once

// A player's requests to move the items it carries (inventory-i4-move declaration 4.2), the same codecs at both ends:
//
//   ItemRequest        Client -> Match (net ClientMessage)  one operation on the player's own tree, with the Client's
//                                                           number for it
//   ItemRequestResult  Match -> the Client that asked       what came of it: done, or refused and why
//                      (net ServerMessage)
//
// At the authority a request waits in the ItemRequestLedger's inbox as an ItemAsked, with the user it is from: the
// Match puts one of each ItemRequest (the connection's user), a Local World one of each its own Client sends (the local
// user). The authority's MoveItems takes them in its fixed step, finds each user's player and carries them out; their
// results wait in the outbox until SendItemResults sends them (Main/Update). A frame's message does not reach the fixed
// step: a resimulated step would not read it again, so the requests and results cross between the two by those queues.
// A request is carried out once: the ledger's record keeps each user's latest kItemRequestsKept numbers with their
// results, and a number asked again is answered with the result it kept.

#include "engine/kernel/Kernel.hpp"
#include "engine/net/Codec.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;

// What a request does to an item of the player's own tree:
//   Move   the item into the holder's slot (the player itself or a container in its tree; slot from 1, in the holder's
//          slot list): whole into a free slot, or as much of a stack as fits onto a stack of the same item there;
//   Split  count of a stack (1 to its count - 1) into the holder's slot: a new item in a free slot, or onto a stack of
//          the same item there;
//   Drop   the item (whole: a stack all of it, a container with what is inside it) to the ground before the player.
enum class ItemOpKind : std::uint8_t { Move = 0, Split = 1, Drop = 2 };
inline constexpr std::uint8_t kItemOpKinds = 3;

struct ItemOp final {
    ItemOpKind kind = ItemOpKind::Move;
    K::EntityId item = 0;
    K::EntityId holder = 0;   // Move, Split
    std::uint32_t slot = 0;   // Move, Split
    std::uint32_t count = 0;  // Split
    friend bool operator==(const ItemOp&, const ItemOp&) = default;
};

// Why a request did nothing (what happened, not what to do about it), checked in this order:
//   NoPlayer     the user has no player here
//   NotPlaying   the game has not begun
//   NotAlive     the player is dead
//   Gone         the item is not there, or is not an item
//   OutOfReach   the item, or the holder it goes into, is in neither the player's own tree nor the tree of the
//                holder it is searching
//   NotRevealed  the item, or the holder it goes into, is in the tree of the holder the player is searching and has
//                not been revealed to it (inventory-i4-search declaration 4.5)
//   NoSuchSlot   the holder has no such slot
//   WrongKind    the slot's kind is none the item goes in
//   Cycle        the holder is the item, or inside it
//   TooDeep      the item's tree would go deeper than kMaxCarriedDepth
//   SlotTaken    another item is in the slot, and nothing of the item goes onto it
//   BadCount     the split's count is not 1 to the stack's count - 1, or the item is not a stack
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
};
inline constexpr std::uint8_t kItemRefusals = static_cast<std::uint8_t>(ItemRefusal::NotRevealed) + 1;

// Client -> Match: the Client's number for the request (its own: unique for the user, in no order) and the operation.
struct ItemRequest final {
    // This and the messages below: not decision data, not in the World summary (nor is net's FromPeer<M> of them).
    static constexpr bool kInSummary = false;
    std::uint64_t request = 0;
    ItemOp op;
    friend bool operator==(const ItemRequest&, const ItemRequest&) = default;
};

// Match -> the Client that asked (peer, not on the wire: 0 at a Local World and at the Client). refused: none, it was
// done; left: what of a stack stayed where it was (it went onto a stack that took only part of it).
struct ItemRequestResult final {
    static constexpr bool kInSummary = false;
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    std::optional<ItemRefusal> refused;
    std::uint32_t left = 0;
    friend bool operator==(const ItemRequestResult&, const ItemRequestResult&) = default;
};

// The authority: a request of user, from the connection peer (0: a Local World's own).
struct ItemAsked final {
    std::uint64_t user = 0;
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    ItemOp op;
};

// What one side of the frame and the fixed step leaves for the other, in the order it was put: all of it is taken at
// once.
template <typename T>
class StepQueue final {
public:
    void Put(T value) { waiting_.push_back(std::move(value)); }
    [[nodiscard]] std::vector<T> TakeAll() { return std::exchange(waiting_, {}); }
    [[nodiscard]] bool Empty() const { return waiting_.empty(); }

private:
    std::vector<T> waiting_;
};

// The authority's record of the requests it carried out: each user's latest kItemRequestsKept numbers and their results,
// the oldest dropped first. A number dropped and asked again is carried out again (only after that many newer ones).
inline constexpr std::size_t kItemRequestsKept = 256;
class ItemRequestRecord final {
public:
    struct Kept final {
        std::uint64_t request = 0;
        std::optional<ItemRefusal> refused;
        std::uint32_t left = 0;
    };

    // The result kept for the user's request (nullptr: none).
    [[nodiscard]] const Kept* Find(std::uint64_t user, std::uint64_t request) const;
    void Keep(std::uint64_t user, Kept kept);
    // The user's kept results, oldest first (nullptr: none).
    [[nodiscard]] const std::deque<Kept>* KeptOf(std::uint64_t user) const;

private:
    std::map<std::uint64_t, std::deque<Kept>> users_;
};

// The authority's requests, by what each part is for (a Resource, not decision data):
//   record  the requests carried out (MoveItems finds and keeps them)
//   inbox   the requests not yet carried out (AskItemRequests and AskLocalItemRequests put them, MoveItems takes them
//           all in its next step)
//   outbox  the results not yet sent (MoveItems puts them, SendItemResults sends them)
struct ItemRequestLedger final {
    static constexpr bool kInSummary = false;
    ItemRequestRecord record;
    StepQueue<ItemAsked> inbox;
    StepQueue<ItemRequestResult> outbox;
};

[[nodiscard]] GYO::Engine::Net::Codec<ItemRequest> ItemRequestCodec();
[[nodiscard]] GYO::Engine::Net::Codec<ItemRequestResult> ItemRequestResultCodec();

// Registers the two messages, the ledger and SendItemResults (Main/Update: the outbox as
// ItemRequestResult messages) in every World. At a networked end, the two on the wire with the net Module (ItemRequest a
// client message, ItemRequestResult a server message sent to its peer) and, at the Match, AskItemRequests (Main/Update:
// each ItemRequest into the inbox, with the connection's user). At a Local World, AskLocalItemRequests (Main/PostUpdate:
// each ItemRequest its own Client sent, into the inbox with the local user).
void RegisterItemRequests(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
