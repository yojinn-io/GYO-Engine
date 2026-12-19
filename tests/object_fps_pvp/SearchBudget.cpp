// The cost of searching (inventory-i4-search declaration section 6): at a Match with N Clients over memory links
// without loss, one tick a frame, the wall clock one 64 Hz step a frame (WorldTestSupport.hpp's Session). Not a ctest
// (no CPU threshold runs in CI): run by hand on one host, its output kept as evidence.
//
// A trace receiver times each System span the kernel opens at the Match ("kernel", System name) with the monotonic
// clock: per tick the sum of SearchItems, MoveItems and ShowPlayers (T1) and ReplicateOut alone (T2). The Match's
// downlink per Peer and tick is ServerHost::BytesSentTo's growth (T4); the entry's spawns are counted by the Peers'
// ledgers (spawnsDeferred, longestSpawnWait) and the ticks until every Client has every item it is shown (T5).
//
// The holders are a crate of the test's own (40 pack slots, laid on the ground), each holding 40 stacks of nails.
//   a: N players standing, 8 crates, no search (the baseline).
//   b: N players searching one crate at once.
//   c: N players each searching its own crate.
//   d: 1000 items: 20 crates of 40 and 180 stacks on the ground, there before the Clients join; 8 players standing.
// In b and c the search takes one tick an item (the Match's search rules changed), and what was revealed is forgotten
// every 45 ticks (the Match's Revealed cleared), so the searches go on revealing through the measured frames.
//
// Usage: gyo_object_fps_pvp_search_budget a|b|c|d [players] [budget bytes, 0: none] [frames]
//        (default 8 players, 2048 bytes, 2000 frames after 300 of warm-up)

#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "world/WorldTestSupport.hpp"

#include "object_fps_pvp/world/Search.hpp"

#include "engine/base/Trace.hpp"
#include "engine/net/NetService.hpp"
#include "engine/net/Replication.hpp"
#include "engine/net/ServerHost.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

struct Options {
    char scenario = 'a';
    std::size_t players = 8;
    std::uint32_t budget = 2048;
    int frames = 2000;
};
Options& Chosen() {
    static Options options;
    return options;
}
constexpr int kWarmup = 300;
constexpr int kForgetEvery = 45;
constexpr std::uint32_t kCrateSlots = 40;

// The Match's Systems timed: T1's three, and ReplicateOut (T2).
struct Timing {
    bool match = false;
    bool counting = false;
    std::vector<std::chrono::steady_clock::time_point> starts;
    std::vector<int> kinds;  // 0: not timed, 1: T1's, 2: ReplicateOut
    std::vector<std::string> names;
    double searchNs = 0, replicateNs = 0;
    std::map<std::string, double> bySystem;
};
Timing& Times() {
    static Timing timing;
    return timing;
}
int KindOf(const std::string& name) {
    if (name == "SearchItems" || name == "MoveItems" || name == "ShowPlayers") return 1;
    if (name == "ReplicateOut") return 2;
    return 0;
}
GYO::Engine::Base::TraceToken SpanBegin(std::string_view category, std::string_view name, std::string_view) noexcept {
    Timing& t = Times();
    std::string text(name);
    t.kinds.push_back(t.match && category == "kernel" ? KindOf(text) : 0);
    t.names.push_back(std::move(text));
    t.starts.push_back(std::chrono::steady_clock::now());
    return {t.starts.size(), 1, static_cast<std::uint32_t>(t.starts.size())};
}
void SpanEnd(GYO::Engine::Base::TraceToken, bool) noexcept {
    Timing& t = Times();
    const double elapsed = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t.starts.back()).count();
    if (t.kinds.back() == 1) t.searchNs += elapsed;
    if (t.kinds.back() == 2) t.replicateNs += elapsed;
    if (t.kinds.back() != 0 && t.counting) t.bySystem[t.names.back()] += elapsed;
    t.starts.pop_back();
    t.kinds.pop_back();
    t.names.pop_back();
}
void SpanError(GYO::Engine::Base::TraceToken, std::string_view, bool) noexcept {}
void SpanMark(std::string_view, bool) noexcept {}
std::size_t SpanPath(std::span<char>) noexcept { return 0; }
constexpr GYO::Engine::Base::TraceReceiver kReceiver{&SpanBegin, &SpanEnd, &SpanError, &SpanMark, &SpanPath};

void Report(const char* what, std::vector<double> values, const char* unit) {
    if (values.empty()) return;
    std::sort(values.begin(), values.end());
    double sum = 0;
    for (const double v : values) sum += v;
    std::printf("%s: n=%zu mean=%.1f %s p50=%.1f %s p99=%.1f %s max=%.1f %s\n", what, values.size(), sum / static_cast<double>(values.size()), unit,
                values[values.size() / 2], unit, values[values.size() * 99 / 100], unit, values.back(), unit);
}

