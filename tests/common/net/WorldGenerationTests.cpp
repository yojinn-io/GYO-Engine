// The World generation gate (docs/architecture/target/v2/world-generation-gate-declaration.zh-Hant.md, section 8.1):
// a client World mirrors one server World; a newer server World's messages are not written into it, the server sends
// an existing connection nothing of a replaced World until its client World asks for it (a resync of the current
// generation), and the client is told once per generation. Cases are tagged [wg-...].
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "GameTestSupport.hpp"
#include "NetTestSupport.hpp"
#include "engine/net/MemoryLink.hpp"
#include "engine/net/PacketHeader.hpp"

namespace N = GYO::Engine::Net;
using namespace GYO::Test::Net;

namespace {

// A client message the client World writes in its first frames (the uplink's generation).
struct Ping {
    std::uint32_t value = 0;
};
inline void HashValue(K::Hasher& h, const Ping& v) { HashValue(h, v.value); }
N::Codec<Ping> PingCodec() {
    return {[](N::NetWriter& w, const Ping& v) { w.Value(v.value); }, [](N::NetReader& r, Ping& v) { return r.Value(v.value); }, 1};
}

// At a client: the notices of replaced server Worlds, and the Pings written (one a frame while pings is above 0).
struct ClientSide {
    static constexpr bool kInSummary = false;
    std::vector<std::uint32_t> notices;
    std::uint32_t pings = 0;
    std::uint32_t written = 0;
    // The numbered DoorOpened (door from kNumbered on) in the order they were handed out.
    std::vector<K::EntityId> numbered;
};
// At the server: the Pings that reached this World.
struct ServerSide {
    static constexpr bool kInSummary = false;
    std::uint64_t pings = 0;
    // While numbering, the server writes a DoorOpened a frame, door kNumbered + 1, + 2, ...
    bool numbering = false;
    std::uint32_t numbered = 0;
};
constexpr K::EntityId kNumbered = 1'000'000;

K::SystemResult KeepNotices(K::MessageReader<N::ServerWorldReplaced> replaced, K::ResMut<ClientSide> side) {
    for (const N::ServerWorldReplaced* notice : replaced.Read()) side->notices.push_back(notice->generation);
    return {};
}
K::SystemResult WritePings(K::Res<N::NetWorldLink> link, K::ResMut<ClientSide> side, K::MessageWriter<Ping> pings) {
    if (link->clientPeer == 0 || side.Read().written >= side.Read().pings) return {};
    pings.Send(Ping{side->written++});
    return {};
}
K::SystemResult NumberDoors(K::ResMut<ServerSide> side, K::MessageWriter<DoorOpened> opened) {
    if (!side.Read().numbering) return {};
    opened.Send(DoorOpened{kNumbered + ++side->numbered, 1});
    return {};
}
K::SystemResult KeepNumbered(K::MessageReader<DoorOpened> opened, K::ResMut<ClientSide> side) {
    for (const DoorOpened* message : opened.Read()) {
        if (message->door > kNumbered) side->numbered.push_back(message->door);
    }
    return {};
}
K::SystemResult TakePings(K::MessageReader<N::FromPeer<Ping>> pings, K::ResMut<ServerSide> side) {
    side->pings += pings.Read().size();
    return {};
}

K::SystemOptions MainUpdate(std::string name, const bool onServer) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = "Main";
    mount.stage = "Update";
    mount.conditions.push_back(onServer ? N::OnServer() : N::OnClient());
    options.mounts.push_back(std::move(mount));
    return options;
}

// The sample game with the Ping and the logs; a client World writes pings Pings once connected (ServerWorldReplaced is
// a client World's only).
void RegisterGateGame(O::WorldSetup& s, const GameRules rules, const std::uint32_t pings, const bool client) {
    RegisterGame(s, rules);
    auto& r = s.Registrar();
    r.Message<Ping>({.name = "Ping"});
    r.Resource<ClientSide>({.name = "ClientSide"});
    r.Resource<ServerSide>({.name = "ServerSide"});
    N::NetEntry net(s);
    net.ClientMessage<Ping>("Ping", std::string(kTestChannel), PingCodec());
    if (client) r.AddSystem<&KeepNotices>(MainUpdate("KeepNotices", false));
    if (client) r.AddSystem<&KeepNumbered>(MainUpdate("KeepNumbered", false));
    r.AddSystem<&NumberDoors>(MainUpdate("NumberDoors", true));
    r.AddSystem<&WritePings>(MainUpdate("WritePings", false));
    r.AddSystem<&TakePings>(MainUpdate("TakePings", true));
    s.Prepare([pings](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        ClientSide side;
        side.pings = pings;
        world.SetResource(side);
        world.SetResource(ServerSide{});
        return {};
    });
}

