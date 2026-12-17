// The net channels declaration (docs/architecture/target/v2/net-channels-declaration.zh-Hant.md, section 6.1): C2 to
// C12, the channels replication and the product's messages go on. A small sample game: a component Marker (the tick it
// was spawned at), a server message Blob that points at an entity (any size), a client message Ping. The server
// follows a script of ticks; test Links between the ends drop chosen datagrams.
#include <doctest/doctest.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "GameTestSupport.hpp"
#include "NetTestSupport.hpp"
#include "engine/net/MemoryLink.hpp"

namespace N = GYO::Engine::Net;
using namespace GYO::Test::Net;

namespace {

struct Marker {
    std::uint32_t tick = 0;
};
inline void HashValue(K::Hasher& h, const Marker& v) { HashValue(h, v.tick); }

struct Blob {
    K::EntityId entity = 0;
    std::vector<std::byte> payload;
};
struct Ping {
    std::uint32_t n = 0;
};

N::Codec<Marker> MarkerCodec() {
    return {[](N::NetWriter& w, const Marker& v) { w.Value(v.tick); }, [](N::NetReader& r, Marker& v) { return r.Value(v.tick); }, 1};
}
N::Codec<Blob> BlobCodec() {
    return {[](N::NetWriter& w, const Blob& v) {
                w.Value(v.entity);
                w.Value(static_cast<std::uint32_t>(v.payload.size()));
                w.Bytes(v.payload);
            },
            [](N::NetReader& r, Blob& v) {
                std::uint32_t size = 0;
                std::span<const std::byte> bytes;
                if (!r.Value(v.entity) || !r.Value(size) || !r.Bytes(size, bytes)) return false;
                v.payload.assign(bytes.begin(), bytes.end());
                return true;
            },
            1};
}
N::Codec<Ping> PingCodec() {
    return {[](N::NetWriter& w, const Ping& v) { w.Value(v.n); }, [](N::NetReader& r, Ping& v) { return r.Value(v.n); }, 1};
}

// The server's script: a Marker spawned at each tick of spawnAt; at each tick of blobAt a Blob of that many payload
// bytes pointing at the entity spawned that tick.
struct Script {
    static constexpr bool kInSummary = false;
    std::set<std::uint64_t> spawnAt;
    std::map<std::uint64_t, std::size_t> blobAt;
};
// What the client saw: each Blob, and whether the entity it points at was there when it was handed out.
struct ChannelLog {
    static constexpr bool kInSummary = false;
    std::uint64_t blobs = 0;
    std::uint64_t blobsBeforeEntity = 0;
    // A client World writes one Ping at its first frame.
    bool pinged = false;
};
// What the server received.
struct ServerLog {
    static constexpr bool kInSummary = false;
    std::uint64_t pings = 0;
};

K::SystemResult RunScript(K::Res<W::Tick> tick, K::Res<Script> script, K::Spawn<K::Bundle<Marker>> spawn, K::MessageWriter<Blob> blobs) {
    if (!script->spawnAt.contains(tick->value)) return {};
    auto id = spawn.New(Marker{static_cast<std::uint32_t>(tick->value)});
    if (!id) return GYO::Engine::Base::Err(std::move(id).error());
    if (const auto blob = script->blobAt.find(tick->value); blob != script->blobAt.end()) {
        blobs.Send(Blob{*id, std::vector<std::byte>(blob->second, std::byte{0x5A})});
    }
    return {};
}
K::SystemResult LogBlobs(K::MessageReader<Blob> blobs, K::Query<K::Read<Marker>> markers, K::ResMut<ChannelLog> log, K::MessageWriter<Ping> pings) {
    for (const Blob* blob : blobs.Read()) {
        ++log->blobs;
        if (!markers.Contains(blob->entity)) ++log->blobsBeforeEntity;
    }
    if (!log.Read().pinged) {
        log->pinged = true;
        pings.Send(Ping{1});
    }
    return {};
}
K::SystemResult CountPings(K::MessageReader<N::FromPeer<Ping>> pings, K::ResMut<ServerLog> log) {
    log->pings += pings.Read().size();
    return {};
}

K::SystemOptions InMain(std::string name, const bool onServer) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = "Main";
    mount.stage = "Update";
    mount.conditions.push_back(onServer ? N::OnServer() : N::OnClient());
    options.mounts.push_back(std::move(mount));
    return options;
}

