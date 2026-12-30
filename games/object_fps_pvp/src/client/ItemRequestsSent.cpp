#include "client/ItemRequestsSent.hpp"

#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"
#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/Wielding.hpp"

#include "engine/base/Log.hpp"
#include "engine/net/Replication.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <iterator>
#include <random>
#include <string>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;

namespace {

struct SendItemRequestsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.SendItemRequests";
};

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

// A drop key asked for: the Drop of the item in the living player's hand, where the rules let it be dropped (none: they do
// not, the default weapon in hand, or nothing to drop). The press is taken either way.
std::optional<PW::ItemOp> TakeDrop(ClientItemRequests& requests, const Players& players, Held& held, Items& items, const PW::GameRules& rules,
                                   const bool playing, const K::EntityId player) {
    if (!requests.dropAsked) return std::nullopt;
    requests.dropAsked = false;
    if (player == 0) return std::nullopt;
    const std::uint32_t slot = players.Get<PW::ActiveItem>(player)->slot;
    if (slot == 0) return std::nullopt;
    const K::EntityId inHand = PW::ItemTree::InSlot(held, items, player, slot);
    const bool alive = players.Get<PW::PlayerCombat>(player)->life == sim::LifeState::Alive;
    if (inHand == 0 || PW::JudgeAction({.action = PW::PlayerAction::Drop, .rules = rules, .playing = playing, .alive = alive, .item = items.Get<PW::Item>(inHand)})) {
        return std::nullopt;
    }
    return PW::ItemOp{.kind = PW::ItemOpKind::Drop, .item = inHand};
}

// Each request's result comes here once, whether or not a page shows it: into the log too. One this World did not ask for
// its pages is the stash's.
void Note(ClientItemRequests& requests, const PW::ItemRequestResult& result) {
    const std::string why = result.refused ? " refused: " + std::string(present::LineId(RefusalLine(*result.refused))) : " done";
    const auto sent = std::find_if(requests.pending.begin(), requests.pending.end(), [&](const PW::ItemRequest& each) { return each.request == result.request; });
    if (sent == requests.pending.end()) {
        Base::Log(Base::LogLevel::Info, GYO_GAME_ID, "items: the stash's request" + why);
        requests.stashAnswered.push_back(result);
        return;
    }
    Base::Log(Base::LogLevel::Info, GYO_GAME_ID, "items: item " + std::to_string(sent->op.item) + why);
    requests.pending.erase(sent);
    requests.recent.push_back(result);
    if (requests.recent.size() > kRecentItemResults) requests.recent.erase(requests.recent.begin());
}

// Main/Update: once the own player is here, a drop asked for and the page's ops (none here: dropped, as the drop key's); and (a Sim World) what the Sim World before left waiting
// is sent again once this World knows its match: the same match's (a match without an id is never known to be the same:
// its requests wait), another's dropped. Each request sent waits for its result.
K::SystemResult SendItemRequests(K::ResMut<ClientItemRequests> requests, K::Res<PW::MatchInfo> info, K::Res<GYO::Engine::WorldTime::Tick> tick,
                                 K::Res<PW::GameRules> rules, K::Res<PW::LocalUser> user, Players players, Held held, Items items,
                                 K::MessageWriter<PW::ItemRequest> messages) {
    // Without a player here too: what came of one asked before is known to the Match all the same.
    if (!requests.Read().stashAsked.empty()) {
        for (const PW::ItemRequest& asked : std::exchange(requests->stashAsked, {})) messages.Send(asked);
    }
    const K::EntityId player = OwnPlayer(players, user->userId);
    if (player == 0) {
        if (requests.Read().dropAsked) requests->dropAsked = false;
        if (!requests.Read().asked.empty()) requests->asked.clear();
        return {};
    }
    ClientItemRequests& state = requests.Get();
    state.match = info->matchId;
    if (state.carried && info->matchId != 0) {
        if (state.carried->match == info->matchId) {
            for (const PW::ItemRequest& again : state.carried->requests) {
                messages.Send(again);
                state.pending.push_back(again);
            }
        }
        state.carried.reset();
    }
    const auto send = [&](const PW::ItemOp& op) {
        const PW::ItemRequest request{state.next++, op, state.leg};
        messages.Send(request);
        state.pending.push_back(request);
    };
    if (const auto drop = TakeDrop(state, players, held, items, *rules, PW::IsPlaying(*info, tick->value), player)) send(*drop);
    for (const PW::ItemOp& op : std::exchange(state.asked, {})) send(op);
    return {};
}

