#include "object_fps_pvp/world/ItemRequests.hpp"

#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"

#include "engine/base/Assert.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

namespace object_fps_pvp::world {

namespace N = GYO::Engine::Net;

const ItemRequestRecord::Kept* ItemRequestRecord::Find(const std::uint64_t user, const std::uint64_t request) const {
    const std::deque<Kept>* list = KeptOf(user);
    if (list == nullptr) return nullptr;
    for (const Kept& kept : *list) {
        if (kept.request == request) return &kept;
    }
    return nullptr;
}

void ItemRequestRecord::Keep(const std::uint64_t user, Kept kept) {
    std::deque<Kept>& list = users_[user];
    list.push_back(std::move(kept));
    if (list.size() > kItemRequestsKept) list.pop_front();
}

const std::deque<ItemRequestRecord::Kept>* ItemRequestRecord::KeptOf(const std::uint64_t user) const {
    const auto found = users_.find(user);
    return found == users_.end() ? nullptr : &found->second;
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

static_assert(kMaxItemParts <= std::numeric_limits<std::uint8_t>::max(), "the parts are counted in a byte");
void WriteParts(N::NetWriter& w, const std::vector<ItemPart>& parts) {
    GYO_ASSERT(parts.size() <= kMaxItemParts);  // all or none: a list is never cut
    w.Value(static_cast<std::uint8_t>(parts.size()));
    for (const ItemPart& part : parts) {
        w.Value(part.item);
        w.Value(part.count);
    }
}
bool ReadParts(N::NetReader& r, std::vector<ItemPart>& parts) {
    std::uint8_t count = 0;
    if (!r.Value(count)) return false;
    parts.assign(count, ItemPart{});
    return std::all_of(parts.begin(), parts.end(), [&](ItemPart& part) { return r.Value(part.item) && r.Value(part.count); });
}

// Match, Main/Update: each request into the inbox, with the connection's user (never a value the Client sends).
K::SystemResult AskItemRequests(K::MessageReader<N::FromPeer<ItemRequest>> requests, K::Res<N::NetWorldLink> link, K::ResMut<ItemInbox> inbox) {
    for (const N::FromPeer<ItemRequest>* request : requests.Read()) {
        const ItemRequest& asked = request->message;
        inbox->Put(ItemAsked{request->userId, request->peer, asked.request, asked.op, asked.world != link->generation, asked.parts, asked.brought});
    }
    return {};
}

// Local World, Main/PostUpdate: each request its own Client sent (Main/Update) into the inbox, with the local user.
K::SystemResult AskLocalItemRequests(K::MessageReader<ItemRequest> requests, K::Res<LocalUser> user, K::ResMut<ItemInbox> inbox) {
    for (const ItemRequest* request : requests.Read()) inbox->Put(ItemAsked{user->userId, 0, request->request, request->op, false, request->parts, request->brought});
    return {};
}

// Every World, Main/Update: the results waiting in the outbox, in order.
K::SystemResult SendItemResults(K::ResMut<ItemOutbox> outbox, K::MessageWriter<ItemRequestResult> results) {
    if (outbox.Read().Empty()) return {};
    for (const ItemRequestResult& result : outbox->TakeAll()) results.Send(result);
    return {};
}

} // namespace

N::Codec<ItemRequest> ItemRequestCodec() {
    return {[](N::NetWriter& w, const ItemRequest& v) {
                w.Value(v.request);
                WriteOp(w, v.op);
                w.Value(v.world);
                WriteParts(w, v.parts);
                WriteCarried(w, v.brought);
            },
            // 2: Stow. 3: Use. 4: what crosses the World's edge, and the World it was asked in.
            // 5: the same bytes, but a Give takes its parts first; an end of 4 would give for nothing.
            [](N::NetReader& r, ItemRequest& v) {
                return r.Value(v.request) && ReadOp(r, v.op) && r.Value(v.world) && ReadParts(r, v.parts) && ReadCarried(r, v.brought);
            },
            5};
}

// The Peer is not on the wire (the recipient's); a Client reads 0. A refusal is a byte: 0 for none, else the refusal
// plus one (so none keeps its byte when refusals are added).
N::Codec<ItemRequestResult> ItemRequestResultCodec() {
    return {[](N::NetWriter& w, const ItemRequestResult& v) {
                w.Value(v.request);
                w.Value(v.refused ? static_cast<std::uint8_t>(static_cast<std::uint8_t>(*v.refused) + 1U) : std::uint8_t{0});
                w.Value(v.left);
                WriteCarried(w, v.back);
            },
            [](N::NetReader& r, ItemRequestResult& v) {
                std::uint8_t refused = 0;
                if (!r.Value(v.request) || !r.Value(refused) || refused > kItemRefusals) return false;
                v.refused = refused == 0 ? std::nullopt : std::optional{static_cast<ItemRefusal>(refused - 1U)};
                return r.Value(v.left) && ReadCarried(r, v.back);
            },
            // 2: what goes back.
            2};
}

void RegisterItemRequests(GYO::Engine::Orchestration::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Message<ItemRequest>({.name = "ItemRequest"});
    r.Message<ItemRequestResult>({.name = "ItemRequestResult"});
    r.Resource<ItemRequestRecord>({.name = "object_fps_pvp.ItemRequestRecord"});
    r.Resource<ItemInbox>({.name = "object_fps_pvp.ItemInbox"});
    r.Resource<ItemOutbox>({.name = "object_fps_pvp.ItemOutbox"});
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, GYO::Engine::Orchestration::OrchestrationError> {
        world.SetResource(ItemRequestRecord{});
        world.SetResource(ItemInbox{});
        world.SetResource(ItemOutbox{});
        return {};
    });
    if (Networked(setup)) {
        N::NetEntry net(setup);
        net.ClientMessage<ItemRequest>("ItemRequest", std::string(kItemRequestsChannel), ItemRequestCodec());
        net.ServerMessage<ItemRequestResult>("ItemRequestResult", std::string(kItemRequestsChannel), ItemRequestResultCodec(),
                                             [](const ItemRequestResult& m) -> std::optional<K::EntityId> { return m.peer; });
        r.AddSystem<&AskItemRequests>(FrameSystem("AskItemRequests", std::string(GYO::Engine::Orchestration::DefaultSchedules::update), N::OnServer()));
    } else {
        // After Main/Update, where the own Client sends: the request reaches the next fixed step, in the frame it was
        // asked (the fixed step runs before Main/Update).
        r.AddSystem<&AskLocalItemRequests>(FrameSystem("AskLocalItemRequests", std::string(GYO::Engine::Orchestration::DefaultSchedules::postUpdate)));
    }
    // SendItemResults at every end (a Client's outbox stays empty: it carries nothing out).
    r.AddSystem<&SendItemResults>(FrameSystem("SendItemResults", std::string(GYO::Engine::Orchestration::DefaultSchedules::update)));
}

} // namespace object_fps_pvp::world