struct Clock {
    std::shared_ptr<N::NetTime> now = std::make_shared<N::NetTime>(0);
    std::function<N::NetTime()> Reader() const {
        auto shared = now;
        return [shared] { return *shared; };
    }
};

// A server and one client of the sample game over a MemoryLink (the server's datagrams that dropToClient says to drop
// are lost). The rules stop at tick 15 of each server World, so a
// World's state is still once its link has drained.
struct Gate {
    Clock clock;
    std::pair<N::MemoryLink, N::MemoryLink> links;
    End server;
    End client;
    std::unique_ptr<O::Product> serverProduct;
    std::unique_ptr<O::Product> clientProduct;

    explicit Gate(const N::MemoryLinkSettings& link = {}, const std::uint32_t pings = 0, const GameRules rules = GameRules{15, true},
                  std::function<bool(std::span<const std::byte>)> dropToClient = {})
        : links(N::MemoryLink::Pair(link)), server(GameEnd(N::NetRole::Server, rules)), client(GameEnd(N::NetRole::Client, rules)) {
        server.build = [rules](O::WorldSetup& s) { RegisterGateGame(s, rules, 0, false); };
        client.build = [rules, pings](O::WorldSetup& s) { RegisterGateGame(s, rules, pings, true); };
        if (dropToClient) {
            server.net.link = std::make_shared<FilterLink>(links.first, std::move(dropToClient));
        } else {
            server.net.link = std::make_shared<N::MemoryLink>(links.first);
        }
        server.net.clock = clock.Reader();
        server.net.seed = 11;
        client.net.link = std::make_shared<N::MemoryLink>(links.second);
        client.target.server = N::MemoryLink::EndpointA();
        client.target.userId = 5;
        client.net.clock = clock.Reader();
        auto s = O::Product::Build(Describe(server), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(s), Reported(s));
        serverProduct = std::move(*s);
        auto c = O::Product::Build(Describe(client), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(c), Reported(c));
        clientProduct = std::move(*c);
    }
    void ServerFrame() { REQUIRE(static_cast<bool>(serverProduct->RunFrame())); }
    void ClientFrame() {
        REQUIRE(static_cast<bool>(clientProduct->RunFrame()));
        links.first.Advance();
        *clock.now += Ms(16);
    }
    void Frames(const int count) {
        for (int i = 0; i < count; ++i) {
            ServerFrame();
            ClientFrame();
        }
    }
    void ReplaceServer() { REQUIRE(static_cast<bool>(serverProduct->ReplaceWorld("Net", {}))); }
    void ReplaceClient() { REQUIRE(static_cast<bool>(clientProduct->ReplaceWorld("Net", {}))); }
    K::World& ServerWorld() { return serverProduct->World("Net").GetWorld(); }
    K::World& ClientWorld() { return clientProduct->World("Net").GetWorld(); }
    const N::NetReplicaState& Replica() { return *ClientWorld().Resource<N::NetReplicaState>(); }
    const ClientSide& Client() { return *ClientWorld().Resource<ClientSide>(); }
    const ServerSide& Server() { return *ServerWorld().Resource<ServerSide>(); }
    N::PeerLedger Ledger() {
        for (const K::EntityId id : ServerWorld().Entities()) {
            if (const auto* ledger = ServerWorld().Get<N::PeerLedger>(id)) return *ledger;
        }
        return {};
    }
    N::NetService& ServerService() { return *serverProduct->Buffer().Find<N::NetService>(); }
    std::uint32_t ConnectionId() {
        const auto ids = ServerService().Server()->ConnectionIds();
        REQUIRE(ids.size() == 1);
        return ids[0];
    }
    // The server sends nothing of its World to the client: its client World is for an earlier server World.
    bool Withholds() { return ServerService().Server()->AskedGenerationOf(ConnectionId()) != ServerService().Generation(); }
};

} // namespace

