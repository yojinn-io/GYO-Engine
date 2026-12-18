// The clock sync (declaration D-9, section 18 (A); 3b): a client World that starts at tick 0 jumps to the Match's
// tick (plus its lead) when it connects, then follows by speed. The bounds checked here (+-2 ticks once settled) are
// this test's assertions, not a judgement declared in advance.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

#include "GameTestSupport.hpp"
#include "NetTestSupport.hpp"
#include "engine/net/MemoryLink.hpp"

namespace N = GYO::Engine::Net;
using namespace GYO::Test::Net;

namespace {

// The client's fixed steps held by the test (its World's fixed-step condition): a World that does not step, as one
// that is still generating.
struct StepsHeld {
    bool held = false;
};
bool StepsGo(K::Res<StepsHeld> steps) { return !steps->held; }
// The client's fixed steps: as the time Module runs them, or under StepsHeld (stepping or held at the start).
enum class ClientSteps : std::uint8_t { Always, HeldLater, HeldFromStart };

struct ClockGame {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::pair<N::MemoryLink, N::MemoryLink> links;
    std::unique_ptr<O::Product> server, client;

    explicit ClockGame(const N::MemoryLinkSettings& link, const ClientSteps steps = ClientSteps::Always)
        : links(N::MemoryLink::Pair(link)) {
        auto reader = [now = clock] { return *now; };
        End s = GameEnd(N::NetRole::Server, GameRules{1, false});
        s.net.link = std::make_shared<N::MemoryLink>(links.first);
        s.net.clock = reader;
        s.net.seed = 23;
        // The Match is at step 5000 when the client comes (a prepare function puts Tick back, WT-3).
        s.build = [](O::WorldSetup& setup) {
            RegisterGame(setup, GameRules{1, false});
            setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                world.SetResource(W::Tick{5000});
                return {};
            });
        };
        End c = GameEnd(N::NetRole::Client, GameRules{1, false});
        c.net.link = std::make_shared<N::MemoryLink>(links.second);
        c.target.server = N::MemoryLink::EndpointA();
        c.net.clock = reader;
        if (steps != ClientSteps::Always) {
            c.time.fixedStepConditions.push_back(K::Condition<&StepsGo>("test.StepsGo"));
            c.build = [inner = std::move(c.build), held = steps == ClientSteps::HeldFromStart](O::WorldSetup& setup) {
                inner(setup);
                setup.Registrar().Resource<StepsHeld>({.name = "test.StepsHeld"});
                setup.Prepare([held](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                    world.SetResource(StepsHeld{held});
                    return {};
                });
            };
        }
        auto built = O::Product::Build(Describe(s), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        server = std::move(*built);
        auto other = O::Product::Build(Describe(c), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(other), Reported(other));
        client = std::move(*other);
    }
    void Frame() {
        REQUIRE(static_cast<bool>(server->RunFrame()));
        REQUIRE(static_cast<bool>(client->RunFrame()));
        links.first.Advance();
        // One 64 Hz step of wall time a frame, so the Match's ticks and the wall clock run at one rate.
        *clock += N::NetTime{15'625'000};
    }
    std::uint64_t ClientTick() { return client->World("Net").GetWorld().Resource<W::Tick>()->value; }
    std::uint64_t ServerTick() { return server->World("Net").GetWorld().Resource<W::Tick>()->value; }
    const N::ClockSync& Sync() { return *client->World("Net").GetWorld().Resource<N::ClockSync>(); }
    void HoldSteps(const bool held) { client->World("Net").GetWorld().ResourceMut<StepsHeld>()->held = held; }
    std::int64_t Lead() { return static_cast<std::int64_t>(ClientTick()) - static_cast<std::int64_t>(ServerTick()); }
};

// A fixed one-way latency of 3 steps (48 ms) and jitter (a third of the datagrams 1..2 steps later).
N::MemoryLinkSettings Latency(const std::uint32_t steps) {
    N::MemoryLinkSettings link;
    link.seed = 31;
    link.aToB = {0, 0, 3333, 2, steps};
    link.bToA = {0, 0, 3333, 2, steps};
    return link;
}

} // namespace

