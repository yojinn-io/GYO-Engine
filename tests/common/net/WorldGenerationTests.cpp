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

// A connection-scoped server message (revision 2, 2.3): the server World writes one to each Peer it makes.
struct Where {
    K::EntityId peer = 0;
    std::uint32_t value = 0;
};
inline void HashValue(K::Hasher& h, const Where& v) {
    HashValue(h, v.peer);
    HashValue(h, v.value);
}
N::Codec<Where> WhereCodec() {
    return {[](N::NetWriter& w, const Where& v) { w.Value(v.value); }, [](N::NetReader& r, Where& v) { return r.Value(v.value); }, 1};
}
// A second connection-scoped server message, never written: the two ends may register it before or after Where.
struct Alarm {
    std::uint32_t value = 0;
};
inline void HashValue(K::Hasher& h, const Alarm& v) { HashValue(h, v.value); }
N::Codec<Alarm> AlarmCodec() {
    return {[](N::NetWriter& w, const Alarm& v) { w.Value(v.value); }, [](N::NetReader& r, Alarm& v) { return r.Value(v.value); }, 1};
}
// A server message a World registered "differently" has before Where: that World's own registration indices move on.
struct Shout {
    std::uint32_t value = 0;
};
inline void HashValue(K::Hasher& h, const Shout& v) { HashValue(h, v.value); }
N::Codec<Shout> ShoutCodec() {
    return {[](N::NetWriter& w, const Shout& v) { w.Value(v.value); }, [](N::NetReader& r, Shout& v) { return r.Value(v.value); }, 1};
}
// A client message only a client World registered "differently" sends: a registration the other end lacks.
struct Pong {
    std::uint32_t value = 0;
};
inline void HashValue(K::Hasher& h, const Pong& v) { HashValue(h, v.value); }
N::Codec<Pong> PongCodec() {
    return {[](N::NetWriter& w, const Pong& v) { w.Value(v.value); }, [](N::NetReader& r, Pong& v) { return r.Value(v.value); }, 1};
}
// Set in a new World by a replacement's prepare: a System of Main/Last fails, so a beforeSwap that runs Main fails
// after Main's First ran.
struct FailInMain {
    static constexpr bool kInSummary = false;
    bool on = false;
};

// At a client: the notices of replaced server Worlds, and the Pings written (one a frame while pings is above 0).
struct ClientSide {
    static constexpr bool kInSummary = false;
    std::vector<std::uint32_t> notices;
    std::uint32_t pings = 0;
    std::uint32_t written = 0;
    // The numbered DoorOpened (door from kNumbered on) in the order they were handed out.
    std::vector<K::EntityId> numbered;
    // The greetings handed out (a DoorOpened of door kGreeting).
    std::uint32_t greetings = 0;
    // The refusals of server Worlds (ServerWorldRefused), and the Where handed out: (generation, value).
    std::vector<N::ServerWorldRefused> refusals;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> wheres;
    // Set by a test (NetJoin::Manual): the generation WriteJoin asks for next frame (0: none).
    std::uint32_t join = 0;
};
// At the server: the Pings that reached this World.
struct ServerSide {
    static constexpr bool kInSummary = false;
    std::uint64_t pings = 0;
    // While numbering, the server writes a DoorOpened a frame, door kNumbered + 1, + 2, ...
    bool numbering = false;
    std::uint32_t numbered = 0;
    // The PeerReady read; when greeting, each answered with a greeting.
    std::uint32_t readies = 0;
    bool greeting = false;
    // The epochs of the PeerReady read, in order.
    std::vector<std::uint32_t> readyEpochs;
    // When set, a Where of this value goes to each Peer made (PeerConnected), kWhereAfter frames later: in another
    // datagram than the ServerWorld the Peer's connection is told when it is made, so a test can lose one of the two.
    std::uint32_t where = 0;
    std::vector<std::pair<K::EntityId, int>> whereDue;
    // When set, a Where of this value to every Peer each frame (no recipient named).
    std::uint32_t whereEach = 0;
};
constexpr int kWhereAfter = 3;
constexpr K::EntityId kNumbered = 1'000'000;
constexpr K::EntityId kGreeting = 500'000;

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
        if (message->door == kGreeting) ++side->greetings;
    }
    return {};
}
K::SystemResult Greet(K::MessageReader<N::PeerReady> ready, K::ResMut<ServerSide> side, K::MessageWriter<DoorOpened> opened) {
    for (const N::PeerReady* peer : ready.Read()) {
        ++side->readies;
        side->readyEpochs.push_back(peer->epoch);
        if (side.Read().greeting) opened.Send(DoorOpened{kGreeting, 1});
    }
    return {};
}
K::SystemResult KeepRefusals(K::MessageReader<N::ServerWorldRefused> refused, K::ResMut<ClientSide> side) {
    for (const N::ServerWorldRefused* refusal : refused.Read()) side->refusals.push_back(*refusal);
    return {};
}
K::SystemResult KeepWheres(K::MessageReader<N::FromServerWorld<Where>> wheres, K::ResMut<ClientSide> side) {
    for (const N::FromServerWorld<Where>* where : wheres.Read()) side->wheres.emplace_back(where->generation, where->message.value);
    return {};
}
K::SystemResult WriteJoin(K::ResMut<ClientSide> side, K::MessageWriter<N::JoinServerWorld> join) {
    if (side->join != 0) join.Send(N::JoinServerWorld{side->join});
    side->join = 0;
    return {};
}
K::SystemResult SendWhere(K::MessageReader<N::PeerConnected> connected, K::ResMut<ServerSide> side, K::MessageWriter<Where> where) {
    if (side.Read().whereEach != 0) where.Send(Where{0, side.Read().whereEach});
    if (side.Read().where == 0) return {};
    ServerSide& state = side.Get();
    for (const N::PeerConnected* peer : connected.Read()) state.whereDue.emplace_back(peer->peer, kWhereAfter);
    for (auto it = state.whereDue.begin(); it != state.whereDue.end();) {
        if (--it->second > 0) {
            ++it;
            continue;
        }
        where.Send(Where{it->first, state.where});
        it = state.whereDue.erase(it);
    }
    return {};
}
K::SystemResult FailWhenSet(K::Res<FailInMain> fail) {
    if (fail->on) return GYO::Engine::Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "the replacement fails here"));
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
// a client World's only). different: the World registers one client message more (its registration hash differs).
void RegisterGateGame(O::WorldSetup& s, const GameRules rules, const std::uint32_t pings, const bool client, const bool greeting = false,
                      const bool different = false, const std::uint32_t where = 0) {
    RegisterGame(s, rules);
    auto& r = s.Registrar();
    r.Message<Ping>({.name = "Ping"});
    r.Resource<ClientSide>({.name = "ClientSide"});
    r.Resource<ServerSide>({.name = "ServerSide"});
    r.Resource<FailInMain>({.name = "FailInMain"});
    N::NetEntry net(s);
    if (different) {
        r.Message<Shout>({.name = "Shout"});
        net.ServerMessage<Shout>("Shout", std::string(kTestChannel), ShoutCodec());
    }
    net.ClientMessage<Ping>("Ping", std::string(kTestChannel), PingCodec());
    if (different) {
        r.Message<Pong>({.name = "Pong"});
        net.ClientMessage<Pong>("Pong", std::string(kTestChannel), PongCodec());
    }
    K::SystemOptions fail;
    fail.name = "FailWhenSet";
    K::Mount last;
    last.schedule = "Main";
    last.stage = "Last";
    fail.mounts.push_back(std::move(last));
    r.AddSystem<&FailWhenSet>(std::move(fail));
    r.AddSystem<&SendWhere>(MainUpdate("SendWhere", true));
    if (client) r.AddSystem<&KeepNotices>(MainUpdate("KeepNotices", false));
    if (client) r.AddSystem<&KeepRefusals>(MainUpdate("KeepRefusals", false));
    if (client) r.AddSystem<&KeepWheres>(MainUpdate("KeepWheres", false));
    if (client) r.AddSystem<&WriteJoin>(MainUpdate("WriteJoin", false));
    if (client) r.AddSystem<&KeepNumbered>(MainUpdate("KeepNumbered", false));
    r.AddSystem<&NumberDoors>(MainUpdate("NumberDoors", true));
    r.AddSystem<&Greet>(MainUpdate("Greet", true));
    r.AddSystem<&WritePings>(MainUpdate("WritePings", false));
    r.AddSystem<&TakePings>(MainUpdate("TakePings", true));
    s.Prepare([pings, greeting, where](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        ClientSide side;
        side.pings = pings;
        world.SetResource(side);
        ServerSide server;
        server.greeting = greeting;
        server.where = where;
        world.SetResource(server);
        world.SetResource(FailInMain{});
        return {};
    });
}