TEST_CASE("replication: G1 a client World that stays receives nothing of a newer server World [wg-g1]") {
    Gate gate;
    gate.Frames(30);
    const GameState before = StateOf(gate.ServerWorld());
    REQUIRE(StateOf(gate.ClientWorld()) == before);
    const std::uint64_t rejectedBefore = DropOf(gate.Replica().drops, N::ReplicaDrop::SpawnRejected);
    gate.ReplaceServer();
    gate.Frames(40);
    REQUIRE_MESSAGE(StateOf(gate.ServerWorld()) != before, "the new server World has its own entities");
    CHECK_MESSAGE(StateOf(gate.ClientWorld()) == before, "[wg-g1-kept] the client World still mirrors the first server World");
    CHECK_MESSAGE(DropOf(gate.Replica().drops, N::ReplicaDrop::SpawnRejected) == rejectedBefore,
                  "[wg-g1-no-spawn] nothing of the new World was spawned into it");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wg-g1-generation] it mirrors generation 1");
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wg-g1-notice] told once that the server World is 2");
    const N::PeerLedger ledger = gate.Ledger();
    CHECK_MESSAGE(gate.Withholds(), "[wg-g1-paused] the new server World sends nothing to a client World of the first");
    CHECK_MESSAGE(ledger.structuresSent == 0, "[wg-g1-no-structure] no structure update went out");
    CHECK_MESSAGE(ledger.valuePartsSent == 0, "[wg-g1-no-values] no value part went out");
}

TEST_CASE("replication: G1b a newer generation's message is not written into the client World and is counted [wg-g1b]") {
    Gate gate;
    gate.Frames(20);
    const N::NetReplicaState before = gate.Replica();
    const GameState state = StateOf(gate.ClientWorld());
    // A structure update of the next server World, under this client World's epoch: one Position for an entity the
    // client has not got (as ReplicationTests' S4 case writes it).
    std::vector<std::byte> body;
    N::NetWriter writer(body);
    writer.Value(std::uint8_t{1});
    writer.Value(gate.ServerService().Generation() + 1);
    writer.Value(gate.Ledger().epoch);
    writer.Value(std::uint32_t{100});
    writer.Value(std::uint32_t{1});
    writer.Value(K::EntityId{777'777});
    writer.Value(std::uint8_t{0});
    writer.Value(std::uint8_t{0});
    writer.Value(std::uint8_t{1});
    writer.Value(std::uint16_t{0});
    writer.Value(std::uint32_t{8});
    writer.Value(std::int32_t{1});
    writer.Value(std::int32_t{2});
    REQUIRE(gate.ServerService().Server()->Find(gate.ConnectionId())->Send(N::kStructureChannel, body).has_value());
    gate.Frames(3);
    const N::NetReplicaState& after = gate.Replica();
    CHECK_MESSAGE(after.generation == before.generation, "[wg-g1b-generation] the client World still mirrors its server World");
    CHECK_MESSAGE(DropOf(after.drops, N::ReplicaDrop::MissingTarget) == DropOf(before.drops, N::ReplicaDrop::MissingTarget),
                  "[wg-g1b-not-applied] the update was not applied");
    CHECK_MESSAGE(after.structuresApplied == before.structuresApplied, "[wg-g1b-not-applied] no structure update was applied");
    CHECK_MESSAGE(StateOf(gate.ClientWorld()) == state, "[wg-g1b-kept] the World is as it was");
    CHECK_MESSAGE(DropOf(after.drops, N::ReplicaDrop::NewerGeneration) == DropOf(before.drops, N::ReplicaDrop::NewerGeneration) + 1,
                  "[wg-g1b-counted] it is counted NewerGeneration");
}

TEST_CASE("replication: G2 a new client World takes its generation only from a message of its own epoch [wg-g2]") {
    // Both ways slow: the new client World's queue still holds the first server World's messages of the old epoch
    // when the second server World's arrive.
    N::MemoryLinkSettings slow;
    slow.aToB.fixedDelaySteps = 3;
    slow.bToA.fixedDelaySteps = 3;
    Gate gate(slow);
    gate.Frames(30);
    gate.ReplaceServer();
    gate.ServerFrame();
    gate.ReplaceClient();
    gate.ClientFrame();
    gate.Frames(40);
    CHECK_MESSAGE(gate.Client().notices.empty(), "[wg-g2-no-notice] the new client World is told of no replacement");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(gate.ServerService().Generation()),
                  "[wg-g2-generation] it mirrors the current server World");
    CHECK(StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld()));
}

