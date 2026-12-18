// The net channels declaration (docs/architecture/target/v2/net-channels-declaration.zh-Hant.md, section 6.1): C2 to
// C12, the channels replication and the product's messages go on (C7, C8 are in DiffReplicationTests.cpp). A small
// sample game: a component Marker (the tick it was spawned at), two server messages Blob and Note that point at an
// entity (any size), a client message Ping. The server follows a script of ticks; test Links between the ends drop
// chosen datagrams. Each CHECK carries a tag in brackets ("[nch-...]"): the batch's mutants expect it.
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
#include "engine/base/Fnv1a.hpp"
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
struct Note {
    K::EntityId entity = 0;
    std::vector<std::byte> payload;
};
struct Ping {
    std::uint32_t n = 0;
};

N::Codec<Marker> MarkerCodec() {
    return {[](N::NetWriter& w, const Marker& v) { w.Value(v.tick); }, [](N::NetReader& r, Marker& v) { return r.Value(v.tick); }, 1};
}
template <class M>
N::Codec<M> PointerCodec() {
    return {[](N::NetWriter& w, const M& v) {
                w.Value(v.entity);
                w.Value(static_cast<std::uint32_t>(v.payload.size()));
                w.Bytes(v.payload);
            },
            [](N::NetReader& r, M& v) {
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

// The server's script: at each tick of spawnAt, that many Markers spawned (one when not in spawnCount); at each tick of
// blobAt (noteAt) a Blob (Note) of that many payload bytes pointing at the first entity spawned that tick.
struct Script {
    static constexpr bool kInSummary = false;
    std::set<std::uint64_t> spawnAt;
    std::map<std::uint64_t, int> spawnCount;
    std::map<std::uint64_t, std::size_t> blobAt;
    std::map<std::uint64_t, std::size_t> noteAt;
};
// What the client saw: each Blob and Note, and whether the entity it points at was there when it was handed out.
struct ChannelLog {
    static constexpr bool kInSummary = false;
    std::uint64_t blobs = 0;
    std::uint64_t blobsBeforeEntity = 0;
    std::uint64_t notes = 0;
    std::uint64_t notesBeforeEntity = 0;
    // A client World writes one Ping at its first frame.
    bool pinged = false;
};
// What the server received.
struct ServerLog {
    static constexpr bool kInSummary = false;
    std::uint64_t pings = 0;
};

K::SystemResult RunScript(K::Res<W::Tick> tick, K::Res<Script> script, K::Spawn<K::Bundle<Marker>> spawn, K::MessageWriter<Blob> blobs,
                          K::MessageWriter<Note> notes) {
    if (!script->spawnAt.contains(tick->value)) return {};
    const auto count = script->spawnCount.find(tick->value);
    std::optional<K::EntityId> first;
    for (int i = 0; i < (count != script->spawnCount.end() ? count->second : 1); ++i) {
        auto id = spawn.New(Marker{static_cast<std::uint32_t>(tick->value)});
        if (!id) return GYO::Engine::Base::Err(std::move(id).error());
        if (!first) first = *id;
    }
    if (const auto blob = script->blobAt.find(tick->value); blob != script->blobAt.end()) {
        blobs.Send(Blob{*first, std::vector<std::byte>(blob->second, std::byte{0x5A})});
    }
    if (const auto note = script->noteAt.find(tick->value); note != script->noteAt.end()) {
        notes.Send(Note{*first, std::vector<std::byte>(note->second, std::byte{0x4E})});
    }
    return {};
}
K::SystemResult LogMessages(K::MessageReader<Blob> blobs, K::MessageReader<Note> notes, K::Query<K::Read<Marker>> markers,
                            K::ResMut<ChannelLog> log, K::MessageWriter<Ping> pings) {
    for (const Blob* blob : blobs.Read()) {
        ++log->blobs;
        if (!markers.Contains(blob->entity)) ++log->blobsBeforeEntity;
    }
    for (const Note* note : notes.Read()) {
        ++log->notes;
        if (!markers.Contains(note->entity)) ++log->notesBeforeEntity;
    }
    if (!log.Read().pinged) {
        log->pinged = true;
        pings.Send(Ping{1});
    }
    return {};
}
// A connection-scoped Blob (AddConnectionMessage) is handed out as FromServerWorld<Blob>.
K::SystemResult LogScopedBlobs(K::MessageReader<N::FromServerWorld<Blob>> blobs, K::Query<K::Read<Marker>> markers, K::ResMut<ChannelLog> log) {
    for (const N::FromServerWorld<Blob>* blob : blobs.Read()) {
        ++log->blobs;
        if (!markers.Contains(blob->message.entity)) ++log->blobsBeforeEntity;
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

// The product channels and which one each message goes on.
struct Layout {
    std::vector<N::NetChannel> channels = {N::NetChannel{std::string(kTestChannel)}};
    std::string blob = std::string(kTestChannel);
    std::string note = std::string(kTestChannel);
    std::string ping = std::string(kTestChannel);
    bool connectionScopedBlob = false;
};

void RegisterChannelGame(O::WorldSetup& s, const Script& script, const Layout& layout) {
    auto& r = s.Registrar();
    r.Component<Marker>({.name = "Marker"});
    // A connection-scoped Blob is the Product's (Duo): the net Module registers it in the World.
    if (!layout.connectionScopedBlob) r.Message<Blob>({.name = "Blob"});
    r.Message<Note>({.name = "Note"});
    r.Message<Ping>({.name = "Ping"});
    r.Resource<Script>({.name = "Script"});
    r.Resource<ChannelLog>({.name = "ChannelLog"});
    r.Resource<ServerLog>({.name = "ServerLog"});
    N::NetEntry net(s);
    net.Replicate<Marker>("Marker", MarkerCodec());
    if (!layout.connectionScopedBlob) net.ServerMessage<Blob>("Blob", layout.blob, PointerCodec<Blob>());
    net.ServerMessage<Note>("Note", layout.note, PointerCodec<Note>());
    net.ClientMessage<Ping>("Ping", layout.ping, PingCodec());
    r.AddSystem<&RunScript>(Fixed("RunScript", true));
    r.AddSystem<&LogMessages>(InMain("LogMessages", false));
    if (layout.connectionScopedBlob) r.AddSystem<&LogScopedBlobs>(InMain("LogScopedBlobs", false));
    r.AddSystem<&CountPings>(InMain("CountPings", true));
    s.Prepare([script](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(script);
        world.SetResource(ChannelLog{});
        world.SetResource(ServerLog{});
        world.SetResource(W::TimeSampling{15'625'000, W::SamplingMode::ManualDelta});
        return {};
    });
}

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
// Whether a datagram carries any piece of channel.
bool CarriesOn(const std::span<const std::byte> datagram, const std::size_t channel) {
    const auto pieces = PiecesOf(datagram);
    return channel < pieces.size() && pieces[channel] > 0;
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

    explicit Duo(const Script& script, const Layout& layout = {}) {
        auto reader = [c = clock] { return *c; };
        serverLink = std::make_shared<FilterLink>(links.first);
        clientLink = std::make_shared<FilterLink>(links.second);
        for (End* end : {&server, &client}) {
            const N::NetRole role = end == &server ? N::NetRole::Server : N::NetRole::Client;
            end->net.role = role;
            end->net.channels = layout.channels;
            if (layout.connectionScopedBlob) N::AddConnectionMessage<Blob>(end->net, "Blob", layout.blob, PointerCodec<Blob>());
            end->role = N::NetWorldOptions{role, std::nullopt};
            end->range = role == N::NetRole::Server ? E::EntityIdsOptions{1, 100'000} : E::EntityIdsOptions{100'001, 200'000};
            end->build = [script, layout](O::WorldSetup& s) { RegisterChannelGame(s, script, layout); };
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
    void Frames(const int n) {
        for (int i = 0; i < n; ++i) Frame();
    }
    K::World& ServerWorld() { return serverProduct->World("Net").GetWorld(); }
    K::World& ClientWorld() { return clientProduct->World("Net").GetWorld(); }
    N::NetService& ServerService() { return *serverProduct->Buffer().Find<N::NetService>(); }
    N::NetService& ClientService() { return *clientProduct->Buffer().Find<N::NetService>(); }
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
    std::uint64_t Pings() { return ServerWorld().Resource<ServerLog>()->pings; }
};

// The channel the server messages go on: the sample's one product channel (kTestChannel). Before the channels (S0)
// it was 0, shared with the structure.
constexpr std::size_t kMessageChannel = N::kFirstProductChannel;

// What happened in one run, by frame: when the entity of watchTick arrived, when the first Blob and Note were handed
// out, and whether a server message was ever held while that entity was missing.
struct Timeline {
    int entityFrame = -1;
    int blobFrame = -1;
    int noteFrame = -1;
    bool heldBeforeEntity = false;
    std::uint64_t lost = 0;
    ChannelLog log;
};
Timeline Watch(Duo& duo, const std::uint32_t watchTick, const int frames) {
    Timeline out;
    for (int frame = 0; frame < frames; ++frame) {
        duo.Frame();
        const bool has = duo.ClientHas(watchTick);
        if (!has && !duo.Replica().heldMessages.empty()) out.heldBeforeEntity = true;
        if (out.entityFrame < 0 && has) out.entityFrame = frame;
        if (out.blobFrame < 0 && duo.Log().blobs > 0) out.blobFrame = frame;
        if (out.noteFrame < 0 && duo.Log().notes > 0) out.noteFrame = frame;
    }
    out.lost = duo.serverLink->dropped;
    out.log = duo.Log();
    return out;
}
std::string Text(const char* name, const Timeline& t) {
    return std::string(name) + ": entity at frame " + std::to_string(t.entityFrame) + ", Blob at " + std::to_string(t.blobFrame) +
           ", Note at " + std::to_string(t.noteFrame) + ", held before the entity " + std::to_string(t.heldBeforeEntity) +
           ", datagrams lost " + std::to_string(t.lost) + ", Blobs before their entity " + std::to_string(t.log.blobsBeforeEntity) +
           ", Notes before their entity " + std::to_string(t.log.notesBeforeEntity);
}

// C2's run: a Blob of 3000 bytes (three pieces) with a spawn at tick 20, another spawn at tick 21. With lose, the first
// datagram from tick 20 on that carries only a whole piece of the messages' channel is lost.
Timeline RunHeadOfLine(const bool lose) {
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
    const Timeline out = Watch(duo, 21, 120);
    MESSAGE(Text(lose ? "lossy" : "control", out));
    return out;
}

// A run where the structure of tick 20 (150 entities: several pieces) loses its first datagram, so the server message
// of that tick (on a channel of kind, 16 bytes) arrives before it. connectionScoped: the Blob is the connection's and
// does not wait.
Timeline RunStructureLost(const N::ChannelKind kind, const bool lose, const bool connectionScoped) {
    Script script;
    script.spawnAt = {20};
    script.spawnCount = {{20, 150}};
    script.blobAt = {{20, 16}};
    Layout layout;
    layout.channels[0].kind = kind;
    layout.connectionScopedBlob = connectionScoped;
    Duo duo(script, layout);
    if (lose) {
        duo.serverLink->drop = [&duo](const std::span<const std::byte> datagram) {
            return duo.serverLink->dropped == 0 && TickOf(datagram) >= 20 && OnlyOn(datagram, N::kStructureChannel);
        };
    }
    duo.Build();
    const Timeline out = Watch(duo, 20, 120);
    MESSAGE(Text(lose ? "lossy" : "control", out));
    return out;
}

// Raw replication messages, as the ends write them.
std::vector<std::byte> RawServerMessage(const std::uint8_t kind, const std::uint32_t generation, const std::uint32_t epoch,
                                        const std::uint16_t wire, std::span<const std::byte> payload) {
    std::vector<std::byte> body;
    N::NetWriter writer(body);
    writer.Value(kind);
    writer.Value(generation);
    writer.Value(epoch);
    writer.Value(wire);
    writer.Value(std::uint32_t{0});
    writer.Value(static_cast<std::uint32_t>(payload.size()));
    writer.Bytes(payload);
    return body;
}
std::vector<std::byte> RawClientMessage(const std::uint32_t generation, const std::uint32_t epoch, const std::uint16_t wire,
                                        std::span<const std::byte> payload) {
    std::vector<std::byte> body;
    N::NetWriter writer(body);
    writer.Value(std::uint8_t{7});
    writer.Value(generation);
    writer.Value(epoch);
    writer.Value(wire);
    writer.Bytes(payload);
    return body;
}
std::vector<std::byte> Encoded(const Blob& blob) {
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    PointerCodec<Blob>().encode(writer, blob);
    return bytes;
}
std::vector<std::byte> Encoded(const Ping& ping) {
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    PingCodec().encode(writer, ping);
    return bytes;
}

} // namespace

TEST_CASE("channel: C2 a lost piece of a server message does not hold the structure back") {
    const Timeline control = RunHeadOfLine(false);
    const Timeline lossy = RunHeadOfLine(true);
    REQUIRE(control.entityFrame >= 0);
    REQUIRE_MESSAGE(control.blobFrame >= 0, "[nch-control] without loss the message is handed out");
    REQUIRE_MESSAGE(lossy.lost == 1, "the test Link lost one datagram of the messages' channel");
    CHECK_MESSAGE(lossy.entityFrame == control.entityFrame, "[nch-c2-structure] the tick-21 entity arrives as without the loss");
    CHECK_MESSAGE(lossy.blobFrame > control.blobFrame, "[nch-c2-blob-waits] the Blob waits for its lost piece");
    CHECK_MESSAGE(lossy.blobFrame >= 0, "[nch-c2-blob-arrives] the Blob is handed out once its piece is resent");
    CHECK_MESSAGE(lossy.log.blobsBeforeEntity == 0, "[nch-c2-blob-after-structure] the Blob is not handed out before its entity");
}

TEST_CASE("channel: C2b a lost piece on one product channel does not hold another product channel back") {
    auto run = [](const bool lose) {
        Script script;
        script.spawnAt = {20};
        script.blobAt = {{20, 3000}};
        script.noteAt = {{20, 16}};
        Layout layout;
        layout.channels = {N::NetChannel{"a", N::ChannelKind::OrderedReliable, N::ChannelDirection::ServerToClient},
                           N::NetChannel{"b", N::ChannelKind::OrderedReliable, N::ChannelDirection::ServerToClient},
                           N::NetChannel{"up", N::ChannelKind::OrderedReliable, N::ChannelDirection::ClientToServer}};
        layout.blob = "a";
        layout.note = "b";
        layout.ping = "up";
        Duo duo(script, layout);
        if (lose) {
            // Channel a is the first product channel.
            duo.serverLink->drop = [&duo](const std::span<const std::byte> datagram) {
                return duo.serverLink->dropped == 0 && TickOf(datagram) >= 20 && datagram.size() > 1000 &&
                       OnlyOn(datagram, N::kFirstProductChannel);
            };
        }
        duo.Build();
        const Timeline out = Watch(duo, 20, 120);
        MESSAGE(Text(lose ? "lossy" : "control", out));
        return out;
    };
    const Timeline control = run(false);
    const Timeline lossy = run(true);
    REQUIRE_MESSAGE(control.noteFrame >= 0, "[nch-control] without loss the message is handed out");
    REQUIRE_MESSAGE(lossy.lost == 1, "the test Link lost one datagram of channel a");
    CHECK_MESSAGE(lossy.noteFrame == control.noteFrame, "[nch-c2b-other-channel] the Note on b arrives as without the loss");
    CHECK_MESSAGE(lossy.blobFrame > control.blobFrame, "[nch-c2b-lost-waits] the Blob on a waits for its lost piece");
    CHECK(lossy.log.blobs == 1);
}

TEST_CASE("channel: C3 a message's channel is one of the Product's and carries its way (NT-E7); the table's names (NT-E8)") {
    auto reportedOf = [](const Layout& layout, const bool server) {
        Duo duo(Script{}, layout);
        auto built = O::Product::Build(Describe(server ? duo.server : duo.client), Units(true));
        return Reported(built);
    };
    Layout unknown;
    unknown.blob = "nowhere";
    CHECK_MESSAGE(reportedOf(unknown, true).find("NT-E7") != std::string::npos, "[nch-c3-unknown] a channel the Product has not");
    CHECK_MESSAGE(reportedOf(unknown, false).find("NT-E7") != std::string::npos, "[nch-c3-unknown] at the client too");
    Layout oneWay;
    oneWay.channels = {N::NetChannel{"down", N::ChannelKind::OrderedReliable, N::ChannelDirection::ServerToClient},
                       N::NetChannel{"up", N::ChannelKind::OrderedReliable, N::ChannelDirection::ClientToServer}};
    oneWay.blob = "down";
    oneWay.note = "down";
    oneWay.ping = "up";
    CHECK_MESSAGE(reportedOf(oneWay, true) == "built", "[nch-c3-direction-ok] each message on a channel of its way");
    Layout serverUp = oneWay;
    serverUp.blob = "up";
    CHECK_MESSAGE(reportedOf(serverUp, true).find("NT-E7") != std::string::npos, "[nch-c3-direction] a server message on a client's channel");
    Layout clientDown = oneWay;
    clientDown.ping = "down";
    CHECK_MESSAGE(reportedOf(clientDown, false).find("NT-E7") != std::string::npos, "[nch-c3-direction] a client message on a server's channel");
    // A connection-scoped message is the Product's: its channel is checked there, at both ends.
    Layout scopedUnknown = unknown;
    scopedUnknown.connectionScopedBlob = true;
    CHECK_MESSAGE(reportedOf(scopedUnknown, true).find("NT-E7") != std::string::npos, "[nch-c3-scoped] a connection-scoped message on a channel the Product has not");
    CHECK_MESSAGE(reportedOf(scopedUnknown, false).find("NT-E7") != std::string::npos, "[nch-c3-scoped] at the client too");
    Layout scopedUp = serverUp;
    scopedUp.connectionScopedBlob = true;
    CHECK_MESSAGE(reportedOf(scopedUp, false).find("NT-E7") != std::string::npos, "[nch-c3-scoped] a connection-scoped message on a client's channel");
    Layout scopedDown = oneWay;
    scopedDown.connectionScopedBlob = true;
    CHECK_MESSAGE(reportedOf(scopedDown, true) == "built", "[nch-c3-scoped] a connection-scoped message on a server's channel");
    // A connection-scoped message's name is its identity (its wire id is its place by name): given twice, NT-E8.
    struct Twice {
        std::uint32_t value = 0;
    };
    Layout scoped;
    scoped.connectionScopedBlob = true;
    Duo twiceNamed(Script{}, scoped);
    N::AddConnectionMessage<Twice>(twiceNamed.server.net, "Blob", scoped.blob,
                                   N::Codec<Twice>{[](N::NetWriter& w, const Twice& v) { w.Value(v.value); },
                                                   [](N::NetReader& r, Twice& v) { return r.Value(v.value); }, 1});
    const std::string scopedTwice = Reported(O::Product::Build(Describe(twiceNamed.server), Units(true)));
    CHECK_MESSAGE(scopedTwice.find("NT-E8") != std::string::npos, "[nch-c3-scoped-twice] a connection-scoped name given twice: " << scopedTwice);
    Layout twice;
    twice.channels = {N::NetChannel{"game"}, N::NetChannel{"game"}};
    const std::string doubled = reportedOf(twice, true);
    CHECK_MESSAGE(doubled.find("NT-E8") != std::string::npos, "[nch-c3-twice] a name given twice: " << doubled);
    Layout unnamed;
    unnamed.channels = {N::NetChannel{"game"}, N::NetChannel{""}};
    CHECK_MESSAGE(reportedOf(unnamed, true).find("NT-E8") != std::string::npos, "[nch-c3-unnamed] a channel without a name");
}

TEST_CASE("channel: C4 the protocol hash takes the channels and the wire settings, not the sender's own settings") {
    auto transportOf = [](const std::function<void(N::NetProductOptions&)>& change) {
        N::NetProductOptions options;
        options.channels = {N::NetChannel{"a"}, N::NetChannel{"b", N::ChannelKind::Unreliable}};
        change(options);
        return N::NetService(options, nullptr, 1, 2).TransportHash();
    };
    const std::uint64_t base = transportOf([](N::NetProductOptions&) {});
    CHECK_MESSAGE(transportOf([](auto& o) { o.channels[0].name = "c"; }) != base, "[nch-c4-table] a channel's name");
    CHECK_MESSAGE(transportOf([](auto& o) { o.channels[1].kind = N::ChannelKind::SequencedUnreliable; }) != base, "[nch-c4-table] a kind");
    CHECK_MESSAGE(transportOf([](auto& o) { o.channels[0].direction = N::ChannelDirection::ServerToClient; }) != base, "[nch-c4-table] a direction");
    CHECK_MESSAGE(transportOf([](auto& o) { std::swap(o.channels[0], o.channels[1]); }) != base, "[nch-c4-table] the order");
    CHECK_MESSAGE(transportOf([](auto& o) { o.channels.pop_back(); }) != base, "[nch-c4-table] one channel fewer");
    CHECK_MESSAGE(transportOf([](auto& o) { o.session.transport.mtu -= 100; }) != base, "[nch-c4-transport] the mtu");
    CHECK_MESSAGE(transportOf([](auto& o) { o.session.transport.maxMessageBytes /= 2; }) != base, "[nch-c4-transport] maxMessageBytes");
    CHECK_MESSAGE(transportOf([](auto& o) { o.session.transport.reliableWindow /= 2; }) != base, "[nch-c4-transport] reliableWindow");
    CHECK_MESSAGE(transportOf([](auto& o) {
                      o.channels[0].priority = 5;
                      o.channels[0].resendFactor = 3.0;
                      o.channels[0].resendMinDelay = Ms(200);
                  }) == base,
                  "[nch-c4-sender-only] priorities and resend settings are the sender's");

    // The registrations: the channel a message goes on.
    auto registryWith = [](const std::string& channel, const bool client) {
        N::NetRegistry registry;
        auto entry = std::make_shared<N::MessageEntry<Ping>>();
        entry->name = "Ping";
        entry->channel = channel;
        (client ? registry.clientMessages : registry.messages).push_back(entry);
        return registry.Hash();
    };
    CHECK_MESSAGE(registryWith("a", false) != registryWith("b", false), "[nch-c4-message-channel] a server message's channel");
    CHECK_MESSAGE(registryWith("a", true) != registryWith("b", true), "[nch-c4-message-channel] a client message's channel");
    // The connection-scoped messages are the connection's: in the transport hash, by name, version and channel.
    const auto withBlob = [](const std::string& name, const std::string& channel, const std::uint32_t version) {
        return [=](N::NetProductOptions& o) {
            N::Codec<Blob> codec = PointerCodec<Blob>();
            codec.version = version;
            N::AddConnectionMessage<Blob>(o, name, channel, codec);
        };
    };
    const std::uint64_t blob = transportOf(withBlob("Blob", "a", 1));
    CHECK_MESSAGE(blob != base, "[nch-c4-connection-scoped] a connection-scoped server message");
    CHECK_MESSAGE(transportOf(withBlob("Other", "a", 1)) != blob, "[nch-c4-connection-scoped] its name");
    CHECK_MESSAGE(transportOf(withBlob("Blob", "b", 1)) != blob, "[nch-c4-connection-scoped] its channel");
    CHECK_MESSAGE(transportOf(withBlob("Blob", "a", 2)) != blob, "[nch-c4-connection-scoped] its codec's version");
    // Without server and client messages the registrations hash as before the channels.
    CHECK_MESSAGE(N::NetRegistry{}.Hash() == GYO::Engine::Base::Fnv1a64("gyo.net.registrations/3;"), "[nch-c4-pinned] an empty registry");

    // Two ends with other channels do not connect; other priorities do.
    {
        Duo duo(Script{});
        duo.client.net.channels.push_back(N::NetChannel{"extra"});
        duo.Build();
        duo.Frames(10);
        const auto& seen = duo.ClientWorld().Resource<Seen>()->disconnected;
        REQUIRE(seen.size() == 1);
        CHECK_MESSAGE(seen[0].reason == N::DisconnectReason::ProtocolMismatch, "[nch-c4-mismatch] another channel table");
    }
    {
        Duo duo(Script{});
        duo.client.net.channels[0].priority = 7;
        duo.client.net.channels[0].resendMinDelay = Ms(300);
        duo.Build();
        duo.Frames(10);
        CHECK_MESSAGE(PeersOf(duo.ServerWorld()).size() == 1, "[nch-c4-sender-only] other priorities still connect");
    }
}

TEST_CASE("channel: C5 a message on another channel than its own is dropped as Malformed") {
    Layout layout;
    layout.channels = {N::NetChannel{"game"}, N::NetChannel{"other"}};
    Duo duo(Script{}, layout);
    duo.Build();
    duo.Frames(30);
    REQUIRE(PeersOf(duo.ServerWorld()).size() == 1);
    const std::size_t game = *duo.ServerService().ChannelIndex("game");
    const std::size_t other = *duo.ServerService().ChannelIndex("other");
    const std::uint32_t generation = duo.ServerService().Generation();
    const std::uint32_t epoch = duo.Ledger().epoch;
    N::Connection* down = duo.ServerService().Server()->Find(duo.ServerService().Server()->ConnectionIds().front());
    N::Connection* up = duo.ClientService().Client()->Transport();
    REQUIRE(down != nullptr);
    REQUIRE(up != nullptr);
    const std::vector<std::byte> blob = Encoded(Blob{1, {}});
    const std::uint64_t before = DropOf(duo.Replica().drops, N::ReplicaDrop::Malformed);
    // A server message on the structure's channel; a confirmation on a product channel; Blob (on "game") on "other".
    REQUIRE(down->Send(N::kStructureChannel, RawServerMessage(3, generation, epoch, 0, blob)).has_value());
    REQUIRE(down->Send(game, RawServerMessage(2, generation, epoch, 0, blob)).has_value());
    REQUIRE(down->Send(other, RawServerMessage(3, generation, epoch, 0, blob)).has_value());
    duo.Frames(5);
    CHECK_MESSAGE(DropOf(duo.Replica().drops, N::ReplicaDrop::Malformed) - before == 3, "[nch-c5-client] each counted Malformed at the client");
    CHECK_MESSAGE(duo.Log().blobs == 0, "[nch-c5-client] none reaches the World");
    // Ping (on "game") on "other".
    const std::uint64_t serverBefore = DropOf(duo.Ledger().drops, N::ReplicaDrop::Malformed);
    const std::uint64_t pingsBefore = duo.Pings();
    REQUIRE(up->Send(other, RawClientMessage(generation, epoch, 0, Encoded(Ping{3}))).has_value());
    duo.Frames(5);
    CHECK_MESSAGE(DropOf(duo.Ledger().drops, N::ReplicaDrop::Malformed) - serverBefore == 1, "[nch-c5-server] counted Malformed at the server");
    CHECK_MESSAGE(duo.Pings() == pingsBefore, "[nch-c5-server] it does not reach the World");
}

TEST_CASE("channel: C5c a connection-scoped message on another channel than its own, or of no connection-scoped message, is dropped as Malformed") {
    Layout layout;
    layout.channels = {N::NetChannel{"game"}, N::NetChannel{"other"}};
    layout.blob = "game";
    layout.connectionScopedBlob = true;
    Duo duo(Script{}, layout);
    duo.Build();
    duo.Frames(30);
    REQUIRE(PeersOf(duo.ServerWorld()).size() == 1);
    const std::size_t game = *duo.ServerService().ChannelIndex("game");
    const std::size_t other = *duo.ServerService().ChannelIndex("other");
    const std::uint32_t generation = duo.ServerService().Generation();
    N::Connection* down = duo.ServerService().Server()->Find(duo.ServerService().Server()->ConnectionIds().front());
    REQUIRE(down != nullptr);
    // Kind 11: Head(11, generation, 0), the wire id (u16), the length (u32), the bytes.
    auto scoped = [generation](const std::uint16_t wire) {
        const std::vector<std::byte> payload = Encoded(Blob{1, {}});
        std::vector<std::byte> body;
        N::NetWriter writer(body);
        writer.Value(std::uint8_t{11});
        writer.Value(generation);
        writer.Value(std::uint32_t{0});
        writer.Value(wire);
        writer.Value(static_cast<std::uint32_t>(payload.size()));
        writer.Bytes(payload);
        return body;
    };
    const std::uint64_t before = DropOf(duo.Replica().drops, N::ReplicaDrop::Malformed);
    REQUIRE(down->Send(game, scoped(0)).has_value());
    duo.Frames(5);
    REQUIRE_MESSAGE(duo.Log().blobs == 1, "[nch-c5c-control] the Blob on its channel is handed out");
    REQUIRE(down->Send(other, scoped(0)).has_value());
    REQUIRE(down->Send(game, scoped(1)).has_value());
    duo.Frames(5);
    CHECK_MESSAGE(DropOf(duo.Replica().drops, N::ReplicaDrop::Malformed) - before == 2, "[nch-c5c-scoped] each counted Malformed at the client");
    CHECK_MESSAGE(duo.Log().blobs == 1, "[nch-c5c-scoped] none reaches the World");
}

TEST_CASE("channel: C5b what comes on a channel the other end does not send on is read and counted Malformed") {
    Layout layout;
    layout.channels = {N::NetChannel{"down", N::ChannelKind::OrderedReliable, N::ChannelDirection::ServerToClient},
                       N::NetChannel{"up", N::ChannelKind::OrderedReliable, N::ChannelDirection::ClientToServer}};
    layout.blob = "down";
    layout.note = "down";
    layout.ping = "up";
    Duo duo(Script{}, layout);
    duo.Build();
    duo.Frames(30);
    REQUIRE(PeersOf(duo.ServerWorld()).size() == 1);
    const std::size_t down = *duo.ServerService().ChannelIndex("down");
    const std::size_t up = *duo.ServerService().ChannelIndex("up");
    N::Connection* atServer = duo.ServerService().Server()->Find(duo.ServerService().Server()->ConnectionIds().front());
    N::Connection* atClient = duo.ClientService().Client()->Transport();
    REQUIRE(atServer != nullptr);
    REQUIRE(atClient != nullptr);
    const std::vector<std::byte> junk(8, std::byte{0x2A});
    // The server on the client's ways: its two channels and "up".
    const std::uint64_t clientBefore = DropOf(duo.Replica().drops, N::ReplicaDrop::Malformed);
    for (const std::size_t index : {N::kConfirmChannel, N::kInputsChannel, up}) REQUIRE(atServer->Send(index, junk).has_value());
    // The client on the server's ways: its two channels and "down".
    const std::uint64_t serverBefore = DropOf(duo.Ledger().drops, N::ReplicaDrop::Malformed);
    for (const std::size_t index : {N::kStructureChannel, N::kValuesChannel, down}) REQUIRE(atClient->Send(index, junk).has_value());
    duo.Frames(5);
    CHECK_MESSAGE(DropOf(duo.Replica().drops, N::ReplicaDrop::Malformed) - clientBefore == 3, "[nch-c5b-client] each read and counted at the client");
    CHECK_MESSAGE(DropOf(duo.Ledger().drops, N::ReplicaDrop::Malformed) - serverBefore == 3, "[nch-c5b-server] each read and counted at the server");
}

TEST_CASE("channel: C6 a server message on any kind of channel waits for the structure it needs") {
    for (const N::ChannelKind kind : {N::ChannelKind::Unreliable, N::ChannelKind::SequencedUnreliable, N::ChannelKind::UnorderedReliable,
                                      N::ChannelKind::OrderedReliable, N::ChannelKind::SequencedReliable}) {
        CAPTURE(static_cast<int>(kind));
        const Timeline lossy = RunStructureLost(kind, true, false);
        REQUIRE_MESSAGE(lossy.lost == 1, "the test Link lost one datagram of the structure");
        CHECK_MESSAGE(lossy.heldBeforeEntity, "[nch-c6-held] the Blob arrived before its structure and was kept");
        CHECK_MESSAGE(lossy.log.blobs == 1, "[nch-c6-arrives] the Blob is handed out");
        CHECK_MESSAGE(lossy.log.blobsBeforeEntity == 0, "[nch-c6-after-structure] not before its entity");
    }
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

TEST_CASE("channel: C9b a refused structure whose changes undo themselves is still sent, so the message of its tick goes out") {
    Script script;
    // The entity of tick 34 is spawned under a refused structure update and despawned before it could go: nothing is
    // left to change, but the Blob of tick 34 needs that tick. A structure update (empty) still follows.
    script.spawnAt = {30, 31, 32, 33, 34};
    script.blobAt = {{34, 16}};
    Duo duo(script);
    duo.server.net.session.transport.sendQueueCapacity = 4;
    bool cut = false;
    duo.clientLink->drop = [&cut](std::span<const std::byte>) { return cut; };
    duo.Build();
    while (duo.ServerTick() < 29) duo.Frame();
    cut = true;
    while (duo.ServerTick() < 34) duo.Frame();
    REQUIRE(duo.Ledger().reliableRejected > 0);
    for (const K::EntityId id : duo.ServerWorld().Entities()) {
        if (const Marker* marker = duo.ServerWorld().Get<Marker>(id); marker != nullptr && marker->tick == 34) {
            REQUIRE(duo.ServerWorld().Despawn(id));
        }
    }
    while (duo.ServerTick() < 36) duo.Frame();
    cut = false;
    for (int frame = 0; frame < 120; ++frame) duo.Frame();
    MESSAGE("Blobs " << duo.Log().blobs << ", held " << duo.Replica().heldMessages.size());
    CHECK_MESSAGE(duo.Log().blobs == 1, "[nch-c9b-owed] the Blob is handed out");
    CHECK(duo.Replica().heldMessages.empty());
}

TEST_CASE("channel: C10 a client message written in a new client World's first frame is not lost to its resync") {
    Script script;
    Duo duo(script);
    duo.server.net.session.timeoutAfter = Ms(300);
    duo.Build();
    duo.Frames(40);
    REQUIRE(!PeersOf(duo.ServerWorld()).empty());
    const std::uint64_t pingsBefore = duo.Pings();
    const std::uint64_t staleBefore = DropOf(duo.Ledger().drops, N::ReplicaDrop::StaleEpoch);
    REQUIRE(static_cast<bool>(duo.clientProduct->ReplaceWorld("Net", {})));
    duo.Frames(20);
    const std::uint64_t pings = duo.Pings() - pingsBefore;
    const std::uint64_t stale = DropOf(duo.Ledger().drops, N::ReplicaDrop::StaleEpoch) - staleBefore;
    MESSAGE("pings received from the new World " << pings << ", dropped as StaleEpoch " << stale << ", ledger epoch " << duo.Ledger().epoch);
    CHECK_MESSAGE(pings == 1, "[nch-c10-arrives] the server receives the new World's message");
    CHECK_MESSAGE(stale == 0, "[nch-c10-not-stale] it is not dropped as StaleEpoch");

    // One of an older epoch is still dropped and counted.
    const std::uint32_t generation = duo.ServerService().Generation();
    const std::uint32_t epoch = duo.Ledger().epoch;
    REQUIRE(epoch >= 1);
    const std::size_t channel = *duo.ClientService().ChannelIndex(kTestChannel);
    N::Connection* up = duo.ClientService().Client()->Transport();
    REQUIRE(up != nullptr);
    REQUIRE(up->Send(channel, RawClientMessage(generation, epoch - 1, 0, Encoded(Ping{2}))).has_value());
    duo.Frames(5);
    CHECK_MESSAGE(DropOf(duo.Ledger().drops, N::ReplicaDrop::StaleEpoch) - staleBefore == 1, "[nch-c10-older] an older epoch is counted");
    CHECK(duo.Pings() - pingsBefore == 1);

    // One of a newer epoch than the ledger is none a client World sends (it sends once it mirrors a server World, after
    // its Resync): dropped and counted as StaleEpoch too.
    REQUIRE(up->Send(channel, RawClientMessage(generation, epoch + 5, 0, Encoded(Ping{3}))).has_value());
    duo.Frames(5);
    CHECK_MESSAGE(DropOf(duo.Ledger().drops, N::ReplicaDrop::StaleEpoch) - staleBefore == 2, "[nch-c10-newer] a newer epoch is counted");
    CHECK(duo.Pings() - pingsBefore == 1);
}

TEST_CASE("channel: C11 a server message a client World holds stays held when the server's World is replaced; the new World's are not sent to it") {
    Script script;
    script.spawnAt = {20};
    script.spawnCount = {{20, 150}};
    script.blobAt = {{20, 16}};
    Duo duo(script);
    // From the server's tick 20 on, the structure (several pieces) never arrives whole: every datagram with a piece of
    // it is lost, but one that carries a server message too. So each Blob is held. (The replaced World's ticks start
    // again: the loss goes on for them.)
    auto started = std::make_shared<bool>(false);
    duo.serverLink->drop = [started](const std::span<const std::byte> datagram) {
        if (TickOf(datagram) >= 20) *started = true;
        return *started && CarriesOn(datagram, N::kStructureChannel) && !CarriesOn(datagram, kMessageChannel);
    };
    duo.Build();
    while (duo.Replica().serverMessagesReceived == 0 && duo.ServerTick() < 60) duo.Frame();
    duo.Frames(2);
    const std::size_t held = duo.Replica().heldMessages.size();
    REQUIRE_MESSAGE(held == 1, "the Blob waits for its structure");
    const std::uint64_t received = duo.Replica().serverMessagesReceived;
    const std::uint64_t staleBefore = DropOf(duo.Replica().drops, N::ReplicaDrop::StaleGeneration);
    const std::uint64_t newerBefore = DropOf(duo.Replica().drops, N::ReplicaDrop::NewerGeneration);
    // The new server World writes a Blob of its own at its tick 20; the client World stays (the World generation gate).
    REQUIRE(static_cast<bool>(duo.serverProduct->ReplaceWorld("Net", {})));
    duo.Frames(40);
    const auto& replica = duo.Replica();
    const std::uint64_t stale = DropOf(replica.drops, N::ReplicaDrop::StaleGeneration) - staleBefore;
    MESSAGE("held " << held << ", held now " << replica.heldMessages.size() << ", received " << replica.serverMessagesReceived
                    << ", withheld at the server " << duo.Ledger().serverMessagesWithheld << ", Blobs " << duo.Log().blobs);
    REQUIRE_MESSAGE(duo.ServerTick() >= 20, "the new World reached the tick of its Blob");
    CHECK_MESSAGE(replica.heldMessages.size() == held, "[nch-c11-kept] the one held for the World it mirrors stays held");
    CHECK_MESSAGE(replica.serverMessagesReceived == received, "[nch-c11-not-sent] none of the new World's reaches it");
    CHECK_MESSAGE(duo.Ledger().serverMessagesSent == 0, "[nch-c11-not-sent] the new World sends it none");
    CHECK_MESSAGE(DropOf(replica.drops, N::ReplicaDrop::NewerGeneration) == newerBefore,
                  "[nch-c11-not-sent] nothing of the new World came to be dropped");
    CHECK_MESSAGE(duo.Ledger().serverMessagesWithheld > 0, "[nch-c11-paused] the new World's Blob is counted as not sent");
    CHECK(duo.Log().blobs == 0);
    // Received = handed out + dropped + still held.
    CHECK_MESSAGE(replica.serverMessagesReceived == replica.serverMessagesDelivered + stale + replica.heldMessages.size(),
                  "[nch-c11-balance] received = handed out + dropped + held");
}

TEST_CASE("channel: C12 a connection-scoped server message does not wait for the structure") {
    const Timeline control = RunStructureLost(N::ChannelKind::OrderedReliable, false, true);
    const Timeline lossy = RunStructureLost(N::ChannelKind::OrderedReliable, true, true);
    REQUIRE(lossy.lost == 1);
    REQUIRE_MESSAGE(control.blobFrame >= 0, "[nch-control] without loss the message is handed out");
    CHECK_MESSAGE(lossy.entityFrame > control.entityFrame, "the structure was held back by the loss");
    CHECK_MESSAGE(lossy.blobFrame == control.blobFrame, "[nch-c12-at-once] the connection-scoped Blob is handed out as without the loss");
    CHECK_MESSAGE(lossy.log.blobsBeforeEntity == 1, "[nch-c12-before-entity] before its entity");
    // The same Blob registered as an ordinary one waits.
    const Timeline waiting = RunStructureLost(N::ChannelKind::OrderedReliable, true, false);
    CHECK_MESSAGE(waiting.blobFrame > control.blobFrame, "[nch-c12-ordinary-waits] an ordinary one waits for the structure");
}
