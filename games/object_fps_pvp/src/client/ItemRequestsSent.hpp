#pragma once

// The Client's item requests (inventory-i4-move declaration 4.7). The drop key asks the authority to drop the item in
// the own player's hand (an ItemOp Drop), and the inventory page asks its moves, splits and drops (inventory-i4-ui
// declaration 4.3; the ops come through the exchange from the Frame World): the request is an ItemRequest message, and the authority's result comes back
// as an ItemRequestResult, which ends its wait.
//
//   Sim World   the request goes to the Match. Those still waiting when the World goes are handed on
//               (ClientExchange::PutItemRequests), and the next Sim World of the same match sends them again by their
//               numbers once it has its player (the Match carries a number out once)
//   Solo World  the World is the authority: it takes its own Client's requests itself (world/ItemRequests.hpp)
//
// The requests that go between the World and the stash are not kept here but in the exchange (StashRequests), which
// outlives the World: they are only sent from here, and what comes of them handed back.
//
// Nothing is predicted: the item leaves the hand when the authority's answer is replicated (the Sim World) or carried
// out (the Solo World).

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::client {

// How many of the latest results a World keeps for what shows them.
inline constexpr std::size_t kRecentItemResults = 16;

// dropAsked: a step took a press of the drop key (WriteStepInput, WriteLocalInput) not yet asked for. asked: the ops the
// inventory page asked (through the exchange), not yet sent, oldest first. next: the next
// request's number (drawn at random when the World is made: a Client run again does not reuse its numbers). match and
// pending: the match the waiting requests went to and those requests, oldest first; carried: what the Sim World before
// left waiting, until this one sends it again or drops it (another match; kept while the match has no id). recent: the
// latest results, oldest first. leg: the Match World this one mirrors (0 in a Solo World), written into each request as
// it is first sent: the ids in it are that World's, whichever World it is sent to again.
struct ClientItemRequests final {
    static constexpr bool kInSummary = false;
    bool dropAsked = false;
    std::vector<world::ItemOp> asked;
    std::uint64_t next = 0;
    std::uint64_t match = 0;
    std::uint32_t leg = 0;
    std::vector<world::ItemRequest> pending;
    std::optional<ClientExchange::ItemRequestsInFlight> carried;
    std::vector<world::ItemRequestResult> recent;
    // The stash's: to send, and the results to hand back.
    std::vector<world::ItemRequest> stashAsked;
    std::vector<world::ItemRequestResult> stashAnswered;
};

// The resource and its Systems (Main/Update): every Client World.
void BuildItemRequests(GYO::Engine::Orchestration::WorldSetup& setup);
// A Sim World's hand-over through the exchange (after BuildItemRequests): what the Sim World before left waiting is
// taken when this one is made; what waits when it goes is put for the next.
void HandOverItemRequests(GYO::Engine::Orchestration::WorldSetup& setup, ClientExchange& exchange);
// A Sim or Solo World's in: the stash's requests to send (a Sim World's once it knows its match). Its out, after the
// picture is put: their results (see TakeStashAnswers).
void TakeStashRequests(ClientExchange& exchange, GYO::Kernel::World& world, bool ofMatch);
void PutStashAnswers(ClientExchange& exchange, GYO::Kernel::World& world);

} // namespace object_fps_pvp::client