// A replacement's prepare that makes the new World's Main fail (FailInMain).
O::ReplaceRequest FailingInMain() {
    O::ReplaceRequest request;
    request.extra = [](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(FailInMain{true});
        return {};
    };
    request.beforeSwap = {"Main"};
    return request;
}

// What a Gate is made with besides the link: the client World's join, and whether each end's next World registers
// differently (read each time a World is built).
struct GateOptions {
    N::NetJoin clientJoin = N::NetJoin::Automatic;
    std::shared_ptr<bool> clientDifferent = std::make_shared<bool>(false);
    std::shared_ptr<bool> serverDifferent = std::make_shared<bool>(false);
    // The Where each server World writes to each Peer it makes (0: none).
    std::uint32_t where = 0;
    // The server's messages per channel not yet acknowledged (0: the default).
    std::size_t serverSendQueue = 0;
    // Alarm is registered too: before Where at the server, after it at the client.
    bool alarmInOtherOrders = false;
};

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
                  std::function<bool(std::span<const std::byte>)> dropToClient = {}, const bool greeting = false,
                  const GateOptions& options = {})
        : links(N::MemoryLink::Pair(link)), server(GameEnd(N::NetRole::Server, rules)), client(GameEnd(N::NetRole::Client, rules)) {
        server.build = [rules, greeting, different = options.serverDifferent, where = options.where](O::WorldSetup& s) {
            RegisterGateGame(s, rules, 0, false, greeting, *different, where);
        };
        client.build = [rules, pings, different = options.clientDifferent](O::WorldSetup& s) {
            RegisterGateGame(s, rules, pings, true, false, *different);
        };
        client.role->join = options.clientJoin;
        if (dropToClient) {
            server.net.link = std::make_shared<FilterLink>(links.first, std::move(dropToClient));
        } else {
            server.net.link = std::make_shared<N::MemoryLink>(links.first);
        }
        // Where is the connection's: registered once in each Product, not in the Worlds (revision 2, 2.3).
        for (N::NetProductOptions* net : {&server.net, &client.net}) {
            const bool alarmFirst = options.alarmInOtherOrders && net == &server.net;
            const bool alarmAfter = options.alarmInOtherOrders && net == &client.net;
            if (alarmFirst) N::AddConnectionMessage<Alarm>(*net, "Alarm", std::string(kTestChannel), AlarmCodec());
            N::AddConnectionMessage<Where>(*net, "Where", std::string(kTestChannel), WhereCodec(), [](const Where& w) {
                return w.peer == 0 ? std::nullopt : std::optional<K::EntityId>(w.peer);
            });
            if (alarmAfter) N::AddConnectionMessage<Alarm>(*net, "Alarm", std::string(kTestChannel), AlarmCodec());
        }
        server.net.clock = clock.Reader();
        server.net.seed = 11;
        if (options.serverSendQueue != 0) server.net.session.transport.sendQueueCapacity = options.serverSendQueue;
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
    // A replacement whose beforeSwap runs Main and then fails: the old World stays.
    void FailServerReplacement() { REQUIRE_FALSE(static_cast<bool>(serverProduct->ReplaceWorld("Net", FailingInMain()))); }
    void FailClientReplacement() { REQUIRE_FALSE(static_cast<bool>(clientProduct->ReplaceWorld("Net", FailingInMain()))); }
    N::NetService& ClientService() { return *clientProduct->Buffer().Find<N::NetService>(); }
    std::size_t PeersOnServer() {
        std::size_t count = 0;
        for (const K::EntityId id : ServerWorld().Entities()) count += ServerWorld().Get<N::Peer>(id) != nullptr ? 1 : 0;
        return count;
    }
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
    // The rules run to tick 40: the new server World still writes messages once the new client World has asked.
    Gate gate({}, 0, GameRules{40, true});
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
    // A message written before the server reads the new client World's resync is not for it (Q3 = A).
    for (int i = 0; i < 60 && gate.Withholds(); ++i) gate.Frames(1);
    REQUIRE_FALSE(gate.Withholds());
    const std::uint64_t withheldAtAsk = gate.Ledger().serverMessagesWithheld;
    gate.Frames(30);
    CHECK_MESSAGE(gate.Ledger().serverMessagesWithheld == withheldAtAsk, "[wg-g4-resumed] none counted once the client World asked");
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
    REQUIRE(gate.ServerService().Server()->EpochOf(gate.ConnectionId()) == gate.Replica().epoch);
    // A third one: its ledger starts with the connection's epoch. The client's next Pings and its resync carry
    // generation 3.
    gate.ReplaceServer();
    gate.ServerFrame();
    gate.ClientFrame();
    gate.Frames(40);
    REQUIRE_MESSAGE(gate.Replica().resyncsSent == 2, "the client World asked again once, for generation 3");
    REQUIRE(gate.Replica().askedGeneration == std::optional<std::uint32_t>(3));
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(3));
    REQUIRE(gate.Server().pings > 0);
    CHECK_MESSAGE(DropOf(gate.Ledger().drops, N::ReplicaDrop::StaleEpoch) == 0, "[wg-g8-not-held] its Pings are taken under that epoch, none dropped");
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
    // Revision 2: the client World never asked for the first server World (it was never told of it: its ServerWorld
    // was lost), so that World sent it nothing to resend; an older answer that does come is T9's.
    CHECK_MESSAGE(DropOf(replica.drops, N::ReplicaDrop::StaleGeneration) == 0, "[wg-g9-counted] nothing of the older one reached it");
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
    // Revision 2: it asked for the first server World and that World's answer comes on the structure channel before
    // the second one's ServerWorld (one channel, in order): it mirrors the World it asked for, and is then told of the
    // newer one (2.5: the author replaces it).
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wg-g9b-generation] it mirrors the generation it asked for");
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wg-g9b-no-notice] told once of the newer one");
    gate.ReplaceClient();
    gate.Frames(40);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wg-g9b-generation] the client World built again mirrors it");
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

