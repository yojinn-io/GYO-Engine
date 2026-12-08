#include "client/ItemRequestsSent.hpp"

#include "client/SystemMounts.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "world/Wielding.hpp"

#include <random>
#include <string>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;

namespace {

using Players = K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerCombat>, K::Read<PW::ActiveItem>>;
using Held = K::Query<K::Read<PW::HeldItems>>;
using Items = K::Query<K::Read<PW::Item>, K::Read<PW::ItemIn>>;

// The own player (0: none here yet).
K::EntityId OwnPlayer(const Players& players, const std::uint64_t user) {
    for (const K::EntityId id : players.Entities()) {
        if (players.Get<PW::Owner>(id)->userId == user) return id;
    }
    return 0;
}

// A drop key asked for: the Drop of the item in the living player's hand once the game has begun (none: the default
// weapon in hand, or nothing to drop). The press is taken either way.
std::optional<PW::ItemOp> TakeDrop(ClientItemRequests& requests, const Players& players, Held& held, Items& items, const PW::MatchInfo& info,
                                   const K::EntityId player) {
    if (!requests.dropAsked) return std::nullopt;
    requests.dropAsked = false;
    if (player == 0 || info.phase != PW::MatchPhase::Playing || players.Get<PW::PlayerCombat>(player)->life != sim::LifeState::Alive) return std::nullopt;
    const std::uint32_t slot = players.Get<PW::ActiveItem>(player)->slot;
    if (slot == 0) return std::nullopt;
    const K::EntityId inHand = PW::SlotItem(held, items, player, slot);
    if (inHand == 0) return std::nullopt;
    return PW::ItemOp{.kind = PW::ItemOpKind::Drop, .item = inHand};
}

void Note(ClientItemRequests& requests, const PW::ItemRequestResult& result) {
    std::erase_if(requests.pending, [&result](const PW::ItemRequest& sent) { return sent.request == result.request; });
    requests.recent.push_back(result);
    if (requests.recent.size() > kRecentItemResults) requests.recent.erase(requests.recent.begin());
}

// Sim World, Main/Update: once the own player is here, a drop asked for; and what the Sim World before left waiting is
// sent again once this World knows its match: the same match's (a match without an id is never known to be the same:
// its requests wait), another's dropped. Each request sent waits for its result.
K::SystemResult SendItemRequests(K::ResMut<ClientItemRequests> requests, K::Res<PW::MatchInfo> info, K::Res<PW::LocalUser> user, Players players,
                                 Held held, Items items, K::MessageWriter<PW::ItemRequest> messages) {
    const K::EntityId player = OwnPlayer(players, user->userId);
    if (player == 0) {
        if (requests.Read().dropAsked) requests->dropAsked = false;
        return {};
    }
    ClientItemRequests& state = requests.Get();
    if (state.match != info->matchId) state.match = info->matchId;
    if (state.carried && info->matchId != 0) {
        if (state.carried->match == info->matchId) {
            for (const PW::ItemRequest& again : state.carried->requests) {
                messages.Send(again);
                state.pending.push_back(again);
            }
        }
        state.carried.reset();
    }
    if (const auto drop = TakeDrop(state, players, held, items, *info, player)) {
        const PW::ItemRequest request{state.next++, *drop};
        messages.Send(request);
        state.pending.push_back(request);
    }
    return {};
}

// Sim World, Main/Update: the Match's results (net delivers them in PreUpdate).
K::SystemResult NoteItemResults(K::MessageReader<PW::ItemRequestResult> results, K::ResMut<ClientItemRequests> requests) {
    for (const PW::ItemRequestResult* result : results.Read()) Note(requests.Get(), *result);
    return {};
}

// Solo World, Main/Update: a drop asked for, into the World's inbox for the own player (the World carries it out in its
// next step); and the World's own results (peer 0).
K::SystemResult AskLocalItemRequests(K::ResMut<ClientItemRequests> requests, K::Res<PW::MatchInfo> info, K::Res<PW::LocalUser> user, Players players,
                                     Held held, Items items, K::MessageReader<PW::ItemRequestResult> results,
                                     K::ResMut<PW::ItemRequestLedger> ledger) {
    for (const PW::ItemRequestResult* result : results.Read()) Note(requests.Get(), *result);
    if (!requests.Read().dropAsked) return {};
    const K::EntityId player = OwnPlayer(players, user->userId);
    if (const auto drop = TakeDrop(requests.Get(), players, held, items, *info, player)) {
        ledger->inbox.push_back(PW::ItemAsked{player, user->userId, 0, requests->next++, *drop});
    }
    return {};
}

std::uint64_t FirstNumber() {
    std::random_device device;
    return (static_cast<std::uint64_t>(device()) << 32) | device();
}

} // namespace

void BuildSimItemRequests(O::WorldSetup& setup, ClientExchange& exchange) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ClientItemRequests>({.name = "object_fps_pvp.ClientItemRequests"});
    r.AddSystem<&NoteItemResults>(InUpdate("object_fps_pvp.NoteItemResults"));
    r.AddSystem<&SendItemRequests>(InUpdate("object_fps_pvp.SendItemRequests"));
    setup.Prepare([&exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        ClientItemRequests requests;
        requests.next = FirstNumber();
        if (auto inFlight = exchange.TakeItemRequests(); !inFlight.requests.empty()) requests.carried = std::move(inFlight);
        world.SetResource(std::move(requests));
        return {};
    });
    setup.ExchangeOut([&exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        const ClientItemRequests& requests = *world.Resource<ClientItemRequests>();
        exchange.PutItemRequests(requests.carried ? *requests.carried : ClientExchange::ItemRequestsInFlight{requests.match, requests.pending});
        return {};
    });
}

void BuildSoloItemRequests(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ClientItemRequests>({.name = "object_fps_pvp.ClientItemRequests"});
    r.AddSystem<&AskLocalItemRequests>(InUpdate("object_fps_pvp.AskLocalItemRequests"));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        ClientItemRequests requests;
        requests.next = FirstNumber();
        world.SetResource(std::move(requests));
        return {};
    });
}

} // namespace object_fps_pvp::client
