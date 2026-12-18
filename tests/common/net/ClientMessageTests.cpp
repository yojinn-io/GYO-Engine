// The client's messages (NetEntry::ClientMessage; save-loadout declaration 5.2, section 8.1 "net"): a message the
// client's product writes reaches the server's World as FromPeer<M>, in order, with its Peer and userId; what is
// written with no connection or refused by the connection is counted and not sent; what the server cannot read, or
// is of another server World or client epoch, is dropped and counted on the Peer; the protocol hash takes the client
// messages apart from the server's. Cases are tagged [nc-...].
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <optional>
#include <string>
#include <vector>

#include "GameTestSupport.hpp"
#include "NetTestSupport.hpp"
#include "engine/net/MemoryLink.hpp"

namespace N = GYO::Engine::Net;
using namespace GYO::Test::Net;

namespace {

// The product's message: a number and a payload of any size.
struct Ping {
    std::uint32_t value = 0;
    std::vector<std::uint8_t> payload;
    friend bool operator==(const Ping&, const Ping&) = default;
};
inline void HashValue(K::Hasher& h, const Ping& v) {
    HashValue(h, v.value);
    HashValue(h, static_cast<std::uint64_t>(v.payload.size()));
}
N::Codec<Ping> PingCodec() {
    return {[](N::NetWriter& w, const Ping& v) {
                w.Value(v.value);
                w.Value(static_cast<std::uint32_t>(v.payload.size()));
                for (const std::uint8_t b : v.payload) w.Value(b);
            },
            [](N::NetReader& r, Ping& v) {
                std::uint32_t size = 0;
                if (!r.Value(v.value) || !r.Value(size) || r.Remaining() < size) return false;
                v.payload.resize(size);
                for (std::uint8_t& b : v.payload) {
                    if (!r.Value(b)) return false;
                }
                return true;
            },
            1};
}

// A second message type (wire 1): a text.
struct Note {
    std::string text;
};
inline void HashValue(K::Hasher& h, const Note& v) { HashValue(h, v.text); }
N::Codec<Note> NoteCodec() {
    return {[](N::NetWriter& w, const Note& v) {
                w.Value(static_cast<std::uint32_t>(v.text.size()));
                for (const char c : v.text) w.Value(static_cast<std::uint8_t>(c));
            },
            [](N::NetReader& r, Note& v) {
                std::uint32_t size = 0;
                if (!r.Value(size) || r.Remaining() < size) return false;
                v.text.resize(size);
                for (char& c : v.text) {
                    std::uint8_t b = 0;
                    if (!r.Value(b)) return false;
                    c = static_cast<char>(b);
                }
                return true;
            },
            1};
}

// At a client: the Pings to write, once it has its Peer (or at once: written with no connection).
struct Outgoing {
    static constexpr bool kInSummary = false;
    std::vector<Ping> queue;
    std::vector<Note> notes;
    bool waitForPeer = true;
};
// At the server: what arrived.
struct Received {
    static constexpr bool kInSummary = false;
    std::vector<N::FromPeer<Ping>> list;
    std::vector<N::FromPeer<Note>> notes;
};

K::SystemResult WritePings(K::Res<N::NetWorldLink> link, K::ResMut<Outgoing> out, K::MessageWriter<Ping> pings,
                           K::MessageWriter<Note> notes) {
    if ((out.Read().queue.empty() && out.Read().notes.empty()) || (out.Read().waitForPeer && link->clientPeer == 0)) return {};
    for (Ping& ping : out->queue) pings.Send(std::move(ping));
    for (Note& note : out->notes) notes.Send(std::move(note));
    out->queue.clear();
    out->notes.clear();
    return {};
}
K::SystemResult TakePings(K::MessageReader<N::FromPeer<Ping>> pings, K::MessageReader<N::FromPeer<Note>> notes,
                          K::ResMut<Received> received) {
    for (const N::FromPeer<Ping>* ping : pings.Read()) received->list.push_back(*ping);
    for (const N::FromPeer<Note>* note : notes.Read()) received->notes.push_back(*note);
    return {};
}

// The sample game with Ping as a client message (withPing: false, the same game without it).
void RegisterPingGame(O::WorldSetup& s, const GameRules rules, const bool withPing = true) {
    RegisterGame(s, rules);
    auto& r = s.Registrar();
    r.Message<Ping>({.name = "Ping"});
    r.Message<Note>({.name = "Note"});
    r.Resource<Outgoing>({.name = "Outgoing"});
    r.Resource<Received>({.name = "Received"});
    if (withPing) {
        N::NetEntry net(s);
        net.ClientMessage<Ping>("Ping", std::string(kTestChannel), PingCodec());
        net.ClientMessage<Note>("Note", std::string(kTestChannel), NoteCodec());
    } else {
        // The same World without the client messages on the wire: TakePings still reads FromPeer<M>.
        r.Message<N::FromPeer<Ping>>({.name = "FromPeer:Ping"});
        r.Message<N::FromPeer<Note>>({.name = "FromPeer:Note"});
    }
    K::SystemOptions write = N::Detail::MountedAt("WritePings", "Update");
    write.mounts.front().conditions.push_back(N::OnClient());
    r.AddSystem<&WritePings>(std::move(write));
    K::SystemOptions take = N::Detail::MountedAt("TakePings", "Update");
    take.mounts.front().conditions.push_back(N::OnServer());
    r.AddSystem<&TakePings>(std::move(take));
    s.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(Outgoing{});
        world.SetResource(Received{});
        return {};
    });
}