TEST_CASE("replication: G2b a client World made before the server's replacement asks again and gets the new one [wg-g2b]") {
    N::MemoryLinkSettings slow;
    slow.aToB.fixedDelaySteps = 3;
    slow.bToA.fixedDelaySteps = 3;
    Gate gate(slow);
    gate.Frames(30);
    // The client World is replaced first: its resync asks for the first server World, which is replaced before the
    // resync arrives.
    gate.ReplaceClient();
    gate.ClientFrame();
    gate.ReplaceServer();
    gate.Frames(40);
    CHECK_MESSAGE(gate.Replica().resyncsSent == 2, "[wg-g2b-asked-again] the second resync asks for the new server World");
    CHECK_MESSAGE(gate.Replica().askedGeneration == std::optional<std::uint32_t>(2), "[wg-g2b-asked-again] for generation 2");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wg-g2b-generation] it mirrors generation 2");
    CHECK_MESSAGE(!gate.Withholds(), "[wg-g2b-resumed] the server sends to it");
    CHECK(StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld()));
}

TEST_CASE("replication: G3 a client World's messages carry the generation it mirrors [wg-g3]") {
    Gate gate({}, 1000);
    gate.Frames(30);
    REQUIRE(gate.Server().pings > 0);
    gate.ReplaceServer();
    const std::uint64_t staleBefore = gate.Ledger().drops[static_cast<std::size_t>(N::ReplicaDrop::StaleGeneration)];
    gate.Frames(20);
    CHECK_MESSAGE(gate.Server().pings == 0, "[wg-g3-old-world] the new server World takes none of the old client World's Pings");
    CHECK_MESSAGE(DropOf(gate.Ledger().drops, N::ReplicaDrop::StaleGeneration) > staleBefore,
                  "[wg-g3-counted] they are dropped as another server World's");
    // A new client World on the same connection: what it writes from its first frame is taken (it waits in the client
    // World until that World mirrors the server World, then goes with its generation).
    gate.ReplaceClient();
    const std::uint32_t firstFrame = gate.Client().written;
    REQUIRE(firstFrame == 0);
    gate.Frames(30);
    // It stops writing; the last ones still on the way arrive.
    ClientSide stopped = gate.Client();
    stopped.pings = stopped.written;
    gate.ClientWorld().SetResource(stopped);
    gate.Frames(10);
    const std::uint32_t written = gate.Client().written;
    REQUIRE(written > 0);
    CHECK_MESSAGE(gate.Server().pings == written, "[wg-g3-new-world] every Ping of the new client World is taken");
}

TEST_CASE("replication: G4 the server's messages for a client World of an earlier server World are not sent [wg-g4]") {
    Gate gate;
    gate.Frames(30);
    const std::uint64_t messagesBefore = gate.ClientWorld().Resource<ClientLog>()->messages;
    const std::uint64_t newerBefore = DropOf(gate.Replica().drops, N::ReplicaDrop::NewerGeneration);
    // The new server World announces its doors at its tick 1 and 25 (AnnounceDoors).
    gate.ReplaceServer();
    gate.Frames(10);
    CHECK_MESSAGE(gate.Ledger().serverMessagesSent == 0, "[wg-g4-not-sent] the new World sends the withheld Peer none");
    CHECK_MESSAGE(DropOf(gate.Replica().drops, N::ReplicaDrop::NewerGeneration) == newerBefore,
                  "[wg-g4-not-sent] nothing of the new World came to be dropped");
    const std::uint64_t withheld = gate.Ledger().serverMessagesWithheld;
    CHECK_MESSAGE(withheld > 0, "[wg-g4-counted] the new World's messages for the withheld Peer are counted");
    CHECK_MESSAGE(gate.ClientWorld().Resource<ClientLog>()->messages == messagesBefore, "[wg-g4-not-sent] none reached the old client World");
    gate.ReplaceClient();
    gate.Frames(30);
    CHECK_MESSAGE(gate.Ledger().serverMessagesWithheld == withheld, "[wg-g4-resumed] none counted once the client World asked");
    CHECK_MESSAGE(gate.ClientWorld().Resource<ClientLog>()->messages > 0, "[wg-g4-resumed] the later ones reach the new client World");
}

