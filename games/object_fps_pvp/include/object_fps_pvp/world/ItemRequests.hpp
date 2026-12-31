#pragma once

// A player's requests to move the items it carries (inventory-i4-move declaration 4.2), the same codecs at both ends:
//
//   ItemRequest        Client -> Match (net ClientMessage)  one operation on the player's own tree, with the Client's
//                                                           number for it
//   ItemRequestResult  Match -> the Client that asked       what came of it: done, or refused and why
//                      (net ServerMessage)
//
// At the authority a request waits in the ItemInbox as an ItemAsked, with the user it is from: the
// Match puts one of each ItemRequest (the connection's user), a Local World one of each its own Client sends (the local
// user). The authority's MoveItems takes them in its fixed step, finds each user's player and carries them out; their
// results wait in the ItemOutbox until SendItemResults sends them (Main/Update). A frame's message does not reach the fixed
// step: a resimulated step would not read it again, so the requests and results cross between the two by those queues.
// A request is carried out once: the ItemRequestRecord keeps each user's latest kItemRequestsKept numbers with their
// results, and a number asked again is answered with the result it kept.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/ItemOps.hpp"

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

// What a PutAway names: an item of the player's own tree, and how many of a stack (0: the item whole, with what is in it).
struct ItemPart final {
    K::EntityId item = 0;
    std::uint32_t count = 0;
    friend bool operator==(const ItemPart&, const ItemPart&) = default;
};
inline constexpr std::size_t kMaxItemParts = 255;

// Client -> Match: the Client's number for the request (its own: unique for the user, in no order) and the operation.
// world: the Match World it was first sent to (net's generation; a Local World's own: 0) -- the ids in it are of that
// World's items, so one sent again keeps it. parts: a PutAway's; brought: what a TakeOut (one item) or a Give brings in.
struct ItemRequest final {
    // This and the messages below: not decision data, not in the World summary (nor is net's FromPeer<M> of them).
    static constexpr bool kInSummary = false;
    std::uint64_t request = 0;
    ItemOp op;
    std::uint32_t world = 0;
    std::vector<ItemPart> parts{};
    std::vector<CarriedItem> brought{};
    friend bool operator==(const ItemRequest&, const ItemRequest&) = default;
};

// Match -> the Client that asked (peer, not on the wire: 0 at a Local World and at the Client). refused: none, it was
// done; left: what of a stack stayed where it was (it went onto a stack that took only part of it). back: what is outside
// the World now by this request, whole: what a PutAway put away; of a TakeOut the item whose place was taken, what of the
// stack did not go in, and refused, what it brought. Whoever asked keeps that, and need not know what it asked.
struct ItemRequestResult final {
    static constexpr bool kInSummary = false;
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    std::optional<ItemRefusal> refused;
    std::uint32_t left = 0;
    std::vector<CarriedItem> back{};
    friend bool operator==(const ItemRequestResult&, const ItemRequestResult&) = default;
};

// The authority: a request of user, from the connection peer (0: a Local World's own). otherLeg: it was asked in another
// World than this.
struct ItemAsked final {
    std::uint64_t user = 0;
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    ItemOp op;
    bool otherLeg = false;
    std::vector<ItemPart> parts{};
    std::vector<CarriedItem> brought{};
};

// What one side of the frame and the fixed step leaves for the other, in the order it was put: all of it is taken at
// once. As a Resource, never decision data.
template <typename T>
class StepQueue final {
public:
    static constexpr bool kInSummary = false;

    void Put(T value) { waiting_.push_back(std::move(value)); }
    [[nodiscard]] std::vector<T> TakeAll() { return std::exchange(waiting_, {}); }
    [[nodiscard]] bool Empty() const { return waiting_.empty(); }

private:
    std::vector<T> waiting_;
};

// The authority's record of the requests it carried out (MoveItems finds and keeps them): each user's latest
// kItemRequestsKept numbers and their results, the oldest dropped first. A number dropped and asked again is carried out
// again (only after that many newer ones). It goes along to the match's next World (ExpeditionProgress::requests): a
// request whose answer was lost is asked again there. As a Resource, never decision data.
inline constexpr std::size_t kItemRequestsKept = 256;
class ItemRequestRecord final {
public:
    static constexpr bool kInSummary = false;

    struct Kept final {
        std::uint64_t request = 0;
        std::optional<ItemRefusal> refused;
        std::uint32_t left = 0;
        std::vector<CarriedItem> back{};
    };

    // The result kept for the user's request (nullptr: none).
    [[nodiscard]] const Kept* Find(std::uint64_t user, std::uint64_t request) const;
    void Keep(std::uint64_t user, Kept kept);
    // The user's kept results, oldest first (nullptr: none).
    [[nodiscard]] const std::deque<Kept>* KeptOf(std::uint64_t user) const;

private:
    std::map<std::uint64_t, std::deque<Kept>> users_;
};

// The authority's requests not yet carried out (AskItemRequests and AskLocalItemRequests put them, MoveItems takes them
// all in its next step), and the results not yet sent (MoveItems puts them, SendItemResults sends them).
using ItemInbox = StepQueue<ItemAsked>;
using ItemOutbox = StepQueue<ItemRequestResult>;

[[nodiscard]] GYO::Engine::Net::Codec<ItemRequest> ItemRequestCodec();
[[nodiscard]] GYO::Engine::Net::Codec<ItemRequestResult> ItemRequestResultCodec();

// Registers the two messages, the ItemRequestRecord, ItemInbox and ItemOutbox and SendItemResults (Main/Update: the outbox as
// ItemRequestResult messages) in every World. At a networked end, the two on the wire with the net Module (ItemRequest a
// client message, ItemRequestResult a server message sent to its peer) and, at the Match, AskItemRequests (Main/Update:
// each ItemRequest into the inbox, with the connection's user). At a Local World, AskLocalItemRequests (Main/PostUpdate:
// each ItemRequest its own Client sent, into the inbox with the local user).
void RegisterItemRequests(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