// The server's end of several memory links: client i is reached at Endpoint{100 + i}.
class HubLink final : public N::Link {
public:
    explicit HubLink(std::vector<N::MemoryLink> ends) : ends_(std::move(ends)) {}
    N::NetResult<void> Send(const N::Endpoint to, const std::span<const std::byte> datagram) override {
        const std::size_t index = static_cast<std::size_t>(to.value - 100);
        if (to.value < 100 || index >= ends_.size()) {
            return GYO::Engine::Base::Err(N::NetFailure::Make(N::NetFailureCode::LinkFailed, "no such client"));
        }
        return ends_[index].Send(ends_[index].Remote(), datagram);
    }
    N::NetResult<std::optional<N::ReceivedDatagram>> Receive(const std::span<std::byte> buffer) override {
        for (std::size_t i = 0; i < ends_.size(); ++i) {
            auto received = ends_[i].Receive(buffer);
            if (!received) return received;
            if (received->has_value()) return std::optional<N::ReceivedDatagram>{N::ReceivedDatagram{(*received)->size, N::Endpoint{100 + i}}};
        }
        return std::optional<N::ReceivedDatagram>{};
    }

private:
    std::vector<N::MemoryLink> ends_;
};

// A server and `count` clients (userId 5, 6, ...) of the ping game over memory links.
struct Pings {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    End server;
    std::vector<End> clients;
    std::unique_ptr<O::Product> serverProduct;
    std::vector<std::unique_ptr<O::Product>> clientProducts;