void RegisterChannelGame(O::WorldSetup& s, const Script& script) {
    auto& r = s.Registrar();
    r.Component<Marker>({.name = "Marker"});
    r.Message<Blob>({.name = "Blob"});
    r.Message<Ping>({.name = "Ping"});
    r.Resource<Script>({.name = "Script"});
    r.Resource<ChannelLog>({.name = "ChannelLog"});
    r.Resource<ServerLog>({.name = "ServerLog"});
    N::NetEntry net(s);
    net.Replicate<Marker>("Marker", MarkerCodec());
    net.ServerMessage<Blob>("Blob", BlobCodec());
    net.ClientMessage<Ping>("Ping", PingCodec());
    r.AddSystem<&RunScript>(Fixed("RunScript", true));
    r.AddSystem<&LogBlobs>(InMain("LogBlobs", false));
    r.AddSystem<&CountPings>(InMain("CountPings", true));
    s.Prepare([script](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(script);
        world.SetResource(ChannelLog{});
        world.SetResource(ServerLog{});
        world.SetResource(W::TimeSampling{15'625'000, W::SamplingMode::ManualDelta});
        return {};
    });
}

// A Link that passes datagrams to a MemoryLink end, except those drop says to drop (counted).
class FilterLink final : public N::Link {
public:
    explicit FilterLink(N::MemoryLink inner) : inner_(std::move(inner)) {}
    std::function<bool(std::span<const std::byte>)> drop;
    std::uint64_t dropped = 0;
    N::NetResult<void> Send(const N::Endpoint to, const std::span<const std::byte> datagram) override {
        if (drop && drop(datagram)) {
            ++dropped;
            return {};
        }
        return inner_.Send(to, datagram);
    }
    N::NetResult<std::optional<N::ReceivedDatagram>> Receive(const std::span<std::byte> buffer) override { return inner_.Receive(buffer); }

private:
    N::MemoryLink inner_;
};

// The pieces a datagram carries on each channel (empty when it cannot be read).
std::vector<std::uint32_t> PiecesOf(const std::span<const std::byte> datagram) {
    const auto summary = N::Connection::Inspect(datagram);
    return summary ? summary->piecesPerChannel : std::vector<std::uint32_t>{};
}
std::uint32_t TickOf(const std::span<const std::byte> datagram) {
    const auto summary = N::Connection::Inspect(datagram);
    return summary ? summary->header.tick : 0;
}
// Whether a datagram carries pieces of channel only.
bool OnlyOn(const std::span<const std::byte> datagram, const std::size_t channel) {
    const auto pieces = PiecesOf(datagram);
    bool any = false;
    for (std::size_t c = 0; c < pieces.size(); ++c) {
        if (pieces[c] == 0) continue;
        if (c != channel) return false;
        any = true;
    }
    return any;
}

// A server and a client of the channel game; their Links filter what they send.
struct Duo {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::pair<N::MemoryLink, N::MemoryLink> links = N::MemoryLink::Pair({});
    std::shared_ptr<FilterLink> serverLink;
    std::shared_ptr<FilterLink> clientLink;
    End server;
    End client;
    std::unique_ptr<O::Product> serverProduct, clientProduct;