namespace {

// One run of G5: per frame from the server's replacement on, whether the server withholds this World from the Peer, the value parts sent to it
// and received by the client, and the counts at the end.
struct GateTrace {
    std::vector<std::tuple<bool, std::uint64_t, std::uint64_t>> frames;
    std::uint64_t resyncs = 0;
    std::array<std::uint64_t, N::kReplicaDropCount> clientDrops{};
    std::array<std::uint64_t, N::kReplicaDropCount> serverDrops{};
    bool equal = false;
    friend bool operator==(const GateTrace&, const GateTrace&) = default;
};

GateTrace RunReplacement() {
    N::MemoryLinkSettings slow;
    slow.aToB.fixedDelaySteps = 2;
    slow.bToA.fixedDelaySteps = 2;
    Gate gate(slow);
    GateTrace trace;
    gate.Frames(30);
    gate.ReplaceServer();
    for (int frame = 0; frame < 60; ++frame) {
        if (frame == 8) gate.ReplaceClient();
        gate.Frames(1);
        const N::PeerLedger ledger = gate.Ledger();
        const std::uint64_t received = frame >= 8 ? gate.Replica().valuePartsReceived : 0;
        trace.frames.emplace_back(gate.Withholds(), ledger.valuePartsSent, received);
    }
    trace.resyncs = gate.Replica().resyncsSent;
    trace.clientDrops = gate.Replica().drops;
    trace.serverDrops = gate.Ledger().drops;
    trace.equal = StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld());
    return trace;
}

} // namespace

TEST_CASE("replication: G5 a replaced server World sends a client World values only after its resync, the same in two runs [wg-g5]") {
    const GateTrace first = RunReplacement();
    const GateTrace second = RunReplacement();
    CHECK_MESSAGE(first == second, "[wg-g5-same] the same inputs give the same frames and counts");
    CHECK(first.equal);
    bool resumed = false;
    for (std::size_t frame = 0; frame < first.frames.size(); ++frame) {
        const auto& [withholds, sent, received] = first.frames[frame];
        CAPTURE(frame);
        if (withholds) {
            CHECK_MESSAGE(!resumed, "[wg-g5-once] withheld only until the resync");
            CHECK_MESSAGE(sent == 0, "[wg-g5-nothing-sent] nothing is sent while withheld");
            CHECK_MESSAGE(received == 0, "[wg-g5-nothing-received] the new client World receives nothing before its resync");
        } else {
            resumed = true;
        }
    }
    CHECK_MESSAGE(resumed, "[wg-g5-resumed] the resync ends the pause");
}

TEST_CASE("replication: G6 a message of the client World's own server World that arrives late is still handed out [wg-g6]") {
    Gate gate;
    gate.Frames(30);
    gate.ReplaceServer();
    gate.Frames(10);
    REQUIRE(gate.Client().notices == std::vector<std::uint32_t>{2});
    const std::uint64_t messagesBefore = gate.ClientWorld().Resource<ClientLog>()->messages;
    // A DoorOpened of the first server World (generation 1, the client World's epoch), needing no structure, arriving
    // after the client knows of the second.
    const std::optional<std::size_t> channel = gate.ServerService().ChannelIndex(kTestChannel);
    REQUIRE(channel.has_value());
    std::vector<std::byte> body;
    N::NetWriter writer(body);
    writer.Value(std::uint8_t{3});
    writer.Value(std::uint32_t{1});
    writer.Value(gate.Replica().epoch);
    writer.Value(std::uint16_t{0});
    writer.Value(std::uint32_t{0});
    std::vector<std::byte> door;
    N::NetWriter doorWriter(door);
    DoorOpenedCodec().encode(doorWriter, DoorOpened{1, 1});
    writer.Value(static_cast<std::uint32_t>(door.size()));
    writer.Bytes(door);
    REQUIRE(gate.ServerService().Server()->Find(gate.ConnectionId())->Send(*channel, body).has_value());
    gate.Frames(3);
    CHECK_MESSAGE(gate.ClientWorld().Resource<ClientLog>()->messages == messagesBefore + 1,
                  "[wg-g6-handed-out] the first server World's message reaches the client World of that World");
}

TEST_CASE("replication: G7 a server World replaced twice is told once each, in order [wg-g7]") {
    Gate gate;
    gate.Frames(30);
    gate.ReplaceServer();
    gate.Frames(10);
    gate.ReplaceServer();
    gate.Frames(10);
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>({2, 3}), "[wg-g7-told-once] told of 2, then of 3, once each");
    CHECK(gate.Replica().generation == std::optional<std::uint32_t>(1));
}