    explicit Pings(const std::size_t count = 1, const bool serverHasPing = true, const N::MemoryLinkSettings& settings = {})
        : server(GameEnd(N::NetRole::Server, GameRules{1, false})) {
        const auto reader = [shared = clock] { return *shared; };
        const GameRules rules{1, false};
        server.build = [rules, serverHasPing](O::WorldSetup& s) { RegisterPingGame(s, rules, serverHasPing); };
        server.net.clock = reader;
        server.net.seed = 11;
        std::vector<N::MemoryLink> serverEnds;
        for (std::size_t i = 0; i < count; ++i) {
            N::MemoryLinkSettings one = settings;
            one.seed += static_cast<std::uint64_t>(i);
            links.push_back(N::MemoryLink::Pair(one));
            serverEnds.push_back(links.back().first);
            End client = GameEnd(N::NetRole::Client, rules);
            client.build = [rules](O::WorldSetup& s) { RegisterPingGame(s, rules); };
            client.range = E::EntityIdsOptions{static_cast<K::EntityId>(200'001 + i * 100'000), static_cast<K::EntityId>(300'000 + i * 100'000)};
            client.net.link = std::make_shared<N::MemoryLink>(links.back().second);
            client.target.server = N::MemoryLink::EndpointA();
            client.target.userId = 5 + i;
            client.net.clock = reader;
            clients.push_back(std::move(client));
        }
        server.net.link = std::make_shared<HubLink>(std::move(serverEnds));
    }
    void Build() {
        auto s = O::Product::Build(Describe(server), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(s), Reported(s));
        serverProduct = std::move(*s);
        for (const End& client : clients) {
            auto c = O::Product::Build(Describe(client), Units(true));
            REQUIRE_MESSAGE(static_cast<bool>(c), Reported(c));
            clientProducts.push_back(std::move(*c));
        }
    }
    void Frames(const int count) {
        for (int i = 0; i < count; ++i) {
            REQUIRE(static_cast<bool>(serverProduct->RunFrame()));
            for (auto& client : clientProducts) REQUIRE(static_cast<bool>(client->RunFrame()));
            for (auto& link : links) link.first.Advance();
            *clock += Ms(16);
        }
    }
    // Runs frames until every client has its Peer at the server (at most `limit` frames).
    void Connect(const int limit = 200) {
        for (int i = 0; i < limit; ++i) {
            bool all = true;
            for (std::size_t c = 0; c < clients.size(); ++c) all = all && PeerOf(5 + c) != 0;
            if (all) return;
            Frames(1);
        }
        FAIL("the clients did not connect within " << limit << " frames");
    }
    K::World& ServerWorld() { return serverProduct->World("Net").GetWorld(); }
    K::World& ClientWorld(const std::size_t i = 0) { return clientProducts[i]->World("Net").GetWorld(); }
    const N::NetReplicaState& Replica(const std::size_t i = 0) { return *ClientWorld(i).Resource<N::NetReplicaState>(); }
    const std::vector<N::FromPeer<Ping>>& Arrived() { return ServerWorld().Resource<Received>()->list; }
    void Write(const std::size_t client, std::vector<Ping> pings, const bool waitForPeer = true) {
        Outgoing& out = *ClientWorld(client).ResourceMut<Outgoing>();
        for (Ping& ping : pings) out.queue.push_back(std::move(ping));
        out.waitForPeer = waitForPeer;
    }
    // The server's Peer entity of a user, and its ledger.
    K::EntityId PeerOf(const std::uint64_t userId) {
        for (const K::EntityId id : ServerWorld().Entities()) {
            const auto* peer = ServerWorld().Get<N::Peer>(id);
            if (peer != nullptr && peer->userId == userId) return id;
        }
        return 0;
    }
    N::PeerLedger LedgerOf(const std::uint64_t userId) {
        const K::EntityId peer = PeerOf(userId);
        const auto* ledger = peer != 0 ? ServerWorld().Get<N::PeerLedger>(peer) : nullptr;
        return ledger != nullptr ? *ledger : N::PeerLedger{};
    }
    N::NetService& ServerService() { return *serverProduct->Buffer().Find<N::NetService>(); }
    N::NetService& ClientService(const std::size_t i = 0) { return *clientProducts[i]->Buffer().Find<N::NetService>(); }
};

std::uint64_t DropOf(const std::array<std::uint64_t, N::kReplicaDropCount>& drops, const N::ReplicaDrop reason) {
    return drops[static_cast<std::size_t>(reason)];
}

// A client message as the client's connection carries it on its channel: kind, generation, epoch, wire, payload.
constexpr std::uint8_t kClientMessageKind = 7;
std::vector<std::byte> RawClientMessage(const std::uint32_t generation, const std::uint32_t epoch, const std::uint16_t wire,
                                        const std::vector<std::byte>& bytes, const std::uint8_t kind = kClientMessageKind) {
    std::vector<std::byte> body;
    N::NetWriter writer(body);
    writer.Value(kind);
    writer.Value(generation);
    writer.Value(epoch);
    writer.Value(wire);
    writer.Bytes(bytes);
    return body;
}

} // namespace

TEST_CASE("client message: what a client writes reaches the server in order, with its Peer and userId [nc-arrives]") {
    Pings game;
    game.Build();
    game.Connect();
    game.Write(0, {Ping{1, {}}, Ping{2, {7}}, Ping{3, {8, 9}}});
    game.Frames(10);
    const auto& arrived = game.Arrived();
    REQUIRE_MESSAGE(arrived.size() == 3, "[nc-arrives] every message written arrives once");
    for (std::size_t i = 0; i < arrived.size(); ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(arrived[i].message.value == i + 1, "[nc-arrives] in the order written");
        CHECK_MESSAGE(arrived[i].peer == game.PeerOf(5), "[nc-arrives] with the Peer entity of its connection");
        CHECK_MESSAGE(arrived[i].userId == 5, "[nc-arrives] with that Peer's userId");
    }
    CHECK((arrived[2].message.payload == std::vector<std::uint8_t>{8, 9}));
    CHECK_MESSAGE(game.Replica().clientMessagesSent == 3, "[nc-arrives] the client counts what it sent");
    CHECK_MESSAGE(game.LedgerOf(5).clientMessagesReceived == 3, "[nc-arrives] the server counts what it read");
    CHECK(game.ServerWorld().Resource<N::NetInbox>()->delivered == 3);
    for (const auto& bucket : game.ServerWorld().Resource<N::NetInbox>()->byWire) CHECK_MESSAGE(bucket.empty(), "[nc-arrives] nothing left behind");
}