    explicit Duo(const Script& script) {
        auto reader = [c = clock] { return *c; };
        serverLink = std::make_shared<FilterLink>(links.first);
        clientLink = std::make_shared<FilterLink>(links.second);
        for (End* end : {&server, &client}) {
            const N::NetRole role = end == &server ? N::NetRole::Server : N::NetRole::Client;
            end->net.role = role;
            end->role = N::NetWorldOptions{role, std::nullopt};
            end->range = role == N::NetRole::Server ? E::EntityIdsOptions{1, 100'000} : E::EntityIdsOptions{100'001, 200'000};
            end->build = [script](O::WorldSetup& s) { RegisterChannelGame(s, script); };
            end->net.clock = reader;
        }
        server.net.link = serverLink;
        server.net.seed = 31;
        client.net.link = clientLink;
        client.target.server = N::MemoryLink::EndpointA();
        client.target.userId = 5;
    }
    void Build() {
        auto s = O::Product::Build(Describe(server), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(s), Reported(s));
        serverProduct = std::move(*s);
        auto c = O::Product::Build(Describe(client), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(c), Reported(c));
        clientProduct = std::move(*c);
    }
    void Frame() {
        REQUIRE(static_cast<bool>(serverProduct->RunFrame()));
        REQUIRE(static_cast<bool>(clientProduct->RunFrame()));
        links.first.Advance();
        *clock += Ms(16);
    }
    K::World& ServerWorld() { return serverProduct->World("Net").GetWorld(); }
    K::World& ClientWorld() { return clientProduct->World("Net").GetWorld(); }
    std::uint64_t ServerTick() { return ServerWorld().Resource<W::Tick>()->value; }
    bool ClientHas(const std::uint32_t tick) {
        for (const K::EntityId id : ClientWorld().Entities()) {
            if (const Marker* marker = ClientWorld().Get<Marker>(id); marker != nullptr && marker->tick == tick) return true;
        }
        return false;
    }
    const ChannelLog& Log() { return *ClientWorld().Resource<ChannelLog>(); }
    N::PeerLedger Ledger() {
        for (const K::EntityId id : ServerWorld().Entities()) {
            if (const auto* ledger = ServerWorld().Get<N::PeerLedger>(id)) return *ledger;
        }
        return {};
    }
    const N::NetReplicaState& Replica() { return *ClientWorld().Resource<N::NetReplicaState>(); }
};

std::uint64_t DropOf(const std::array<std::uint64_t, N::kReplicaDropCount>& drops, const N::ReplicaDrop reason) {
    return drops[static_cast<std::size_t>(reason)];
}

// The channel the server messages go on.
constexpr std::size_t kMessageChannel = 0;

// C2's run: a Blob of 3000 bytes (three pieces) with a spawn at tick 20, another spawn at tick 21. With lose, the first
// datagram from tick 20 on that carries only a whole piece of the messages' channel is lost. The frame the tick-21
// entity arrives in, and the one the Blob is handed out in.
struct HeadOfLine {
    int entityFrame = -1;
    int blobFrame = -1;
    std::uint64_t lost = 0;
    std::uint64_t blobsBeforeEntity = 0;
};
HeadOfLine RunHeadOfLine(const bool lose) {
    Script script;
    script.spawnAt = {20, 21};
    script.blobAt = {{20, 3000}};
    Duo duo(script);
    if (lose) {
        duo.serverLink->drop = [&duo](const std::span<const std::byte> datagram) {
            return duo.serverLink->dropped == 0 && TickOf(datagram) >= 20 && datagram.size() > 1000 && OnlyOn(datagram, kMessageChannel);
        };
    }
    duo.Build();
    HeadOfLine out;
    for (int frame = 0; frame < 120; ++frame) {
        duo.Frame();
        if (out.entityFrame < 0 && duo.ClientHas(21)) out.entityFrame = frame;
        if (out.blobFrame < 0 && duo.Log().blobs > 0) out.blobFrame = frame;
    }
    out.lost = duo.serverLink->dropped;
    out.blobsBeforeEntity = duo.Log().blobsBeforeEntity;
    MESSAGE(std::string(lose ? "lossy" : "control") << ": tick-21 entity at frame " << out.entityFrame << ", Blob at frame " << out.blobFrame
                                         << ", datagrams lost " << out.lost << ", Blobs before their entity " << out.blobsBeforeEntity);
    return out;
}

} // namespace