TEST_CASE("replication: G12 the server messages written to a Peer before its client World asks are counted, not kept [wg-g12]") {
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
    // Every frame that ends with the Peer not having asked: nothing of this World has gone to it.
    const auto asked = [&gate] { return gate.ServerService().Server()->AskedGenerationOf(gate.ConnectionId()).has_value(); };
    int unasked = 0;
    bool sentUnasked = false;
    for (int i = 0; i < 60 && !asked(); ++i) {
        const N::PeerLedger ledger = gate.Ledger();
        sentUnasked = sentUnasked || ledger.valuePartsSent != 0 || ledger.structuresSent != 0;
        ++unasked;
        gate.Frames(1);
    }
    REQUIRE(unasked > 0);
    CHECK_MESSAGE(!sentUnasked, "[wg-g12-not-sent] no value part or structure update goes to the Peer before its client World asks");
    REQUIRE(asked());
    const std::uint64_t withheld = gate.Ledger().serverMessagesWithheld;
    REQUIRE(gate.Server().numbered >= 2);
    CHECK_MESSAGE(withheld > 0, "[wg-g12-counted] the ones written before the client World asked are counted");
    gate.Frames(10);
    ServerSide stopped = gate.Server();
    stopped.numbering = false;
    gate.ServerWorld().SetResource(stopped);
    gate.Frames(60);
    std::vector<K::EntityId> expected;
    for (std::uint64_t n = withheld + 1; n <= gate.Server().numbered; ++n) expected.push_back(kNumbered + n);
    CHECK_MESSAGE(gate.Ledger().serverMessagesWithheld == withheld, "[wg-g12-counted] none counted once it asked");
    CHECK_MESSAGE(gate.Client().numbered == expected, "[wg-g12-not-kept] only the ones written once it asked are handed out, in order");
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

TEST_CASE("replication: G16 each server World tells once that a Peer's client World asked for it; a message written then reaches it [wg-g16]") {
    Gate gate({}, 0, GameRules{15, true}, {}, true);
    gate.Frames(60);
    CHECK_MESSAGE(gate.Server().readies == 1, "[wg-g16-new] a new connection's Peer, once");
    CHECK_MESSAGE(gate.Client().greetings == 1, "[wg-g16-new] the message written then reaches its client World");
    for (int round = 0; round < 2; ++round) {
        CAPTURE(round);
        gate.ReplaceServer();
        gate.Frames(30);
        CHECK_MESSAGE(gate.Server().readies == 0, "[wg-g16-waits] not while its client World mirrors the earlier server World");
        gate.ReplaceClient();
        gate.Frames(60);
        CHECK_MESSAGE(gate.Server().readies == 1, "[wg-g16-again] once in the server World that replaced it");
        CHECK_MESSAGE(gate.Client().greetings == 1, "[wg-g16-rebuilt] the message written then reaches the Peer made again");
    }
}

// ---- Revision 2 (world-generation-gate declaration revision 2, section 4): the World transition protocol. W1 (the
// server World a connection is told of), W5 (connection-scoped server messages), the join gate, PeerReady per
// (server World, client World epoch), the facts of a World compared at its resync, and a World built aside that does
// not touch the connection until it takes its place.

namespace {

// Whether datagram is a data packet with a piece on channel (on the structure channel: W1 or a structure update).
bool Carries(const std::span<const std::byte> datagram, const std::size_t channel) {
    const auto summary = N::Connection::Inspect(datagram);
    return summary && summary->header.kind == N::PacketKind::Data && summary->piecesPerChannel.size() > channel &&
           summary->piecesPerChannel[channel] > 0;
}

// Drops the server's data datagrams with a piece on *channel while *on.
std::function<bool(std::span<const std::byte>)> DropWhile(std::shared_ptr<bool> on, std::shared_ptr<std::size_t> channel) {
    return [on = std::move(on), channel = std::move(channel)](const std::span<const std::byte> datagram) {
        return *on && Carries(datagram, *channel);
    };
}

// A Gate whose server-to-client datagrams on one channel can be held back (dropped while on, resent after).
struct Holding {
    std::shared_ptr<bool> on = std::make_shared<bool>(false);
    std::shared_ptr<std::size_t> channel = std::make_shared<std::size_t>(N::kStructureChannel);
};

std::uint32_t RefusedFor(const ClientSide& side, const std::uint32_t generation) {
    return static_cast<std::uint32_t>(std::count_if(side.refusals.begin(), side.refusals.end(),
                                                    [generation](const N::ServerWorldRefused& r) { return r.generation == generation; }));
}

bool HasWhere(const ClientSide& side, const std::uint32_t generation, const std::uint32_t value) {
    return std::find(side.wheres.begin(), side.wheres.end(), std::pair{generation, value}) != side.wheres.end();
}

} // namespace

TEST_CASE("replication: BS a server World built aside does not touch the connection: no Peer, no event taken [wt-bs-events]") {
    // Every server frame, a replacement whose beforeSwap runs Main fails first: what its World took from the connection
    // (the connection event, the client's messages) would be gone with it.
    Gate gate({}, 2);
    for (int i = 0; i < 60; ++i) {
        gate.FailServerReplacement();
        gate.ServerFrame();
        gate.ClientFrame();
    }
    CHECK_MESSAGE(gate.PeersOnServer() == 1, "[wt-bs-events] the World in its place made no Peer: " << gate.PeersOnServer());
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wt-bs-events] the client World mirrors none");
    CHECK_MESSAGE(gate.Server().pings == 2, "[wt-bs-events] the client messages reached the World in its place: " << gate.Server().pings);
}