TEST_CASE("client message: two clients' messages are told apart by Peer and userId [nc-two-clients]") {
    Pings game(2);
    game.Build();
    game.Connect();
    REQUIRE(game.PeerOf(6) != 0);
    game.Write(0, {Ping{10, {}}});
    game.Write(1, {Ping{20, {}}, Ping{21, {}}});
    game.Frames(10);
    std::vector<std::uint32_t> fromFive, fromSix;
    for (const auto& ping : game.Arrived()) {
        if (ping.userId == 5) {
            CHECK(ping.peer == game.PeerOf(5));
            fromFive.push_back(ping.message.value);
        } else {
            CHECK(ping.userId == 6);
            CHECK(ping.peer == game.PeerOf(6));
            fromSix.push_back(ping.message.value);
        }
    }
    CHECK_MESSAGE((fromFive == std::vector<std::uint32_t>{10}), "[nc-two-clients]");
    CHECK_MESSAGE((fromSix == std::vector<std::uint32_t>{20, 21}), "[nc-two-clients]");
}

TEST_CASE("client message: two message types each reach their own FromPeer, in their own order [nc-two-types]") {
    Pings game;
    game.Build();
    game.Connect();
    Outgoing& out = *game.ClientWorld().ResourceMut<Outgoing>();
    out.queue = {Ping{1, {}}, Ping{2, {}}};
    out.notes = {Note{"a"}, Note{"bc"}};
    game.Frames(10);
    const Received& received = *game.ServerWorld().Resource<Received>();
    REQUIRE_MESSAGE(received.list.size() == 2, "[nc-two-types] every Ping, as Ping");
    REQUIRE_MESSAGE(received.notes.size() == 2, "[nc-two-types] every Note, as Note");
    CHECK(received.list[0].message.value == 1);
    CHECK(received.list[1].message.value == 2);
    CHECK_MESSAGE(received.notes[0].message.text == "a", "[nc-two-types] in their own order");
    CHECK(received.notes[1].message.text == "bc");
    CHECK(received.notes[0].userId == 5);
}

