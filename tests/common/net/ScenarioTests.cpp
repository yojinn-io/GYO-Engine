// The scenario "a server and two clients" (declaration section 8; a self-made 2D sample,
// v8-arch-gyo2-migration-needs-consent): one Match Product and two Client Products over memory links. Two players
// move, a door opens (the server message DoorOpened and the door's component), and both clients end equal to the
// Match. No guard bound to the implementation is stood up here (AGENTS section 3: after the scenario passes).
#include <doctest/doctest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "GameTestSupport.hpp"
#include "NetTestSupport.hpp"
#include "engine/net/MemoryLink.hpp"

namespace N = GYO::Engine::Net;
using namespace GYO::Test::Net;

namespace {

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

} // namespace

TEST_CASE("scenario: a server and two clients: players move, a door opens, both clients end equal to the server") {
    auto clock = std::make_shared<N::NetTime>(0);
    auto reader = [clock] { return *clock; };
    N::MemoryLinkSettings lossy;
    lossy.seed = 21;
    lossy.aToB = {1000, 500, 2000, 2, 0};
    lossy.bToA = {1000, 500, 2000, 2, 0};
    auto first = N::MemoryLink::Pair(lossy);
    lossy.seed = 22;
    auto second = N::MemoryLink::Pair(lossy);

    const GameRules rules{60, false};
    End server = GameEnd(N::NetRole::Server, rules);
    server.net.link = std::make_shared<HubLink>(std::vector<N::MemoryLink>{first.first, second.first});
    server.net.clock = reader;
    server.net.seed = 3;
    std::vector<End> clients;
    for (int i = 0; i < 2; ++i) {
        End client = GameEnd(N::NetRole::Client, rules);
        client.range = E::EntityIdsOptions{static_cast<K::EntityId>(200'001 + i * 100'000), static_cast<K::EntityId>(300'000 + i * 100'000)};
        client.net.link = std::make_shared<N::MemoryLink>(i == 0 ? first.second : second.second);
        client.target.server = N::MemoryLink::EndpointA();
        client.target.userId = static_cast<std::uint64_t>(i + 1);
        client.net.clock = reader;
        clients.push_back(client);
    }
    auto builtServer = O::Product::Build(Describe(server), Units(true));
    REQUIRE_MESSAGE(static_cast<bool>(builtServer), Reported(builtServer));
    std::vector<std::unique_ptr<O::Product>> clientProducts;
    for (const End& client : clients) {
        auto built = O::Product::Build(Describe(client), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        clientProducts.push_back(std::move(*built));
    }
    auto& match = **builtServer;
    for (int frame = 0; frame < 200; ++frame) {
        REQUIRE(static_cast<bool>(match.RunFrame()));
        for (auto& client : clientProducts) REQUIRE(static_cast<bool>(client->RunFrame()));
        first.first.Advance();
        second.first.Advance();
        *clock += Ms(16);
    }
    const GameState expected = StateOf(match.World("Net").GetWorld());
    CHECK(PeersOf(match.World("Net").GetWorld()).size() == 2);
    REQUIRE(expected.positions.size() == 2);
    REQUIRE(expected.doors.size() == 1);
    CHECK_MESSAGE(expected.doors.begin()->second.open == 0, "the door opened at tick 30 and closed at 60");
    for (std::size_t i = 0; i < clientProducts.size(); ++i) {
        CAPTURE(i);
        auto& world = clientProducts[i]->World("Net").GetWorld();
        CHECK_MESSAGE(Difference(StateOf(world), expected).empty(), "both clients end equal to the server");
        const auto& log = *world.Resource<ClientLog>();
        CHECK_MESSAGE(log.messages == 2, "each client gets the door's two messages");
        CHECK(log.messagesBeforeEntity == 0);
        CHECK(log.positionsChanged > 0);
    }
}

// ---- The narrow recheck of the design review (R1, B2's rest): a client connecting in a frame without a fixed step.

namespace {

// At the server: each PeerReady answered with a DoorOpened to everybody ("someone joined"), noted with the frame.
struct Joins {
    static constexpr bool kInSummary = false;
    std::uint64_t frame = 0;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> list; // (frame, user id)
};

K::SystemResult AnnounceJoins(K::MessageReader<N::PeerReady> joined, K::ResMut<Joins> log, K::MessageWriter<DoorOpened> opened) {
    ++log->frame;
    for (const N::PeerReady* join : joined.Read()) {
        opened.Send(DoorOpened{0, 1});
        log->list.emplace_back(log->frame, join->userId);
    }
    return {};
}

// Half a fixed step (1/64 s): the server samples it a frame, so a step runs every second frame.
constexpr std::int64_t kHalfStepNs = 7'812'500;

// The server World's Peer entities.
std::vector<K::EntityId> PeerEntities(K::World& world) {
    std::vector<K::EntityId> peers;
    for (const K::EntityId id : world.Entities()) {
        if (world.Get<N::Peer>(id) != nullptr) peers.push_back(id);
    }
    return peers;
}

// A server World announcing each join (AnnounceJoins), running half a step a frame, and clients built when asked.
class JoinMatch {
public:
    struct Tally {
        // For each client in the order built: the joins written from its own on, the server messages its Peer was
        // sent, the ones the client got.
        std::vector<std::uint64_t> expected, sentToPeer, received;
        std::size_t joins = 0;
    };

    JoinMatch(const int clients, const std::uint64_t linkSeed, const std::uint64_t serverSeed) {
        for (int i = 0; i < clients; ++i) {
            N::MemoryLinkSettings settings;
            settings.seed = linkSeed + static_cast<std::uint64_t>(i);
            links_.push_back(N::MemoryLink::Pair(settings));
        }
        std::vector<N::MemoryLink> serverEnds;
        for (const auto& link : links_) serverEnds.push_back(link.first);
        End server = GameEnd(N::NetRole::Server, kRules);
        server.net.link = std::make_shared<HubLink>(std::move(serverEnds));
        server.net.clock = Reader();
        server.net.seed = serverSeed;
        server.build = [](O::WorldSetup& s) {
            RegisterGame(s, kRules);
            s.Registrar().Resource<Joins>({.name = "Joins"});
            K::SystemOptions options = N::Detail::MountedAt("AnnounceJoins", "Update");
            options.mounts.front().conditions.push_back(N::OnServer());
            s.Registrar().AddSystem<&AnnounceJoins>(std::move(options));
            s.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                world.SetResource(Joins{});
                world.SetResource(W::TimeSampling{kHalfStepNs, W::SamplingMode::ManualDelta});
                return {};
            });
        };
        auto built = O::Product::Build(Describe(server), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        match_ = std::move(*built);
    }

    K::World& Server() { return match_->World("Net").GetWorld(); }
    std::uint64_t ServerTick() { return Server().Resource<W::Tick>()->value; }
    std::size_t JoinsWritten() { return Server().Resource<Joins>()->list.size(); }

    // Builds client i (user id i + 1) on its own link.
    void AddClient(const int i) {
        End client = GameEnd(N::NetRole::Client, kRules);
        client.range = E::EntityIdsOptions{static_cast<K::EntityId>(200'001 + i * 100'000), static_cast<K::EntityId>(300'000 + i * 100'000)};
        client.net.link = std::make_shared<N::MemoryLink>(links_[static_cast<std::size_t>(i)].second);
        client.target.server = N::MemoryLink::EndpointA();
        client.target.userId = static_cast<std::uint64_t>(i + 1);
        client.net.clock = Reader();
        auto built = O::Product::Build(Describe(client), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        clients_.push_back(std::move(*built));
    }

    // One frame: the server's, then `afterServer`, then every client's; then the links and the clock move on.
    void Frame(const std::function<void()>& afterServer = {}) {
        REQUIRE(static_cast<bool>(match_->RunFrame()));
        if (afterServer) afterServer();
        for (auto& client : clients_) REQUIRE(static_cast<bool>(client->RunFrame()));
        for (auto& link : links_) link.first.Advance();
        *clock_ += Ms(16);
    }

    Tally Count() {
        Tally tally;
        const auto& joins = Server().Resource<Joins>()->list;
        tally.joins = joins.size();
        for (std::uint64_t user = 1; user <= clients_.size(); ++user) {
            std::uint64_t own = 0, expected = 0;
            for (const auto& [frame, id] : joins) {
                if (id == user) own = frame;
            }
            for (const auto& [frame, id] : joins) expected += frame >= own ? 1 : 0;
            tally.expected.push_back(expected);
            std::uint64_t sent = 0;
            for (const K::EntityId id : PeerEntities(Server())) {
                if (Server().Get<N::Peer>(id)->userId == user) sent = Server().Get<N::PeerLedger>(id)->serverMessagesSent;
            }
            tally.sentToPeer.push_back(sent);
            tally.received.push_back(clients_[user - 1]->World("Net").GetWorld().Resource<ClientLog>()->messages);
        }
        return tally;
    }

private:
    static constexpr GameRules kRules{1, false};

    std::function<N::NetTime()> Reader() const {
        return [clock = clock_] { return *clock; };
    }

    std::shared_ptr<N::NetTime> clock_ = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links_;
    std::unique_ptr<O::Product> match_;
    std::vector<std::unique_ptr<O::Product>> clients_;
};

struct JoinRun {
    bool joinedWithoutStep = false;
    JoinMatch::Tally tally;
};

// Two clients connect; the third is built `delay` frames later.
JoinRun RunJoins(const int delay) {
    JoinMatch match(3, 40, 4);
    match.AddClient(0);
    match.AddClient(1);
    JoinRun run;
    for (int frame = 0; frame < 160; ++frame) {
        if (frame == 30 + delay) match.AddClient(2);
        const std::size_t peersBefore = PeersOf(match.Server()).size();
        const std::uint64_t tickBefore = match.ServerTick();
        match.Frame([&] {
            if (peersBefore == 2 && PeersOf(match.Server()).size() == 3) run.joinedWithoutStep = match.ServerTick() == tickBefore;
        });
    }
    run.tally = match.Count();
    return run;
}

} // namespace

TEST_CASE("scenario: a client connecting in a frame without a fixed step: every client gets the messages of that frame (R1)") {
    bool sawWithoutStep = false;
    for (const int delay : {0, 1}) {
        CAPTURE(delay);
        const JoinRun run = RunJoins(delay);
        sawWithoutStep = sawWithoutStep || run.joinedWithoutStep;
        // Each client gets the message of every join from its own on (its PeerReady: written before, it is not sent).
        REQUIRE(run.tally.joins == 3);
        for (std::size_t i = 0; i < 3; ++i) {
            CAPTURE(i);
            CHECK_MESSAGE(run.tally.sentToPeer[i] == run.tally.expected[i], "R1: each Peer is sent every server message written since it was ready");
            CHECK(run.tally.received[i] == run.tally.expected[i]);
        }
    }
    CHECK_MESSAGE(sawWithoutStep, "one of the two runs has the third client join in a frame without a step");
}

// ---- R1 with Peers ready in neighbouring frames (net 8; world-generation-gate declaration revision 2, R1 after
// PeerReady): a join's message is written in a frame without a step while another Peer has not been sent this tick
// (it connects or waits for its client World's resync). The message waits in the outbox for the next tick, also for
// the Peers that were sent this tick.

namespace {

struct NeighbourRun {
    // Frames without a step in which a join's message was written while a Peer that was sent this tick and a Peer
    // that was not were both there.
    int premiseFrames = 0;
    JoinMatch::Tally tally;
};

// Two clients; the second is built `delay` frames after the first.
NeighbourRun RunNeighbourJoins(const int delay) {
    JoinMatch match(2, 60, 6);
    NeighbourRun run;
    // Whether a Peer of the server World was sent the tick (its ledger's last sent tick).
    const auto sentAt = [&match](const K::EntityId peer, const std::uint64_t tick) {
        const auto* ledger = match.Server().Get<N::PeerLedger>(peer);
        return ledger != nullptr && ledger->lastSentTick && *ledger->lastSentTick == tick;
    };
    match.AddClient(0);
    for (int frame = 0; frame < 160; ++frame) {
        if (frame == delay) match.AddClient(1);
        const std::uint64_t tickBefore = match.ServerTick();
        const std::size_t joinsBefore = match.JoinsWritten();
        const std::vector<K::EntityId> peersBefore = PeerEntities(match.Server());
        bool peerSentThisTick = false, peerNotSentThisTick = false;
        for (const K::EntityId peer : peersBefore) {
            if (sentAt(peer, tickBefore)) {
                peerSentThisTick = true;
            } else {
                peerNotSentThisTick = true;
            }
        }
        match.Frame([&] {
            const bool withoutStep = match.ServerTick() == tickBefore;
            const bool joinWritten = match.JoinsWritten() > joinsBefore;
            // A Peer spawned in this frame had not been sent this tick either.
            const bool peerSpawned = PeerEntities(match.Server()).size() > peersBefore.size();
            if (withoutStep && joinWritten && peerSentThisTick && (peerNotSentThisTick || peerSpawned)) ++run.premiseFrames;
        });
    }
    run.tally = match.Count();
    return run;
}

} // namespace

TEST_CASE("scenario: Peers ready in neighbouring frames across a frame without a step: a join's message reaches the Peer sent that tick (R1)") {
    int premiseRuns = 0;
    // A sweep: the frames the second client gets ready in move against the steps.
    for (int delay = 0; delay < 5; ++delay) {
        CAPTURE(delay);
        const NeighbourRun run = RunNeighbourJoins(delay);
        if (run.premiseFrames > 0) ++premiseRuns;
        REQUIRE(run.tally.joins == 2);
        for (std::size_t i = 0; i < 2; ++i) {
            CAPTURE(i);
            // R1 says nothing is lost; whether a message written before a Peer was ready reaches it is not asked here.
            // Only joins make server messages here, so none is sent twice when a Peer is sent at most every join.
            CHECK_MESSAGE(run.tally.sentToPeer[i] >= run.tally.expected[i],
                          "[nt-r1-neighbours] each Peer is sent every server message written since it was ready: "
                              << run.tally.sentToPeer[i] << " of " << run.tally.expected[i]);
            CHECK_MESSAGE(run.tally.sentToPeer[i] <= run.tally.joins,
                          "[nt-r1-neighbours-once] a Peer is sent no join's message twice: " << run.tally.sentToPeer[i] << " of "
                                                                                              << run.tally.joins << " joins");
            CHECK_MESSAGE(run.tally.received[i] == run.tally.sentToPeer[i],
                          "[nt-r1-neighbours-received] each client gets what its Peer was sent");
        }
    }
    CHECK_MESSAGE(premiseRuns > 0, "[nt-r1-neighbours-premise] a run writes a join's message in a frame without a step "
                                   "while one Peer was sent the tick and another was not");
}