TEST_CASE("replication: BS a connection-scoped message a server World built aside writes is not sent, counted [wt-bs-w5]") {
    Gate gate;
    gate.Frames(30);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(1));
    O::ReplaceRequest request = FailingInMain();
    request.extra = [](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(FailInMain{true});
        ServerSide server;
        server.whereEach = 9;
        world.SetResource(server);
        return {};
    };
    REQUIRE_FALSE(static_cast<bool>(gate.serverProduct->ReplaceWorld("Net", std::move(request))));
    gate.Frames(20);
    CHECK_MESSAGE(gate.ServerService().ConnectionMessagesBeforeSwap() > 0, "[wt-bs-w5] not counted");
    CHECK_MESSAGE(gate.Client().wheres.empty(), "[wt-bs-w5] sent " << gate.Client().wheres.size());
}

TEST_CASE("replication: a connection-scoped message the connection does not take (queue full) is counted on its session [wt-w5-rejected]") {
    GateOptions options;
    options.serverSendQueue = 2;
    auto drop = std::make_shared<bool>(false);
    Gate gate({}, 0, GameRules{15, true}, [drop](std::span<const std::byte>) { return *drop; }, false, options);
    gate.Frames(40);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(1));
    REQUIRE(gate.ServerService().Session(gate.ConnectionId()).connectionMessagesRejected == 0);
    *drop = true;  // unacknowledged, the third finds the queue full
    gate.ServerWorld().ResourceMut<ServerSide>()->whereEach = 9;
    gate.Frames(5);
    CHECK_MESSAGE(gate.ServerService().Session(gate.ConnectionId()).connectionMessagesRejected > 0, "[wt-w5-rejected] not counted");
}

TEST_CASE("replication: BS a server World built aside tells no client of itself [wt-bs-w1]") {
    Gate gate;
    gate.Frames(30);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(1));
    for (int i = 0; i < 30; ++i) {
        gate.FailServerReplacement();
        gate.ServerFrame();
        gate.ClientFrame();
    }
    CHECK_MESSAGE(gate.Client().notices.empty(), "[wt-bs-w1] notices " << gate.Client().notices.size());
    CHECK_MESSAGE(gate.Replica().resyncsSent == 1, "[wt-bs-w1] resyncs " << gate.Replica().resyncsSent);
}

TEST_CASE("replication: BS a client World built aside takes nothing from the connection [wt-bs-client-pop]") {
    Gate gate;
    for (int i = 0; i < 60; ++i) {
        gate.ServerFrame();
        gate.FailClientReplacement();
        gate.ClientFrame();
    }
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wt-bs-client-pop] the client World in its place mirrors none");
    CHECK_MESSAGE(gate.Replica().structuresApplied > 0, "[wt-bs-client-pop] no structure reached it");
}

TEST_CASE("replication: T1 a datagram stamped with a newer server World moves nothing before W1 [wt-t1]") {
    Holding hold;
    Gate gate({}, 0, GameRules{15, true}, DropWhile(hold.on, hold.channel));
    gate.Frames(30);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(1));
    *hold.on = true;
    gate.ReplaceServer();
    gate.Frames(20);
    CHECK_MESSAGE(gate.Client().notices.empty(), "[wt-t1] told before W1: " << gate.Client().notices.size());
    CHECK_MESSAGE(gate.Replica().resyncsSent == 1, "[wt-t1] resyncs " << gate.Replica().resyncsSent);
    *hold.on = false;
    gate.Frames(30);
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wt-t1] told once W1 arrived: " << gate.Client().notices.size());
}

TEST_CASE("replication: T2 a client World asks for no server World before W1 arrives [wt-t2]") {
    Holding hold;
    *hold.on = true;
    Gate gate({}, 0, GameRules{15, true}, DropWhile(hold.on, hold.channel));
    gate.Frames(30);
    CHECK_MESSAGE(!gate.Replica().askedGeneration.has_value(), "[wt-t2] asked before W1");
    CHECK_MESSAGE(!gate.Replica().generation.has_value(), "[wt-t2] mirrors a server World before W1");
    *hold.on = false;
    gate.Frames(30);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wt-t2] converges once W1 is resent");
}

TEST_CASE("replication: T3 a bound client World is told of each server World once, in order, the same frame too [wt-t3-bound]") {
    Holding hold;
    Gate gate({}, 0, GameRules{15, true}, DropWhile(hold.on, hold.channel));
    gate.Frames(30);
    gate.ReplaceServer();
    gate.Frames(20);
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wt-t3-bound] after the first");
    // W1{3} held back, the server replaced again: W1{3} and W1{4} are read in one frame.
    *hold.on = true;
    gate.ReplaceServer();
    gate.Frames(5);
    gate.ReplaceServer();
    gate.Frames(5);
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wt-t3-same-frame] told before W1: " << gate.Client().notices.size());
    *hold.on = false;
    gate.Frames(30);
    CHECK_MESSAGE(gate.Client().notices == (std::vector<std::uint32_t>{2, 3, 4}), "[wt-t3-same-frame] notices " << gate.Client().notices.size());
    CHECK_MESSAGE(gate.Replica().resyncsSent == 1, "[wt-t3-bound] a bound client World asks for nothing: " << gate.Replica().resyncsSent);
}

TEST_CASE("replication: T3 a client World made after two replacements asks only for the newest [wt-t3-unbound]") {
    Gate gate;
    gate.Frames(30);
    gate.ReplaceServer();
    gate.Frames(20);
    gate.ReplaceServer();
    gate.Frames(20);
    REQUIRE(gate.Client().notices == (std::vector<std::uint32_t>{2, 3}));
    gate.ReplaceClient();
    gate.Frames(40);
    CHECK_MESSAGE(gate.Replica().resyncsSent == 1, "[wt-t3-unbound] resyncs " << gate.Replica().resyncsSent);
    CHECK_MESSAGE(gate.Replica().askedGeneration == std::optional<std::uint32_t>(3), "[wt-t3-unbound] asked");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(3), "[wt-t3-unbound] mirrors");
}