TEST_CASE("clock: a client at tick 0 jumps to the Match at 5000 on connecting, then stays within 2 ticks of its target") {
    ClockGame game(Latency(3));
    // The first sync waits for three RTT samples (a round trip of six ticks and a little more, then two more acks).
    for (int i = 0; i < 40 && game.Sync().jumps == 0; ++i) game.Frame();
    REQUIRE_MESSAGE(game.Sync().jumps == 1, "the first sync after connecting jumps to the target");
    const std::int64_t firstJump = game.Sync().lastJump;
    CHECK(firstJump > 4900);
    // The RTT, the jitter and the smoothed remote estimate settle.
    for (int i = 0; i < 240; ++i) game.Frame();
    double worst = 0.0;
    std::int64_t leadMin = 1 << 20, leadMax = -(1 << 20);
    double remoteWorst = 0.0;  // the remote estimate against the Match's tick
    const std::uint64_t jumpsSettled = game.Sync().jumps;
    for (int i = 0; i < 300; ++i) {
        game.Frame();
        worst = std::max(worst, std::abs(game.Sync().lastError));
        // (SyncClock runs at the client's Last stage; the Match ran this frame before it.)
        remoteWorst = std::max(remoteWorst, std::abs(game.Sync().remoteTick - static_cast<double>(game.ServerTick())));
        const auto lead = static_cast<std::int64_t>(game.ClientTick()) - static_cast<std::int64_t>(game.ServerTick());
        leadMin = std::min(leadMin, lead);
        leadMax = std::max(leadMax, lead);
    }
    MESSAGE("clock: first jump=" << firstJump << " jumps=" << game.Sync().jumps << " worst |error| once settled=" << worst
                                 << " ticks; client lead over the Match " << leadMin << ".." << leadMax << " ticks; speed changes="
                                 << game.Sync().speedChanges);
    CHECK_MESSAGE(worst <= 2.0, "once settled the client stays within 2 ticks of its sync target");
    CHECK_MESSAGE(game.Sync().jumps == jumpsSettled, "once settled the clock follows by speed, without jumping");
    CHECK(leadMin > 0);
    CHECK_MESSAGE(remoteWorst <= 2.0, "[nt-clock-remote] the remote estimate stays within 2 ticks of the Match's tick: " << remoteWorst);
    CHECK_MESSAGE(game.Sync().jitterTicks > 0.0, "[nt-clock-remote] the jitter is kept (a third of the datagrams come late)");
    // Three steps each way plus the late third: the RTT is six ticks and a little more.
    CHECK_MESSAGE((game.Sync().rttTicks >= 5.0 && game.Sync().rttTicks <= 10.0), "[nt-clock-remote] the RTT in ticks: " << game.Sync().rttTicks);
}

TEST_CASE("clock: when the latency grows the speed goes up, and back to 1 once caught up") {
    ClockGame game(Latency(3));
    for (int i = 0; i < 300; ++i) game.Frame();
    REQUIRE(game.Sync().jumps >= 1);
    const std::uint64_t jumps = game.Sync().jumps;
    // One-way 3 -> 5 steps: the target moves a few ticks ahead, within the snap margin.
    game.links.first.SetOutgoingImpairment({0, 0, 3333, 2, 5});
    game.links.second.SetOutgoingImpairment({0, 0, 3333, 2, 5});
    // The direction is read at the first change of speed after the latency grows: a clock turned the wrong way can
    // still reach 1.05 later, once it has slowed, snapped and run ahead.
    const std::uint64_t changesBefore = game.Sync().speedChanges;
    double first = 0.0;
    for (int i = 0; i < 600; ++i) {
        game.Frame();
        if (first == 0.0 && game.Sync().speedChanges > changesBefore) first = game.Sync().scale;
    }
    MESSAGE("clock: first speed after the change=" << first << " final speed=" << game.Sync().scale << " final error="
                                                   << game.Sync().lastError << " jumps after the change="
                                                   << (game.Sync().jumps - jumps) << " speed changes=" << game.Sync().speedChanges);
    CHECK_MESSAGE(first > 1.0, "a client falling behind its target speeds up");
    CHECK_MESSAGE(game.Sync().scale == 1.0, "back near the target the speed is 1 again");
    CHECK(game.Sync().jumps == jumps);
    CHECK(std::abs(game.Sync().lastError) <= 2.0);
}

// lightyear waits for handshake_pings RTT samples before it syncs (crates/core/sync/src/timeline/sync.rs:85, default
// 3): a remote estimate made before the RTT is known is short by half of it, and inputs sent on it come late.
TEST_CASE("clock: the first sync waits for the RTT: right after it the remote estimate is the Match's tick") {
    ClockGame game(Latency(8));
    for (int i = 0; i < 120 && !game.Sync().synced; ++i) game.Frame();
    REQUIRE(game.Sync().synced);
    MESSAGE("clock: at the first sync rtt=" << game.Sync().rttTicks << " remote=" << game.Sync().remoteTick << " Match=" << game.ServerTick());
    CHECK_MESSAGE(game.Sync().rttTicks >= 16.0, "[nt-clock-handshake] the first sync knows the RTT (8 steps each way): " << game.Sync().rttTicks);
    CHECK_MESSAGE(std::abs(game.Sync().remoteTick - static_cast<double>(game.ServerTick())) <= 2.0,
                  "[nt-clock-handshake] the first sync's remote estimate is the Match's tick: " << game.Sync().remoteTick << " against "
                                                                                                << game.ServerTick());
}