TEST_CASE("replication: G7b a resync for a server World replaced before it is read does not end the pause [wg-g7-resync]") {
    // The client's messages reach the server at once; the server's take five steps.
    N::MemoryLinkSettings link;
    link.aToB.fixedDelaySteps = 5;
    Gate gate(link);
    gate.Frames(30);
    gate.ReplaceServer();
    for (int i = 0; i < 20 && gate.Client().notices.empty(); ++i) gate.Frames(1);
    REQUIRE(gate.Client().notices == std::vector<std::uint32_t>{2});
    // The new client World asks for generation 2; the server is at 3 when the resync arrives.
    gate.ReplaceClient();
    gate.ReplaceServer();
    bool resumedEarly = false;
    for (int i = 0; i < 40; ++i) {
        gate.Frames(1);
        if (gate.Replica().askedGeneration == std::optional<std::uint32_t>(2) && !gate.Withholds()) resumedEarly = true;
    }
    CHECK_MESSAGE(!resumedEarly, "[wg-g7-older-resync] a resync for generation 2 does not resume the third server World");
    CHECK_MESSAGE(gate.Replica().askedGeneration == std::optional<std::uint32_t>(3), "[wg-g7-asked-again] the client asked for 3");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(3), "[wg-g7-generation] it mirrors generation 3");
    CHECK(StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld()));
}

TEST_CASE("replication: G8 a later server World takes a client World's messages under the epoch its connection resynced with [wg-g8]") {
    // The server's datagrams take six steps to the client, the client's none to the server; the second server World's
    // datagrams are lost, so the client hears of the third one first.
    N::MemoryLinkSettings link;
    link.aToB.fixedDelaySteps = 6;
    Gate gate(link, 1000, GameRules{15, true}, [](const std::span<const std::byte> datagram) {
        const auto summary = N::Connection::Inspect(datagram);
        return summary && summary->header.worldGeneration == 2;
    });
    gate.Frames(40);
    REQUIRE(gate.Server().pings > 0);
    // A new client World: its resync asks for the first server World and reaches the server at its next frame.
    gate.ReplaceClient();
    gate.ClientFrame();
    // The second server World reads it (withheld: it asks for an earlier World) and keeps its epoch on the connection.
    gate.ReplaceServer();
    gate.ServerFrame();
    REQUIRE(gate.Withholds());
    REQUIRE(gate.Ledger().epoch == gate.Replica().epoch);
    // A third one: its ledger starts with the connection's epoch. The client's next Pings and its resync carry
    // generation 3.
    gate.ReplaceServer();
    gate.ServerFrame();
    gate.ClientFrame();
    std::size_t waited = 0;
    for (int i = 0; i < 40; ++i) {
        gate.Frames(1);
        std::size_t now = 0;
        for (const auto& [peer, kept] : gate.ServerWorld().Resource<N::NetInbox>()->early) now += kept.size();
        waited = std::max(waited, now);
    }
    REQUIRE_MESSAGE(gate.Replica().resyncsSent == 2, "the client World asked again once, for generation 3");
    REQUIRE(gate.Replica().askedGeneration == std::optional<std::uint32_t>(3));
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(3));
    REQUIRE(gate.Server().pings > 0);
    CHECK_MESSAGE(waited == 0, "[wg-g8-not-held] its Pings are taken at once, not held for its resync");
}

TEST_CASE("replication: G9 a client World that asked for a newer server World is not bound by a resent message of an older one [wg-g9]") {
    // Every data datagram of the first server World is lost, so its structure for the client is resent after the
    // server World was replaced: an older generation's message in a datagram stamped with the newer one.
    Gate gate({}, 0, GameRules{15, true}, [](const std::span<const std::byte> datagram) {
        const auto summary = N::Connection::Inspect(datagram);
        return summary && summary->header.kind == N::PacketKind::Data && summary->header.worldGeneration == 1;
    });
    gate.Frames(10);
    REQUIRE_FALSE(gate.Replica().generation.has_value());
    gate.ReplaceServer();
    gate.Frames(40);
    const N::NetReplicaState& replica = gate.Replica();
    REQUIRE(replica.askedGeneration == std::optional<std::uint32_t>(2));
    CHECK_MESSAGE(replica.generation == std::optional<std::uint32_t>(2), "[wg-g9-generation] it mirrors the generation it asked for");
    CHECK_MESSAGE(DropOf(replica.drops, N::ReplicaDrop::StaleGeneration) > 0, "[wg-g9-counted] the older one's messages are dropped and counted");
    CHECK_MESSAGE(gate.Client().notices.empty(), "[wg-g9-no-notice] it is told of no replacement");
    CHECK(StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld()));
}