// The shipped content and a crate: a holder of 40 pack slots that goes nowhere but the ground.
std::shared_ptr<const PW::GameContent> WithCrate() {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    sim::ItemDefinition crate;
    crate.id = "budget_crate";
    crate.slots = {"backpack"};
    for (std::uint32_t i = 1; i <= kCrateSlots; ++i) crate.container.push_back(sim::EquipmentSlot{"crate_" + std::to_string(i), "pack"});
    crate.ground.size = {0.6F, 0.5F, 0.6F};
    content->items.push_back(crate);
    return content;
}

// The ids the measurement gives the items it lays (the Match's own range is far below).
K::EntityId& NextItem() {
    static K::EntityId next = 7'000'001;
    return next;
}

K::EntityId LayCrate(K::World& match, const std::uint32_t crate, const std::uint32_t nails, const Math::Vec3 at) {
    const K::EntityId id = NextItem()++;
    match.Insert(id, PW::Item{crate});
    match.Insert(id, PW::OnGround{at, 0.0F});
    for (std::uint32_t slot = 1; slot <= kCrateSlots; ++slot) {
        const K::EntityId item = NextItem()++;
        match.Insert(item, PW::Item{nails});
        match.Insert(item, PW::ItemIn{id, slot});
        match.Insert(item, PW::Stack{1 + slot % 60});
    }
    return id;
}

std::uint64_t BytesTo(O::Product& match, const std::uint32_t connection) {
    return match.Buffer().Find<N::NetService>()->Server()->BytesSentTo(connection);
}

} // namespace