// handshakeSamples is the author's: with more than a connection has when its client World binds, the sync waits after
// the binding until the connection has that many RTT samples.
TEST_CASE("clock: the first sync waits for the author's handshakeSamples after the client World mirrors one") {
    ClockGame game(Latency(3));
    constexpr std::uint8_t kSamples = 8;
    game.client->World("Net").GetWorld().ResourceMut<N::ClockSync>()->settings.handshakeSamples = kSamples;
    N::NetService& service = *game.client->Buffer().Find<N::NetService>();
    const auto samples = [&service]() -> std::size_t {
        const N::ClientSession* session = service.Client();
        const N::Connection* connection = session != nullptr ? session->Transport() : nullptr;
        return connection != nullptr ? connection->RttSamples() : 0;
    };
    bool waitedMirroring = false;
    std::size_t atFirstSync = 0;
    for (int i = 0; i < 200 && !game.Sync().synced; ++i) {
        game.Frame();
        const bool mirroring = game.client->World("Net").GetWorld().Resource<N::NetReplicaState>()->generation.has_value();
        if (mirroring && !game.Sync().synced && samples() < kSamples) waitedMirroring = true;
        if (game.Sync().synced) atFirstSync = samples();
    }
    REQUIRE(game.Sync().synced);
    CHECK_MESSAGE(waitedMirroring, "[nt-clock-handshake-samples] it mirrored a server World with fewer samples than asked, and waited");
    CHECK_MESSAGE(atFirstSync >= kSamples, "[nt-clock-handshake-samples] the first sync had the author's samples: " << atFirstSync);
}

// A client World whose fixed steps do not run for some frames (still generating, or its own condition) does not
// follow the time the clock sync measures: once it steps again it jumps back to its target, rather than catching
// up a few ticks at 1.05 for a hundred steps while its inputs come late.
TEST_CASE("clock: a client whose fixed steps stopped for a while jumps back to its target when they run again") {
    ClockGame game(Latency(3), ClientSteps::HeldLater);
    for (int i = 0; i < 300; ++i) game.Frame();
    REQUIRE(game.Sync().synced);
    REQUIRE(std::abs(game.Sync().lastError) <= 2.0);
    const std::int64_t settled = game.Lead();
    const std::uint64_t jumps = game.Sync().jumps;
    // Six frames without a step: six ticks behind, under the snap margin (10).
    game.HoldSteps(true);
    for (int i = 0; i < 6; ++i) game.Frame();
    CHECK_MESSAGE(!game.Sync().synced, "[nt-clock-resume] a World that does not step is not in sync");
    game.HoldSteps(false);
    game.Frame();
    MESSAGE("clock: lead settled=" << settled << " after the stop=" << game.Lead() << " error=" << game.Sync().lastError
                                   << " jumps=" << (game.Sync().jumps - jumps));
    CHECK_MESSAGE(game.Sync().jumps == jumps + 1, "[nt-clock-resume] the first frame that steps again jumps");
    CHECK_MESSAGE(std::abs(game.Sync().lastError) <= 1.0, "[nt-clock-resume] back at its target at once: " << game.Sync().lastError);
    CHECK_MESSAGE(game.Lead() >= settled - 1, "[nt-clock-resume] its lead over the Match is back: " << game.Lead() << " against " << settled);
}

// Held from the start (a client World that is still generating when it connects): no sync while it does not step,
// and its first step starts from its target.
TEST_CASE("clock: a client that does not step yet when it connects syncs once it steps") {
    ClockGame game(Latency(3), ClientSteps::HeldFromStart);
    for (int i = 0; i < 60; ++i) game.Frame();
    CHECK_MESSAGE(!game.Sync().synced, "[nt-clock-resume] connected but not stepping: not in sync");
    CHECK_MESSAGE(game.Sync().jumps == 0, "[nt-clock-resume] and its Tick is not moved");
    game.HoldSteps(false);
    game.Frame();
    CHECK(game.Sync().synced);
    CHECK_MESSAGE(std::abs(game.Sync().lastError) <= 1.0, "[nt-clock-resume] its first step starts at its target: " << game.Sync().lastError);
    CHECK(game.ClientTick() > 5000);
}