TEST_CASE("replication: T3 a client World made between two W1 asks for each in turn and mirrors only the newer [wt-t3-unbound-between]") {
    Holding hold;
    Gate gate({}, 0, GameRules{15, true}, DropWhile(hold.on, hold.channel));
    gate.Frames(30);
    gate.ReplaceServer();
    gate.Frames(20);
    REQUIRE(gate.Client().notices == std::vector<std::uint32_t>{2});
    // W1{3} held back (its datagrams' headers say 3): the new client World knows only of 2.
    *hold.on = true;
    gate.ReplaceServer();
    gate.Frames(5);
    gate.ReplaceClient();
    gate.Frames(10);
    CHECK_MESSAGE(gate.Replica().askedGeneration == std::optional<std::uint32_t>(2), "[wt-t3-unbound-between] asked for "
                                                                                          << gate.Replica().askedGeneration.value_or(0));
    *hold.on = false;
    gate.Frames(40);
    CHECK_MESSAGE(gate.Replica().resyncsSent == 2, "[wt-t3-unbound-between] resyncs " << gate.Replica().resyncsSent);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(3), "[wt-t3-unbound-between] mirrors");
}

TEST_CASE("replication: T4 a client World made again in the same server World is told ready under its own epoch [wt-t4]") {
    Gate gate({}, 0, GameRules{15, true}, {}, true);
    gate.Frames(40);
    gate.ReplaceClient();
    gate.Frames(40);
    CHECK_MESSAGE(gate.Server().readyEpochs == (std::vector<std::uint32_t>{0, 1}), "[wt-t4] ready epochs " << gate.Server().readyEpochs.size());
    CHECK_MESSAGE(gate.Ledger().epoch == 1, "[wt-t4] ledger epoch " << gate.Ledger().epoch);
    CHECK_MESSAGE(gate.Client().greetings == 1, "[wt-t4] the greeting written at ready reaches the new client World");
}

TEST_CASE("replication: T5 a client World that connects just before a replacement mirrors the newer one (Automatic) [wt-t5-auto]") {
    // W1{1} held back: the server World is replaced before the new connection's client World could ask for it.
    Holding hold;
    *hold.on = true;
    Gate gate({}, 0, GameRules{15, true}, DropWhile(hold.on, hold.channel));
    gate.Frames(10);
    gate.ReplaceServer();
    gate.Frames(5);
    *hold.on = false;
    gate.Frames(40);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wt-t5-auto] mirrors");
    CHECK_MESSAGE(gate.Replica().resyncsSent == 1, "[wt-t5-auto] asked only for the newest: " << gate.Replica().resyncsSent);
}

TEST_CASE("replication: T5 a Manual client World asks only for the server World the author names [wt-t5-manual]") {
    GateOptions options;
    options.clientJoin = N::NetJoin::Manual;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    CHECK_MESSAGE(!gate.Replica().askedGeneration.has_value(), "[wt-t5-manual] asked on its own");
    CHECK_MESSAGE(!gate.Replica().generation.has_value(), "[wt-t5-manual] mirrors on its own");
    gate.ReplaceServer();
    gate.Frames(20);
    gate.ClientWorld().ResourceMut<ClientSide>()->join = 2;
    gate.Frames(30);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wt-t5-manual] mirrors the one asked for");
    CHECK_MESSAGE(gate.Replica().resyncsSent == 1, "[wt-t5-manual] resyncs " << gate.Replica().resyncsSent);
}

TEST_CASE("replication: T6 a connection made after a replacement is told of the server World it meets, W1 and W5 [wt-t6]") {
    GateOptions options;
    options.where = 7;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.ServerFrame();
    gate.ReplaceServer();
    gate.Frames(40);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wt-t6] mirrors");
    CHECK_MESSAGE(gate.Client().wheres == (std::vector<std::pair<std::uint32_t, std::uint32_t>>{{2, 7}}), "[wt-t6] wheres " << gate.Client().wheres.size());
}

TEST_CASE("replication: T13 a ServerWorld the connection does not take (queue full) is sent again [wt-t13]") {
    GateOptions options;
    options.serverSendQueue = 2;
    auto drop = std::make_shared<bool>(false);
    Gate gate({}, 0, GameRules{15, true}, [drop](std::span<const std::byte>) { return *drop; }, false, options);
    gate.Frames(40);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(1));
    *drop = true;  // the ServerWorld messages wait unacknowledged, the third finds the queue full
    for (int i = 0; i < 3; ++i) {
        gate.ReplaceServer();
        gate.Frames(2);
    }
    *drop = false;
    gate.Frames(40);
    gate.ReplaceClient();
    gate.Frames(40);
    CHECK_MESSAGE(gate.ClientService().Client()->Announced() == 4, "[wt-t13] told of " << gate.ClientService().Client()->Announced());
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(4), "[wt-t13] mirrors " << gate.Replica().generation.value_or(0));
}

TEST_CASE("replication: T5b a client World that writes JoinServerWorld sends its resync in that same frame [wt-t5-same-frame]") {
    GateOptions options;
    options.clientJoin = N::NetJoin::Manual;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    REQUIRE(!gate.Replica().askedGeneration.has_value());
    gate.ClientWorld().ResourceMut<ClientSide>()->join = 1;
    gate.ClientFrame();
    CHECK_MESSAGE(gate.Replica().resyncsSent == 1, "[wt-t5-same-frame] resyncs sent in the frame JoinServerWorld was written: " << gate.Replica().resyncsSent);
    CHECK_MESSAGE(gate.Replica().askedGeneration == std::optional<std::uint32_t>(1), "[wt-t5-same-frame] asked for 1");
    // Out with that frame's datagrams: the server reads it in its next frame.
    gate.ServerFrame();
    const auto ids = gate.ServerService().Server()->ConnectionIds();
    REQUIRE(ids.size() == 1);
    CHECK_MESSAGE(gate.ServerService().Server()->AskedGenerationOf(ids.front()) == std::optional<std::uint32_t>(1),
                  "[wt-t5-same-frame] the server read it in its next frame");
}