TEST_CASE("client message: a message larger than a datagram arrives whole [nc-large]") {
    Pings game;
    game.Build();
    game.Connect();
    std::vector<std::uint8_t> payload(6000);
    for (std::size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<std::uint8_t>(i * 31);
    game.Write(0, {Ping{77, payload}});
    game.Frames(20);
    REQUIRE(game.Arrived().size() == 1);
    CHECK_MESSAGE(game.Arrived()[0].message.payload == payload, "[nc-large] the reliable channel's pieces put it together");
}

TEST_CASE("client message: one written with no connection is not sent and is counted [nc-unsent]") {
    Pings game;
    game.Build();
    // The first frame: the client has no Peer yet.
    game.Write(0, {Ping{1, {}}}, false);
    game.Frames(1);
    CHECK_MESSAGE(game.Replica().clientMessagesUnsent == 1, "[nc-unsent] counted");
    CHECK(game.Replica().clientMessagesSent == 0);
    game.Frames(20);
    CHECK_MESSAGE(game.Arrived().empty(), "[nc-unsent] not sent later either: the product sends again if it must");
}

TEST_CASE("client message: one the connection refuses is counted, not sent again [nc-rejected]") {
    Pings game;
    // Eight reliable messages unacknowledged at a time: a burst of twenty in one frame overflows it.
    game.clients[0].net.session.transport.sendQueueCapacity = 8;
    game.Build();
    game.Connect();
    std::vector<Ping> burst;
    for (std::uint32_t i = 0; i < 20; ++i) burst.push_back(Ping{i, {}});
    game.Write(0, std::move(burst));
    game.Frames(60);
    const auto& replica = game.Replica();
    MESSAGE("[nc-rejected] sent=" << replica.clientMessagesSent << " rejected=" << replica.clientMessagesRejected);
    REQUIRE_MESSAGE(replica.clientMessagesRejected > 0, "[nc-rejected] the queue refused some");
    REQUIRE_MESSAGE(replica.clientMessagesSent > 0, "[nc-rejected] and took some");
    CHECK_MESSAGE(replica.clientMessagesSent + replica.clientMessagesRejected == 20, "[nc-rejected] each one written is sent or refused");
    CHECK_MESSAGE(game.Arrived().size() == replica.clientMessagesSent, "[nc-rejected] the refused ones never arrive");
}

TEST_CASE("client message: what the server cannot read, or is of another World or epoch, is dropped and counted [nc-dropped]") {
    Pings game;
    game.Build();
    game.Connect();
    N::Connection* up = game.ClientService().Client()->Transport();
    REQUIRE(up != nullptr);
    const std::uint32_t generation = game.ServerService().Generation();
    const std::uint32_t epoch = game.LedgerOf(5).epoch;
    std::vector<std::byte> ping;
    N::NetWriter writer(ping);
    PingCodec().encode(writer, Ping{9, {1}});
    const std::size_t channel = *game.ClientService().ChannelIndex(kTestChannel);
    // A wire id no client message has; another kind on the client messages' channel; a payload the codec cannot read.
    REQUIRE(up->Send(channel, RawClientMessage(generation, epoch, 2, ping)).has_value());
    REQUIRE(up->Send(channel, RawClientMessage(generation, epoch, 0, ping, 2)).has_value());
    REQUIRE(up->Send(channel, RawClientMessage(generation, epoch, 0, {std::byte{1}})).has_value());
    game.Frames(5);
    CHECK_MESSAGE(DropOf(game.LedgerOf(5).drops, N::ReplicaDrop::Malformed) == 3, "[nc-dropped] unreadable ones are counted Malformed");
    CHECK_MESSAGE(game.Arrived().empty(), "[nc-dropped] none reaches the World");
    // Another server World; another client epoch.
    REQUIRE(up->Send(channel, RawClientMessage(generation + 3, epoch, 0, ping)).has_value());
    REQUIRE(up->Send(channel, RawClientMessage(generation, epoch + 4, 0, ping)).has_value());
    game.Frames(5);
    CHECK_MESSAGE(DropOf(game.LedgerOf(5).drops, N::ReplicaDrop::StaleGeneration) == 1, "[nc-dropped] another server World");
    CHECK_MESSAGE(DropOf(game.LedgerOf(5).drops, N::ReplicaDrop::StaleEpoch) == 0, "[nc-dropped] a newer client epoch is not counted at once");
    CHECK(game.Arrived().empty());
    {
        std::size_t waiting = 0;
        for (const auto& [peer, kept] : game.ServerWorld().Resource<N::NetInbox>()->early) waiting += kept.size();
        CHECK_MESSAGE(waiting == 1, "[nc-dropped] a newer client epoch waits in NetInbox::early");
    }
    // A well-formed one still arrives.
    REQUIRE(up->Send(channel, RawClientMessage(generation, epoch, 0, ping)).has_value());
    game.Frames(5);
    REQUIRE(game.Arrived().size() == 1);
    CHECK(game.Arrived()[0].message == (Ping{9, {1}}));
}

TEST_CASE("client message: the protocol hash takes client messages, apart from server messages of the same name [nc-hash]") {
    N::NetRegistry none;
    N::NetRegistry server;
    N::NetRegistry client;
    auto entry = std::make_shared<N::MessageEntry<Ping>>();
    entry->name = "Ping";
    entry->version = 1;
    server.messages.push_back(entry);
    client.clientMessages.push_back(entry);
    CHECK_MESSAGE(client.Hash() != none.Hash(), "[nc-hash] a client message changes the hash");
    CHECK_MESSAGE(client.Hash() != server.Hash(), "[nc-hash] a client and a server message of one name hash apart");
    auto later = std::make_shared<N::MessageEntry<Ping>>(*entry);
    later->version = 2;
    N::NetRegistry versioned;
    versioned.clientMessages.push_back(later);
    CHECK_MESSAGE(versioned.Hash() != client.Hash(), "[nc-hash] the codec version is in the hash");
}

TEST_CASE("client message: ends that differ in their client messages do not connect (ProtocolMismatch) [nc-mismatch]") {
    Pings game(1, false);
    game.Build();
    game.Frames(6);
    const auto* seen = game.ClientWorld().Resource<Seen>();
    REQUIRE(seen != nullptr);
    REQUIRE(seen->disconnected.size() == 1);
    CHECK(seen->disconnected[0].reason == N::DisconnectReason::ProtocolMismatch);
    CHECK(game.PeerOf(5) == 0);
}