TEST_CASE("replication: G9b a new client World whose answer from the older server World is resent after the replacement [wg-g9b]") {
    // The first server World reads the new client World's resync; its answer is lost and resent after the server
    // World was replaced, stamped with the newer generation.
    auto dropping = std::make_shared<bool>(false);
    Gate gate({}, 0, GameRules{15, true}, [dropping](const std::span<const std::byte> datagram) {
        const auto summary = N::Connection::Inspect(datagram);
        return *dropping && summary && summary->header.kind == N::PacketKind::Data && summary->header.worldGeneration == 1;
    });
    gate.Frames(30);
    *dropping = true;
    gate.ReplaceClient();
    gate.Frames(3);
    REQUIRE_FALSE(gate.Replica().generation.has_value());
    gate.ReplaceServer();
    gate.Frames(40);
    const N::NetReplicaState& replica = gate.Replica();
    CHECK_MESSAGE(replica.generation == std::optional<std::uint32_t>(2), "[wg-g9b-generation] it mirrors the generation it asked for");
    CHECK_MESSAGE(gate.Client().notices.empty(), "[wg-g9b-no-notice] it is told of no replacement");
    CHECK(StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld()));
}

TEST_CASE("replication: G10 a connection whose first accept is lost while the server World is replaced is sent the new one [wg-g10]") {
    // The server's first Accepted (made under generation 1) is lost; the server World is replaced before the client asks
    // again, and the Accepted sent again is made under generation 2.
    auto lost = std::make_shared<int>(0);
    Gate gate({}, 0, GameRules{15, true}, [lost](const std::span<const std::byte> datagram) {
        const auto header = N::DecodePacketHeader(datagram);
        if (*lost > 0 || !header || header->kind != N::PacketKind::Accepted) return false;
        ++*lost;
        return true;
    });
    for (int i = 0; i < 60 && *lost == 0; ++i) gate.Frames(1);
    REQUIRE(*lost == 1);
    REQUIRE(gate.ServerService().Generation() == 1);
    gate.ReplaceServer();
    gate.Frames(60);
    const N::ClientSession* session = gate.clientProduct->Buffer().Find<N::NetService>()->Client();
    REQUIRE((session != nullptr && session->Accepted().has_value()));
    CHECK_MESSAGE(!gate.Withholds(), "[wg-g10-sent] the server sends its World to the client");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wg-g10-generation] the client World mirrors generation 2");
    CHECK(StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld()));
}

TEST_CASE("replication: G11 a client World's messages written before it mirrors a server World all reach the one it mirrors [wg-g11]") {
    // The client World is replaced after the server's first replacement and the server World is replaced again at
    // once: the new client World writes its Pings before it knows which server World it mirrors.
    N::MemoryLinkSettings link;
    link.aToB.fixedDelaySteps = 5;
    Gate gate(link, 1000);
    gate.Frames(30);
    gate.ReplaceServer();
    for (int i = 0; i < 20 && gate.Client().notices.empty(); ++i) gate.Frames(1);
    REQUIRE(gate.Client().notices == std::vector<std::uint32_t>{2});
    gate.ReplaceClient();
    gate.ReplaceServer();
    gate.Frames(30);
    ClientSide stopped = gate.Client();
    stopped.pings = stopped.written;
    gate.ClientWorld().SetResource(stopped);
    gate.Frames(15);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(3));
    REQUIRE(gate.Client().written > 0);
    CHECK_MESSAGE(gate.Server().pings == gate.Client().written, "[wg-g11-all-taken] every Ping of the World that mirrors 3 is taken by 3");
    CHECK_MESSAGE(DropOf(gate.Ledger().drops, N::ReplicaDrop::StaleGeneration) == 0, "[wg-g11-none-stale] none dropped as of an older World");
}