TEST_CASE("replication: W5 a connection-scoped message of a server World registered differently is handed out as itself [wt-w5-identity-server]") {
    GateOptions options;
    options.where = 7;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    REQUIRE(gate.Client().wheres == (std::vector<std::pair<std::uint32_t, std::uint32_t>>{{1, 7}}));
    *options.serverDifferent = true;
    gate.ReplaceServer();
    gate.Frames(30);
    CHECK_MESSAGE(gate.Client().wheres == (std::vector<std::pair<std::uint32_t, std::uint32_t>>{{1, 7}, {2, 7}}),
                  "[wt-w5-identity-server] wheres " << gate.Client().wheres.size());
    CHECK_MESSAGE(DropOf(gate.Replica().drops, N::ReplicaDrop::Malformed) == 0, "[wt-w5-identity-server] dropped as Malformed");
}

TEST_CASE("replication: W5 a client World the server World refused still hands out connection-scoped messages [wt-w5-identity-refused]") {
    GateOptions options;
    options.where = 7;
    *options.clientDifferent = true;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    REQUIRE(gate.Client().refusals.size() == 1);
    CHECK_MESSAGE(gate.Client().wheres == (std::vector<std::pair<std::uint32_t, std::uint32_t>>{{1, 7}}),
                  "[wt-w5-identity-refused] wheres " << gate.Client().wheres.size());
    CHECK_MESSAGE(DropOf(gate.Replica().drops, N::ReplicaDrop::Malformed) == 0, "[wt-w5-identity-refused] dropped as Malformed");
}

TEST_CASE("replication: W5 two ends that register the same connection-scoped messages in other orders connect and read them alike [wt-w5-identity-order]") {
    GateOptions options;
    options.where = 7;
    options.alarmInOtherOrders = true;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    CHECK_MESSAGE(gate.Client().wheres == (std::vector<std::pair<std::uint32_t, std::uint32_t>>{{1, 7}}),
                  "[wt-w5-identity-order] wheres " << gate.Client().wheres.size());
    CHECK_MESSAGE(DropOf(gate.Replica().drops, N::ReplicaDrop::Malformed) == 0, "[wt-w5-identity-order] dropped as Malformed");
}

TEST_CASE("replication: T7 a replacement that fails tells the client nothing; the old World goes on [wt-t7]") {
    auto newest = std::make_shared<std::uint32_t>(0);
    Gate gate({}, 2, GameRules{15, true}, [newest](const std::span<const std::byte> datagram) {
        const auto summary = N::Connection::Inspect(datagram);
        if (summary && !N::IsHandshake(summary->header.kind)) *newest = std::max(*newest, summary->header.worldGeneration);
        return false;
    });
    gate.Frames(30);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(1));
    SUBCASE("beforeSwap fails") { gate.FailServerReplacement(); }
    SUBCASE("a prepare function after the net Module's fails [wt-t7-prepare-fails]") {
        O::ReplaceRequest request;
        request.extra = [](K::World&) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            return GYO::Engine::Base::Err(O::OrchestrationError(O::OrchestrationErrorCode::ReplacePrepareFailed, "the author's prepare fails"));
        };
        REQUIRE_FALSE(static_cast<bool>(gate.serverProduct->ReplaceWorld("Net", std::move(request))));
    }
    gate.Frames(30);
    CHECK_MESSAGE(gate.ServerService().Generation() == 1, "[wt-t7-generation] the connection layer's server World is "
                                                              << gate.ServerService().Generation());
    CHECK_MESSAGE(*newest == 1, "[wt-t7-header] the old World's datagrams are stamped " << *newest);
    CHECK_MESSAGE(gate.Client().notices.empty(), "[wt-t7-no-false-move] told of " << gate.Client().notices.size());
    gate.ReplaceClient();
    gate.Frames(40);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wt-t7-old-content] the new client World mirrors "
                                                                                    << gate.Replica().generation.value_or(0));
}

TEST_CASE("replication: T7 the old World takes a new client World's messages after a replacement fails [wt-t7-inputs]") {
    Gate gate({}, 3);
    gate.Frames(30);
    gate.FailServerReplacement();
    gate.ReplaceClient();
    gate.Frames(60);
    CHECK_MESSAGE(gate.Server().pings == 6, "[wt-t7-inputs] pings " << gate.Server().pings);
}

TEST_CASE("replication: T8 W1 read with a structure of the bound server World: the structure applied, then told [wt-t8]") {
    Gate gate;
    gate.Frames(30);
    const std::uint64_t received = gate.Replica().valuePartsReceived;
    // The server runs on alone (its updates in flight), is replaced and runs once more (W1); the client reads all.
    const auto serverAlone = [&gate] {
        gate.ServerFrame();
        gate.links.first.Advance();
        *gate.clock.now += Ms(16);
    };
    for (int i = 0; i < 4; ++i) serverAlone();
    gate.ReplaceServer();
    serverAlone();
    gate.ClientFrame();
    CHECK_MESSAGE(gate.Replica().valuePartsReceived > received, "[wt-t8] the bound server World's updates read with W1 were not taken");
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wt-t8] notices " << gate.Client().notices.size());
}

TEST_CASE("replication: T9 an answer to an older resync that arrives after a newer one is asked for is dropped [wt-t9]") {
    Holding hold;
    GateOptions options;
    options.clientJoin = N::NetJoin::Manual;
    options.where = 7;
    // With latency the ServerWorld is not sent again before the connection-scoped message goes (another datagram).
    N::MemoryLinkSettings slow;
    slow.aToB.fixedDelaySteps = 4;
    slow.bToA.fixedDelaySteps = 4;
    // The answer is held back whole: its structure and its value parts.
    Gate gate(slow, 0, GameRules{15, true}, [on = hold.on](const std::span<const std::byte> datagram) {
        return *on && (Carries(datagram, N::kStructureChannel) || Carries(datagram, N::kValuesChannel));
    }, false, options);
    gate.Frames(30);
    REQUIRE_MESSAGE(HasWhere(gate.Client(), 1, 7), "the connection-scoped message of server World 1");
    gate.ClientWorld().ResourceMut<ClientSide>()->join = 1;
    gate.ClientFrame();
    // Server World 1 reads the resync and answers; its answer is held back.
    *hold.on = true;
    for (int i = 0; i < 20 && gate.Withholds(); ++i) gate.Frames(1);
    REQUIRE_FALSE(gate.Withholds());
    gate.Frames(2);
    gate.ReplaceServer();
    for (int i = 0; i < 40 && !HasWhere(gate.Client(), 2, 7); ++i) {
        gate.ServerFrame();
        gate.ClientFrame();
    }
    REQUIRE_MESSAGE(HasWhere(gate.Client(), 2, 7), "the author learns of server World 2 from its connection-scoped message");
    REQUIRE_MESSAGE(!gate.Replica().generation.has_value(), "the answer of server World 1 is still held back");
    gate.ClientWorld().ResourceMut<ClientSide>()->join = 2;
    gate.ClientFrame();
    *hold.on = false;
    bool boundOne = false;
    for (int i = 0; i < 40; ++i) {
        gate.ServerFrame();
        gate.ClientFrame();
        boundOne = boundOne || gate.Replica().generation == std::optional<std::uint32_t>(1);
    }
    CHECK_MESSAGE(!boundOne, "[wt-t9] bound to the server World asked for before");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wt-t9] mirrors");
    CHECK_MESSAGE(DropOf(gate.Replica().drops, N::ReplicaDrop::StaleGeneration) > 0, "[wt-t9] the older answer was not counted");
}