TEST_CASE("channel: C2 a lost piece of a server message does not hold the structure back") {
    const HeadOfLine control = RunHeadOfLine(false);
    const HeadOfLine lossy = RunHeadOfLine(true);
    REQUIRE(control.entityFrame >= 0);
    REQUIRE(control.blobFrame >= 0);
    REQUIRE_MESSAGE(lossy.lost == 1, "the test Link lost one datagram of the messages' channel");
    CHECK_MESSAGE(lossy.entityFrame == control.entityFrame, "[nch-c2-structure] the tick-21 entity arrives as without the loss");
    CHECK_MESSAGE(lossy.blobFrame > control.blobFrame, "[nch-c2-blob-waits] the Blob waits for its lost piece");
    CHECK_MESSAGE(lossy.blobFrame >= 0, "[nch-c2-blob-arrives] the Blob is handed out once its piece is resent");
    CHECK_MESSAGE(lossy.blobsBeforeEntity == 0, "[nch-c2-blob-after-structure] the Blob is not handed out before its entity");
}

TEST_CASE("channel: C9 a structure update the connection refuses holds the message of its tick back") {
    Script script;
    // Ticks 30 to 33 fill the structure's send queue (4) while the client's acknowledgements are lost; tick 34 spawns
    // the entity its Blob points at, and its structure update is refused.
    script.spawnAt = {30, 31, 32, 33, 34};
    script.blobAt = {{34, 16}};
    Duo duo(script);
    duo.server.net.session.transport.sendQueueCapacity = 4;
    bool cut = false;
    duo.clientLink->drop = [&cut](std::span<const std::byte>) { return cut; };
    duo.Build();
    while (duo.ServerTick() < 29) duo.Frame();
    cut = true;
    while (duo.ServerTick() < 36) duo.Frame();
    cut = false;
    const std::uint64_t rejected = duo.Ledger().reliableRejected;
    for (int frame = 0; frame < 120; ++frame) duo.Frame();
    MESSAGE("refused sends " << rejected << ", Blobs " << duo.Log().blobs << ", before their entity " << duo.Log().blobsBeforeEntity
                             << ", entity of tick 34 at the client " << duo.ClientHas(34));
    REQUIRE_MESSAGE(rejected > 0, "the connection refused a structure update");
    CHECK_MESSAGE(duo.ClientHas(34), "the refused structure is sent later");
    CHECK_MESSAGE(duo.Log().blobs == 1, "[nch-c9-blob-arrives] the Blob is handed out");
    CHECK_MESSAGE(duo.Log().blobsBeforeEntity == 0, "[nch-c9-blob-after-structure] the Blob is not handed out before its entity");
}

TEST_CASE("channel: C10 a client message written in a new client World's first frame is not lost to its resync") {
    Script script;
    Duo duo(script);
    duo.Build();
    for (int frame = 0; frame < 40; ++frame) duo.Frame();
    REQUIRE(!PeersOf(duo.ServerWorld()).empty());
    const std::uint64_t pingsBefore = duo.ServerWorld().Resource<ServerLog>()->pings;
    const std::uint64_t staleBefore = DropOf(duo.Ledger().drops, N::ReplicaDrop::StaleEpoch);
    REQUIRE(static_cast<bool>(duo.clientProduct->ReplaceWorld("Net", {})));
    for (int frame = 0; frame < 20; ++frame) duo.Frame();
    const std::uint64_t pings = duo.ServerWorld().Resource<ServerLog>()->pings - pingsBefore;
    const std::uint64_t stale = DropOf(duo.Ledger().drops, N::ReplicaDrop::StaleEpoch) - staleBefore;
    MESSAGE("pings received from the new World " << pings << ", dropped as StaleEpoch " << stale << ", ledger epoch " << duo.Ledger().epoch);
    CHECK_MESSAGE(pings == 1, "[nch-c10-arrives] the server receives the new World's message");
    CHECK_MESSAGE(stale == 0, "[nch-c10-not-stale] it is not dropped as StaleEpoch");
}
