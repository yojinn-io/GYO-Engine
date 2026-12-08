#include "object_fps_pvp/world/ItemRequests.hpp"

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"

#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace N = GYO::Engine::Net;

const ItemRequestLedger::Kept* ItemRequestLedger::Find(const std::uint64_t user, const std::uint64_t request) const {
    const auto found = users.find(user);
    if (found == users.end()) return nullptr;
    for (const Kept& kept : found->second) {
        if (kept.request == request) return &kept;
    }
    return nullptr;
}

void ItemRequestLedger::Keep(const std::uint64_t user, Kept kept) {
    std::deque<Kept>& list = users[user];
    list.push_back(kept);
    if (list.size() > kItemRequestsKept) list.pop_front();
}

namespace {

// Each field at its fixed length; an operation's kind or a refusal the reader does not know refuses the message.
void WriteOp(N::NetWriter& w, const ItemOp& op) {
    w.Value(op.kind);
    w.Value(op.item);
    w.Value(op.holder);
    w.Value(op.slot);
    w.Value(op.count);
}

bool ReadOp(N::NetReader& r, ItemOp& op) {
    std::uint8_t kind = 0;
    if (!r.Value(kind) || kind >= kItemOpKinds) return false;
    op.kind = static_cast<ItemOpKind>(kind);
    return r.Value(op.item) && r.Value(op.holder) && r.Value(op.slot) && r.Value(op.count);
}

// Match, Main/Update: each request into the inbox, for the player of the connection's user (the user is the
// connection's, never a value the Client sends); a user without a player is answered NoPlayer at once.
K::SystemResult AskItemRequests(K::MessageReader<N::FromPeer<ItemRequest>> requests, K::Query<K::Read<Owner>> players,
                                K::ResMut<ItemRequestLedger> ledger) {
    for (const N::FromPeer<ItemRequest>* request : requests.Read()) {
        K::EntityId actor = 0;
        for (const K::EntityId id : players.Entities()) {
            if (players.Get<Owner>(id)->userId == request->userId) {
                actor = id;
                break;
            }
        }
        if (actor == 0) {
            ledger->outbox.push_back(ItemRequestResult{request->peer, request->message.request, ItemRefusal::NoPlayer, 0});
            continue;
        }
        ledger->inbox.push_back(ItemAsked{actor, request->userId, request->peer, request->message.request, request->message.op});
    }
    return {};
}

// Every World, Main/Update: the results waiting in the outbox, in order.
K::SystemResult SendItemResults(K::ResMut<ItemRequestLedger> ledger, K::MessageWriter<ItemRequestResult> results) {
    if (ledger.Read().outbox.empty()) return {};
    for (const ItemRequestResult& result : ledger.Read().outbox) results.Send(result);
    ledger->outbox.clear();
    return {};
}

struct AskItemRequestsSystem final {
    static constexpr std::string_view kName = "AskItemRequests";
};

} // namespace

N::Codec<ItemRequest> ItemRequestCodec() {
    return {[](N::NetWriter& w, const ItemRequest& v) {
                w.Value(v.request);
                WriteOp(w, v.op);
            },
            [](N::NetReader& r, ItemRequest& v) { return r.Value(v.request) && ReadOp(r, v.op); }, 1};
}

// The Peer is not on the wire (the recipient's); a Client reads 0. A refusal is a byte: 0 for none, else the refusal
// plus one (so none keeps its byte when refusals are added).
N::Codec<ItemRequestResult> ItemRequestResultCodec() {
    return {[](N::NetWriter& w, const ItemRequestResult& v) {
                w.Value(v.request);
                w.Value(v.refused ? static_cast<std::uint8_t>(static_cast<std::uint8_t>(*v.refused) + 1U) : std::uint8_t{0});
                w.Value(v.left);
            },
            [](N::NetReader& r, ItemRequestResult& v) {
                std::uint8_t refused = 0;
                if (!r.Value(v.request) || !r.Value(refused) || refused > kItemRefusals) return false;
                v.refused = refused == 0 ? std::nullopt : std::optional{static_cast<ItemRefusal>(refused - 1U)};
                return r.Value(v.left);
            },
            1};
}

void RegisterItemRequests(GYO::Engine::Orchestration::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Message<ItemRequest>({.name = "ItemRequest"});
    r.Message<ItemRequestResult>({.name = "ItemRequestResult"});
    r.Resource<ItemRequestLedger>({.name = "object_fps_pvp.ItemRequestLedger"});
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, GYO::Engine::Orchestration::OrchestrationError> {
        world.SetResource(ItemRequestLedger{});
        return {};
    });
    // SendItemResults at every end (a Client's outbox stays empty: it carries nothing out); at the Match after
    // AskItemRequests, whose NoPlayer answers go in the same frame.
    K::Mount send;
    send.schedule = std::string(GYO::Engine::Orchestration::DefaultSchedules::frame);
    send.stage = std::string(GYO::Engine::Orchestration::DefaultSchedules::update);
    if (Networked(setup)) {
        N::NetEntry net(setup);
        net.ClientMessage<ItemRequest>("ItemRequest", ItemRequestCodec());
        net.ServerMessage<ItemRequestResult>("ItemRequestResult", ItemRequestResultCodec(),
                                             [](const ItemRequestResult& m) -> std::optional<K::EntityId> { return m.peer; });
        r.AddSystem<&AskItemRequests>(
            FrameSystem(std::string(AskItemRequestsSystem::kName), std::string(GYO::Engine::Orchestration::DefaultSchedules::update), N::OnServer()));
        send.after.push_back(AskItemRequestsSystem{});
    }
    K::SystemOptions options;
    options.name = "SendItemResults";
    options.mounts.push_back(std::move(send));
    r.AddSystem<&SendItemResults>(std::move(options));
}

} // namespace object_fps_pvp::world