TEST_CASE("replication: T11 the server messages a replaced server World still held are counted lost on the connection [wt-t11]") {
    Gate gate;
    gate.Frames(30);
    gate.ServerWorld().ResourceMut<ServerSide>()->numbering = true;
    // A server frame with no fixed step (its time all but stopped) keeps what it wrote in its outbox for the next
    // tick (B2); the World is replaced before that.
    gate.ServerWorld().SetResource(W::TimeSampling{1, W::SamplingMode::ManualDelta});
    gate.ServerFrame();
    gate.ServerFrame();
    // Each message is for every Peer, and there is one: the outbox holds what this connection would lose.
    const std::size_t held = gate.ServerWorld().Resource<N::NetOutbox>()->messages.size();
    REQUIRE(held > 0);
    gate.ReplaceServer();
    gate.Frames(5);
    CHECK_MESSAGE(gate.ServerService().Session(gate.ConnectionId()).serverMessagesLost == held,
                  "[wt-t11] lost " << gate.ServerService().Session(gate.ConnectionId()).serverMessagesLost << " of " << held);
}

TEST_CASE("replication: T12 W1 first: the bound client World is told, then the connection-scoped message comes [wt-t12-w1-first]") {
    Holding hold;
    GateOptions options;
    options.where = 7;
    Gate gate({}, 0, GameRules{15, true}, DropWhile(hold.on, hold.channel), false, options);
    *hold.channel = *gate.ServerService().ChannelIndex(kTestChannel);
    gate.Frames(30);
    REQUIRE_MESSAGE(HasWhere(gate.Client(), 1, 7), "[wt-t12-w1-first] the first connection-scoped message");
    *hold.on = true;
    gate.ReplaceServer();
    gate.Frames(20);
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wt-t12-w1-first] told");
    CHECK_MESSAGE(!HasWhere(gate.Client(), 2, 7), "[wt-t12-w1-first] held back");
    *hold.on = false;
    gate.Frames(30);
    CHECK_MESSAGE(HasWhere(gate.Client(), 2, 7), "[wt-t12-w1-first] handed out once it arrives");
    CHECK_MESSAGE(gate.Client().wheres.size() == 2, "[wt-t12-w1-first] once each: " << gate.Client().wheres.size());
}

TEST_CASE("replication: T12 W5 first: the connection-scoped message is handed out before the client World is told [wt-t12-w5-first]") {
    // With latency the ServerWorld is not sent again before the connection-scoped message goes (another datagram).
    Holding hold;
    GateOptions options;
    options.where = 7;
    N::MemoryLinkSettings slow;
    slow.aToB.fixedDelaySteps = 4;
    slow.bToA.fixedDelaySteps = 4;
    Gate gate(slow, 0, GameRules{15, true}, DropWhile(hold.on, hold.channel), false, options);
    gate.Frames(30);
    *hold.on = true;
    gate.ReplaceServer();
    gate.Frames(20);
    CHECK_MESSAGE(HasWhere(gate.Client(), 2, 7), "[wt-t12-w5-first] the bound client World is handed it");
    CHECK_MESSAGE(gate.Client().notices.empty(), "[wt-t12-w5-first] told before W1");
    *hold.on = false;
    gate.Frames(30);
    CHECK_MESSAGE(gate.Client().notices == std::vector<std::uint32_t>{2}, "[wt-t12-w5-first] told once W1 arrives");
}

TEST_CASE("replication: T12 a client World that mirrors no server World is handed connection-scoped messages [wt-t12-unbound]") {
    GateOptions options;
    options.clientJoin = N::NetJoin::Manual;
    options.where = 7;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    CHECK_MESSAGE(gate.Client().wheres == (std::vector<std::pair<std::uint32_t, std::uint32_t>>{{1, 7}}), "[wt-t12-unbound] wheres " << gate.Client().wheres.size());
}

TEST_CASE("replication: F1 a second client World registered differently is refused; the connection is kept; one made right is ready [wt-f1]") {
    GateOptions options;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    *options.clientDifferent = true;
    gate.ReplaceClient();
    gate.Frames(30);
    CHECK_MESSAGE(RefusedFor(gate.Client(), 1) == 1, "[wt-f1-refused] refusals " << gate.Client().refusals.size());
    CHECK_MESSAGE(!gate.Replica().generation.has_value(), "[wt-f1-refused] it mirrors the server World");
    CHECK_MESSAGE(gate.Server().readyEpochs == std::vector<std::uint32_t>{0}, "[wt-f1-refused] ready " << gate.Server().readyEpochs.size());
    CHECK_MESSAGE(gate.ClientService().Client()->State() == N::ClientState::Connected, "[wt-f1-connection-kept]");
    *options.clientDifferent = false;
    gate.ReplaceClient();
    gate.Frames(30);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wt-f1-rebuilt-ready] mirrors");
    CHECK_MESSAGE(gate.Server().readyEpochs == (std::vector<std::uint32_t>{0, 2}), "[wt-f1-rebuilt-ready] ready " << gate.Server().readyEpochs.size());
}

TEST_CASE("replication: F2 a server World registered differently refuses the client World made for the old one [wt-f2]") {
    GateOptions options;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    *options.serverDifferent = true;
    gate.ReplaceServer();
    gate.Frames(20);
    gate.ReplaceClient();
    gate.Frames(30);
    CHECK_MESSAGE(RefusedFor(gate.Client(), 2) == 1, "[wt-f2-refused] refusals " << gate.Client().refusals.size());
    CHECK_MESSAGE(gate.ClientService().Client()->State() == N::ClientState::Connected, "[wt-f2-refused] the connection is kept");
    *options.clientDifferent = true;
    gate.ReplaceClient();
    gate.Frames(30);
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(2), "[wt-f2-rebuilt-ready] mirrors");
}