// A Sim World, Main/Update before SendItemRequests: the Match World it mirrors.
K::SystemResult NoteLeg(K::Res<N::NetReplicaState> replica, K::ResMut<ClientItemRequests> requests) {
    if (const std::uint32_t leg = replica->generation.value_or(0); requests.Read().leg != leg) requests->leg = leg;
    return {};
}

// Main/Update: the authority's results (a Sim World's: net delivers them in PreUpdate).
K::SystemResult NoteItemResults(K::MessageReader<PW::ItemRequestResult> results, K::ResMut<ClientItemRequests> requests) {
    for (const PW::ItemRequestResult* result : results.Read()) Note(requests.Get(), *result);
    return {};
}

std::uint64_t FirstNumber() {
    std::random_device device;
    return (static_cast<std::uint64_t>(device()) << 32) | device();
}

} // namespace

void BuildItemRequests(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ClientItemRequests>({.name = "object_fps_pvp.ClientItemRequests"});
    r.AddSystem<&NoteItemResults>(InUpdate("object_fps_pvp.NoteItemResults"));
    r.AddSystem<&SendItemRequests>(InUpdate(std::string(SendItemRequestsSystem::kName)));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        ClientItemRequests requests;
        requests.next = FirstNumber();
        world.SetResource(std::move(requests));
        return {};
    });
}

void HandOverItemRequests(O::WorldSetup& setup, ClientExchange& exchange) {
    K::SystemOptions leg = InUpdate("object_fps_pvp.NoteLeg");
    leg.mounts.front().before = {SendItemRequestsSystem{}};
    setup.Registrar().AddSystem<&NoteLeg>(std::move(leg));
    // After BuildItemRequests' prepare (a World's prepares run in the order they are added): the resource is there.
    setup.Prepare([exchange = &exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        if (auto inFlight = exchange->TakeItemRequests(); !inFlight.requests.empty()) {
            world.ResourceMut<ClientItemRequests>()->carried = std::move(inFlight);
        }
        return {};
    });
    setup.ExchangeOut([exchange = &exchange](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        const ClientItemRequests& requests = *world.Resource<ClientItemRequests>();
        exchange->PutItemRequests(requests.carried ? *requests.carried : ClientExchange::ItemRequestsInFlight{requests.match, requests.pending});
        return {};
    });
}

void TakeStashRequests(ClientExchange& exchange, K::World& world) {
    const std::uint64_t match = world.Resource<PW::MatchInfo>()->matchId;
    const bool ofMatch = world.Types().ResourceIdOf<N::NetReplicaState>().has_value();
    if (ofMatch && match == 0) return;
    std::vector<PW::ItemRequest> asked = exchange.Stash().TakeToSend(match);
    if (asked.empty()) return;
    std::vector<PW::ItemRequest>& toSend = world.ResourceMut<ClientItemRequests>()->stashAsked;
    toSend.insert(toSend.end(), std::make_move_iterator(asked.begin()), std::make_move_iterator(asked.end()));
}

void PutStashAnswers(ClientExchange& exchange, K::World& world) {
    if (world.Resource<ClientItemRequests>()->stashAnswered.empty()) return;
    exchange.Stash().Answer(std::exchange(world.ResourceMut<ClientItemRequests>()->stashAnswered, {}));
}

} // namespace object_fps_pvp::client
