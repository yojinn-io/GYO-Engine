#pragma once

// The Client's item requests (inventory-i4-move declaration 4.7). The drop key asks the authority to drop the item in
// the own player's hand (an ItemOp Drop); the authority's results come back to the World that asked.
//
//   Sim World   the request goes to the Match (ItemRequest); a result ends its wait. Those still waiting when the World
//               goes are handed on (ClientExchange::PutItemRequests), and the next Sim World of the same match sends
//               them again by their numbers once it has its player (the Match carries a number out once)
//   Solo World  the World is the authority: the request goes into its inbox for the own player, its result comes back in
//               the same World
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

// dropAsked: a step took a press of the drop key (WriteStepInput, WriteLocalInput) not yet asked for. next: the next
// request's number (drawn at random when the World is made: a Client run again does not reuse its numbers). match and
// pending: the match the waiting requests went to and those requests, oldest first; carried: what the Sim World before
// left waiting, until this one sends it again or drops it (another match; kept while the match has no id). recent: the
// latest results, oldest first.
struct ClientItemRequests final {
    static constexpr bool kInSummary = false;
    bool dropAsked = false;
    std::uint64_t next = 0;
    std::uint64_t match = 0;
    std::vector<world::ItemRequest> pending;
    std::optional<ClientExchange::ItemRequestsInFlight> carried;
    std::vector<world::ItemRequestResult> recent;
};

// The Sim World's: the resource, its Systems (Main/Update) and its hand-over through the exchange.
void BuildSimItemRequests(GYO::Engine::Orchestration::WorldSetup& setup, ClientExchange& exchange);
// The Solo World's: the resource and its Systems (Main/Update).
void BuildSoloItemRequests(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