TEST_CASE("replication: F3 a client World whose id range overlaps the server World's is refused for that, the connection kept [wt-f3-range]") {
    GateOptions options;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    // Made before any frame: rebuilt with an overlapping range (the server's is [1, 100000]).
    gate.client.role->idRange = N::IdRange{50'000, 150'000};
    gate.clientProduct.reset();
    auto c = O::Product::Build(Describe(gate.client), Units(true));
    REQUIRE(static_cast<bool>(c));
    gate.clientProduct = std::move(*c);
    gate.Frames(30);
    REQUIRE_MESSAGE(gate.Client().refusals.size() == 1, "[wt-f3-range] refusals " << gate.Client().refusals.size());
    CHECK_MESSAGE(gate.Client().refusals.front().reason == N::DisconnectReason::IdRangeOverlap, "[wt-f3-range] reason");
    CHECK_MESSAGE(gate.ClientService().Client()->State() == N::ClientState::Connected, "[wt-f3-range] the connection is kept");
    CHECK_MESSAGE(gate.ServerService().Session(gate.ConnectionId()).resyncsRefused == 1, "[wt-f3-range] the server's count");
}

TEST_CASE("replication: F4 a resync for another server World is not compared with this one's facts [wt-f4]") {
    GateOptions options;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    *options.serverDifferent = true;
    gate.ReplaceClient();
    gate.ClientFrame();  // the new client World asks for server World 1
    gate.ReplaceServer();
    gate.Frames(30);
    CHECK_MESSAGE(RefusedFor(gate.Client(), 1) == 0, "[wt-f4] refused for server World 1 by server World 2");
    CHECK_MESSAGE(RefusedFor(gate.Client(), 2) == 1, "[wt-f4] refused for server World 2: " << gate.Client().refusals.size());
}

TEST_CASE("replication: F6 a resync for a server World not yet in its place is dropped, counted; that World does not take it unchecked [wt-f6]") {
    GateOptions options;
    options.clientJoin = N::NetJoin::Manual;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    const std::uint64_t staleBefore = gate.Ledger().drops[static_cast<std::size_t>(N::ReplicaDrop::StaleGeneration)];
    gate.ClientWorld().ResourceMut<ClientSide>()->join = 2;  // no server World 2 yet
    gate.Frames(3);
    gate.ClientWorld().ResourceMut<ClientSide>()->join = 0;
    gate.Frames(5);
    REQUIRE(gate.Replica().resyncsSent > 0);
    CHECK_MESSAGE(gate.Ledger().drops[static_cast<std::size_t>(N::ReplicaDrop::StaleGeneration)] > staleBefore, "[wt-f6-counted] not counted");
    *options.serverDifferent = true;
    gate.ReplaceServer();
    gate.Frames(30);
    CHECK_MESSAGE(gate.Replica().generation != std::optional<std::uint32_t>(2), "[wt-f6-unchecked] server World 2 took a resync it never compared");
    CHECK_MESSAGE(gate.ServerService().Server()->AskedGenerationOf(gate.ConnectionId()) != std::optional<std::uint32_t>(2), "[wt-f6-unchecked] recorded as asked");
}

TEST_CASE("replication: F7 a refusal the connection does not take (queue full) is sent again [wt-f7]") {
    GateOptions options;
    options.serverSendQueue = 2;
    auto drop = std::make_shared<bool>(false);
    Gate gate({}, 0, GameRules{15, true}, [drop](std::span<const std::byte>) { return *drop; }, false, options);
    gate.Frames(40);
    REQUIRE(gate.Replica().generation == std::optional<std::uint32_t>(1));
    *options.clientDifferent = true;
    *drop = true;  // the refusals wait unacknowledged, the third finds the queue full
    for (int i = 0; i < 3; ++i) {
        gate.ReplaceClient();
        gate.Frames(3);
    }
    *drop = false;
    gate.Frames(40);
    REQUIRE(gate.ServerService().Session(gate.ConnectionId()).resyncsRefused == 3);
    CHECK_MESSAGE(gate.Client().refusals.size() == 1, "[wt-f7] the client World in its place was told " << gate.Client().refusals.size());
}

TEST_CASE("replication: F5 a refusal of an earlier client World is dropped by the one after it, counted [wt-f5]") {
    GateOptions options;
    Gate gate({}, 0, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    *options.clientDifferent = true;
    gate.ReplaceClient();
    gate.ClientFrame();  // asks
    gate.ServerFrame();  // refuses
    *options.clientDifferent = false;
    gate.ReplaceClient();
    gate.Frames(30);
    CHECK_MESSAGE(gate.ServerService().Session(gate.ConnectionId()).resyncsRefused == 1, "[wt-f5] the server refused the earlier client World");
    CHECK_MESSAGE(gate.Client().refusals.empty(), "[wt-f5] told of another client World's refusal");
    CHECK_MESSAGE(DropOf(gate.Replica().drops, N::ReplicaDrop::StaleEpoch) > 0, "[wt-f5] not counted");
    CHECK_MESSAGE(gate.Replica().generation == std::optional<std::uint32_t>(1), "[wt-f5] mirrors");
}

TEST_CASE("replication: C1 the clock follows only the stamps of the server World the client World mirrors [wt-c1]") {
    Gate gate;
    gate.Frames(60);
    const N::ClockSync before = *gate.ClientWorld().Resource<N::ClockSync>();
    gate.ReplaceServer();
    gate.Frames(30);
    const N::ClockSync after = *gate.ClientWorld().Resource<N::ClockSync>();
    CHECK_MESSAGE(after.jumps == before.jumps, "[wt-c1] jumped to the newer server World's tick: " << after.lastJump);
    CHECK_MESSAGE(after.remoteTick >= before.remoteTick, "[wt-c1] remote tick went back: " << before.remoteTick << " -> " << after.remoteTick);
}

TEST_CASE("replication: L1 a client World's messages that wait for a server World are counted lost when it is replaced [wt-l1]") {
    GateOptions options;
    options.clientJoin = N::NetJoin::Manual;
    Gate gate({}, 3, GameRules{15, true}, {}, false, options);
    gate.Frames(30);
    REQUIRE(gate.Replica().waitingClientMessages.size() == 3);
    gate.ReplaceClient();
    gate.Frames(2);
    CHECK_MESSAGE(gate.ClientService().Session().clientMessagesLost == 3, "[wt-l1] lost " << gate.ClientService().Session().clientMessagesLost);
}