TEST_CASE("search budget") {
    const Options& options = Chosen();
    const auto content = WithCrate();
    const std::size_t players = options.scenario == 'd' ? 8 : options.players;
    std::map<std::uint64_t, std::vector<PW::CarriedItem>> carried;
    for (std::size_t i = 1; i <= players; ++i) carried[i] = {};
    const auto adjust = [budget = options.budget](PW::WorldOptions& world) { world.spawnBytesPerTick = budget; };
    Session session(static_cast<int>(players), static_cast<std::uint32_t>(players), 0, content, {}, 60, std::nullopt, content, Survival(), {}, carried, {},
                    adjust);
    K::World& match = session.Match();
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const std::uint32_t crate = *PW::FindItem(rules, "budget_crate");
    const std::uint32_t nails = *PW::FindItem(rules, "nail_ammo");
    // d: the items are there before the Clients join (the entry's spawns).
    std::vector<K::EntityId> crates;
    if (options.scenario == 'd') {
        for (int i = 0; i < 20; ++i) crates.push_back(LayCrate(match, crate, nails, {2.0F + 0.9F * static_cast<float>(i % 10), 0.0F, 8.0F + 0.9F * static_cast<float>(i / 10)}));
        for (int i = 0; i < 180; ++i) {
            const K::EntityId id = NextItem()++;
            match.Insert(id, PW::Item{nails});
            match.Insert(id, PW::OnGround{{1.5F + 0.4F * static_cast<float>(i % 30), 0.0F, 11.0F + 0.4F * static_cast<float>(i / 30)}, 0.0F});
            match.Insert(id, PW::Stack{10});
        }
    }
    // Run until each Client has every item on the ground (d: the entry's ticks counted from the first frame).
    const auto everyClientHasGround = [&] {
        const std::size_t lying = match.Keys<PW::OnGround>().size();
        for (std::size_t i = 0; i < players; ++i) {
            if (session.Client(i).Keys<PW::OnGround>().size() < lying) return false;
        }
        return true;
    };
    int entryFrames = -1;
    std::uint64_t entryBytes = 0;
    for (int frame = 0; frame < 600; ++frame) {
        session.Frame();
        if (options.scenario == 'd' && entryFrames < 0 && frame > 0 && everyClientHasGround()) {
            entryFrames = frame + 1;
            const std::vector<std::uint32_t> joined = session.match->Buffer().Find<N::NetService>()->Server()->ConnectionIds();
            if (!joined.empty()) entryBytes = BytesTo(*session.match, joined.front());
        }
        if (options.scenario != 'd' && frame >= 60) break;
    }
    std::vector<K::EntityId> ids;
    for (std::size_t i = 1; i <= players; ++i) ids.push_back(PlayerOf(match, i));
    for (const K::EntityId id : ids) REQUIRE(id != 0);
    if (options.scenario == 'a' || options.scenario == 'c') {
        for (int i = 0; i < 8; ++i) crates.push_back(LayCrate(match, crate, nails, {2.0F + 1.6F * static_cast<float>(i), 0.0F, 6.0F}));
    } else if (options.scenario == 'b') {
        crates.push_back(LayCrate(match, crate, nails, {6.0F, 0.0F, 6.0F}));
    }
    // Each player stands a step before its crate (b: all round the one), facing it.
    for (std::size_t i = 0; i < players; ++i) {
        PW::PlayerBody& body = *match.GetMut<PW::PlayerBody>(ids[i]);
        if (options.scenario == 'b') {
            const float angle = 6.2831853F * static_cast<float>(i) / static_cast<float>(players);
            body.feet = Math::Vec3{6.0F, 0.0F, 6.0F} + Math::Vec3{std::sin(angle), 0.0F, std::cos(angle)} * 0.9F;
        } else if (options.scenario == 'c') {
            body.feet = match.Get<PW::OnGround>(crates[i % crates.size()])->position + Math::Vec3{0.0F, 0.0F, -0.9F};
        } else {
            body.feet = {2.0F + 1.0F * static_cast<float>(i), 0.0F, 4.0F};
        }
    }
    const bool searching = options.scenario == 'b' || options.scenario == 'c';
    if (searching) match.ResourceMut<PW::GameRules>()->tables.search.seconds = 1.0 / 64.0;
    session.Frames(30);

    const GYO::Engine::Base::TraceReceiver* previous = GYO::Engine::Base::SetTraceReceiver(&kReceiver);
    std::vector<double> searchUs, replicateUs, downBytes;
    std::vector<std::uint32_t> connections = session.match->Buffer().Find<N::NetService>()->Server()->ConnectionIds();
    std::vector<std::uint64_t> sent(connections.size(), 0);
    for (std::size_t c = 0; c < connections.size(); ++c) sent[c] = BytesTo(*session.match, connections[c]);
    std::uint64_t revealedCount = 0;
    for (int frame = 0; frame < kWarmup + options.frames; ++frame) {
        if (searching && frame % kForgetEvery == 0) {
            const std::uint64_t now = TickOf(match);
            for (std::size_t i = 0; i < players; ++i) {
                const K::EntityId holder = options.scenario == 'b' ? crates.front() : crates[i % crates.size()];
                *match.GetMut<PW::Searching>(ids[i]) = PW::Searching{holder, now + 1};
                match.GetMut<PW::Revealed>(ids[i])->items.clear();
            }
        }
        Timing& t = Times();
        t.searchNs = 0;
        t.replicateNs = 0;
        t.counting = frame >= kWarmup;
        t.match = true;
        REQUIRE(static_cast<bool>(session.match->RunFrame()));
        t.match = false;
        for (auto& client : session.clients) REQUIRE(static_cast<bool>(client->RunFrame()));
        for (auto& link : session.links) link.first.Advance();
        *session.clock += Ms(16);
        std::vector<std::uint64_t> grew(connections.size());
        for (std::size_t c = 0; c < connections.size(); ++c) {
            const std::uint64_t now = BytesTo(*session.match, connections[c]);
            grew[c] = now - sent[c];
            sent[c] = now;
        }
        if (frame < kWarmup) continue;
        searchUs.push_back(t.searchNs / 1000.0);
        replicateUs.push_back(t.replicateNs / 1000.0);
        for (const std::uint64_t bytes : grew) downBytes.push_back(static_cast<double>(bytes));
        for (const K::EntityId id : ids) revealedCount += match.Get<PW::Revealed>(id)->items.size();
    }
    GYO::Engine::Base::SetTraceReceiver(previous);

    std::uint64_t deferred = 0;
    std::uint32_t longest = 0;
    for (const K::EntityId id : match.Keys<N::PeerLedger>()) {
        deferred += match.Get<N::PeerLedger>(id)->spawnsDeferred;
        longest = std::max(longest, match.Get<N::PeerLedger>(id)->longestSpawnWait);
    }
    std::printf("scenario=%c players=%zu budget=%u frames=%d warmup=%d items=%zu on the ground=%zu\n", options.scenario, players, options.budget,
                options.frames, kWarmup, match.Keys<PW::Item>().size(), match.Keys<PW::OnGround>().size());
    Report("T1 SearchItems+MoveItems+ShowPlayers per tick", searchUs, "us");
    Report("T2 ReplicateOut per tick", replicateUs, "us");
    for (const auto& [name, ns] : Times().bySystem) std::printf("  %s: mean %.1f us\n", name.c_str(), ns / 1000.0 / options.frames);
    Report("T4 downlink per Peer and tick", downBytes, "bytes");
    std::printf("revealed entries summed over the measured ticks=%llu\n", static_cast<unsigned long long>(revealedCount));
    std::printf("spawns deferred (all Peers, since the start)=%llu longest wait=%u ticks\n", static_cast<unsigned long long>(deferred), longest);
    if (options.scenario == 'd') {
        std::printf("T5 entry: every Client had every item on the ground after %d frames; the first Peer had been sent %llu bytes by then\n",
                    entryFrames, static_cast<unsigned long long>(entryBytes));
    }
}

int main(int argc, char** argv) {
    Options& options = Chosen();
    if (argc > 1) options.scenario = argv[1][0];
    if (argc > 2) options.players = static_cast<std::size_t>(std::strtoul(argv[2], nullptr, 10));
    if (argc > 3) options.budget = static_cast<std::uint32_t>(std::strtoul(argv[3], nullptr, 10));
    if (argc > 4) options.frames = std::atoi(argv[4]);
    if (std::string("abcd").find(options.scenario) == std::string::npos || options.players == 0 || options.frames <= 0) {
        std::printf("usage: gyo_object_fps_pvp_search_budget a|b|c|d [players] [budget bytes, 0: none] [frames]\n");
        return 2;
    }
    doctest::Context context;
    context.setOption("no-intro", true);
    return context.run();
}