TEST_CASE("replication: G12 the server messages kept until a client World asks are counted when it asks for an earlier server World [wg-g12]") {
    // The client's datagrams wait 20 steps: the server World is replaced before the client World's first resync (for
    // the first server World) arrives. The new World's messages for the Peer wait for it to ask, then are counted.
    N::MemoryLinkSettings link;
    link.bToA.fixedDelaySteps = 20;
    Gate gate(link);
    for (int i = 0; i < 200 && PeersOf(gate.ServerWorld()).empty(); ++i) gate.Frames(1);
    REQUIRE(!PeersOf(gate.ServerWorld()).empty());
    gate.ReplaceServer();
    for (int i = 0; i < 40 && gate.Ledger().heldUntilAsked.empty() && gate.Ledger().serverMessagesSent == 0; ++i) gate.Frames(1);
    CHECK_MESSAGE((gate.Ledger().valuePartsSent == 0 && gate.Ledger().serverMessagesSent == 0),
                  "[wg-g12-not-sent] nothing of the new World goes to the Peer before its client World asks");
    REQUIRE(!gate.Ledger().heldUntilAsked.empty());
    REQUIRE(!gate.ServerService().Server()->AskedGenerationOf(gate.ConnectionId()).has_value());
    std::size_t kept = 0;
    for (int i = 0; i < 60 && !gate.Ledger().heldUntilAsked.empty(); ++i) {
        kept = gate.Ledger().heldUntilAsked.size();
        gate.Frames(1);
    }
    REQUIRE(gate.ServerService().Server()->AskedGenerationOf(gate.ConnectionId()) == std::optional<std::uint32_t>(1));
    CHECK_MESSAGE(gate.Ledger().serverMessagesWithheld == kept, "[wg-g12-counted] the kept ones are counted once the client World asked for the earlier World");
    gate.Frames(120);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wg-g12-bound] the client World asks again and mirrors the new World");
    CHECK(StateOf(gate.ClientWorld()) == StateOf(gate.ServerWorld()));
}

TEST_CASE("replication: G14 the server messages kept until a client World asks go first and in order [wg-g14]") {
    // The client's datagrams wait 20 steps: the server writes a numbered message a frame while the Peer has not asked,
    // and after.
    N::MemoryLinkSettings link;
    link.bToA.fixedDelaySteps = 20;
    Gate gate(link);
    for (int i = 0; i < 200 && PeersOf(gate.ServerWorld()).empty(); ++i) gate.Frames(1);
    REQUIRE(!PeersOf(gate.ServerWorld()).empty());
    ServerSide numbering = gate.Server();
    numbering.numbering = true;
    gate.ServerWorld().SetResource(numbering);
    for (int i = 0; i < 60 && !gate.ServerService().Server()->AskedGenerationOf(gate.ConnectionId()); ++i) gate.Frames(1);
    REQUIRE(gate.ServerService().Server()->AskedGenerationOf(gate.ConnectionId()).has_value());
    REQUIRE(gate.Server().numbered >= 2);
    gate.Frames(10);
    ServerSide stopped = gate.Server();
    stopped.numbering = false;
    gate.ServerWorld().SetResource(stopped);
    gate.Frames(60);
    std::vector<K::EntityId> expected;
    for (std::uint32_t n = 1; n <= gate.Server().numbered; ++n) expected.push_back(kNumbered + n);
    CHECK_MESSAGE(gate.Client().numbered == expected, "[wg-g14-order] every one is handed out, in the order written");
}

TEST_CASE("replication: G15 a client World's messages that wait for a server World are counted unsent when its connection ends [wg-g15]") {
    // The server's datagrams wait 40 steps: the client World writes its Pings before it mirrors the server World, then
    // its connection is closed.
    N::MemoryLinkSettings link;
    link.aToB.fixedDelaySteps = 40;
    Gate gate(link, 1000);
    for (int i = 0; i < 200 && gate.Client().written < 5; ++i) gate.Frames(1);
    REQUIRE(gate.Client().written >= 5);
    REQUIRE(!gate.Replica().generation.has_value());
    REQUIRE(!gate.Replica().waitingClientMessages.empty());
    gate.clientProduct->Buffer().Find<N::NetService>()->Close();
    gate.Frames(3);
    CHECK_MESSAGE(gate.Replica().waitingClientMessages.empty(), "[wg-g15-unsent] none waits once the connection ended");
    CHECK_MESSAGE(gate.Replica().clientMessagesSent == 0, "[wg-g15-unsent] none was sent");
    CHECK_MESSAGE(gate.Replica().clientMessagesUnsent == gate.Client().written, "[wg-g15-unsent] each one written is counted unsent");
}
