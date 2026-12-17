// C1 of the net channels declaration (docs/architecture/target/v2/net-channels-declaration.zh-Hant.md, section 6.1):
// the kinds a channel hands its messages out by, over a MemoryLink that loses, duplicates and delays datagrams in both
// directions (fixed seed, 1 000 messages a kind, every 20th one fragmented). The return direction loses too, so
// acknowledgements are lost and pieces already received are resent: the receiver's dedup is reached.
//
// Each kind is checked for what it promises and for the conservation of pieces:
//   pieces sent + pieces in injected duplicates = pieces handed out + pieces dropped (each reason) + pieces in losses.
#include <doctest/doctest.h>

#include <set>
#include <string>
#include <vector>

#include "NetTestSupport.hpp"
#include "engine/net/Connection.hpp"
#include "engine/net/MemoryLink.hpp"

namespace N = GYO::Engine::Net;
using namespace GYO::Test::Net;

namespace {

constexpr std::uint32_t kMessages = 1000;
constexpr std::uint32_t kPerRound = 5;
constexpr std::int64_t kRoundMs = 16;
constexpr int kMaxRounds = 4000;

std::size_t SizeOf(const std::uint32_t index) { return index % 20 == 19 ? 3000 : 16 + index % 40; }

struct Run final {
    std::vector<std::uint32_t> order;  // handed out on channel 0, as taken
    std::vector<std::uint64_t> lostPieces = std::vector<std::uint64_t>(2, 0);
    std::vector<std::uint64_t> duplicatePieces = std::vector<std::uint64_t>(2, 0);
    std::uint64_t wrongContent = 0;
    std::uint64_t unreadable = 0;
    N::ConnectionStats sender;
    N::ConnectionStats receiver;
    std::size_t senderPending = 0;
    std::size_t receiverPending = 0;
    std::uint64_t injectedLosses = 0;
    bool drained = false;
};

N::MemoryLinkImpairment Impaired() { return {2000, 1000, 2500, 3, 0}; }

// Sends kMessages on every channel of settings (the same messages), a to b, and takes what b hands out on channel 0.
Run RunChannels(const N::ConnectionSettings& settings, const std::uint64_t seed) {
    N::MemoryLinkSettings linkSettings;
    linkSettings.seed = seed;
    linkSettings.aToB = Impaired();
    linkSettings.bToA = Impaired();
    auto [linkA, linkB] = N::MemoryLink::Pair(linkSettings);
    Run run;
    linkA.SetInjectionObserver([&run](const N::MemoryLink::Injection kind, const std::span<const std::byte> datagram) {
        const auto summary = N::Connection::Inspect(datagram);
        if (!summary) {
            ++run.unreadable;
            return;
        }
        auto& pieces = kind == N::MemoryLink::Injection::Loss ? run.lostPieces : run.duplicatePieces;
        for (std::size_t c = 0; c < summary->piecesPerChannel.size() && c < pieces.size(); ++c) pieces[c] += summary->piecesPerChannel[c];
    });
    N::Connection a(settings);
    N::Connection b(settings);
    std::vector<std::byte> buffer(2048);
    auto receiveAll = [&buffer](N::Connection& to, N::MemoryLink& link, const N::NetTime now) {
        while (true) {
            auto received = link.Receive(buffer);
            REQUIRE(received.has_value());
            if (!received->has_value()) return;
            REQUIRE(to.Receive(std::span<const std::byte>(buffer).first((*received)->size), now).has_value());
        }
    };
    std::uint32_t next = 0;
    int round = 0;
    for (; round < kMaxRounds; ++round) {
        const N::NetTime now = Ms(round * kRoundMs);
        for (std::uint32_t i = 0; i < kPerRound && next < kMessages; ++i, ++next) {
            for (std::size_t c = 0; c < settings.channels.size(); ++c) REQUIRE(a.Send(c, NumberedMessage(next, SizeOf(next))).has_value());
        }
        for (const auto& datagram : a.Collect(now, {})) REQUIRE(linkA.Send(linkA.Remote(), datagram).has_value());
        for (const auto& datagram : b.Collect(now, {})) REQUIRE(linkB.Send(linkB.Remote(), datagram).has_value());
        linkA.Advance();
        receiveAll(b, linkB, now);
        receiveAll(a, linkA, now);
        for (std::size_t c = 0; c < settings.channels.size(); ++c) {
            while (auto message = b.Pop(c)) {
                const std::uint32_t index = IndexOf(*message);
                if (*message != NumberedMessage(index, SizeOf(index))) ++run.wrongContent;
                if (c == 0) run.order.push_back(index);
            }
        }
        if (next == kMessages && a.PendingPieces() == 0 && b.PendingPieces() == 0 && linkA.InFlightToSelf() == 0 &&
            linkB.InFlightToSelf() == 0) {
            run.drained = true;
            break;
        }
    }
    run.sender = a.Stats();
    run.receiver = b.Stats();
    run.senderPending = a.PendingPieces();
    run.receiverPending = b.PendingPieces();
    run.injectedLosses = linkA.Outgoing().injectedLosses;
    MESSAGE("rounds=" << round << " handed_out=" << run.order.size());
    return run;
}

Run RunKind(const N::ChannelKind kind, const std::uint64_t seed) {
    N::ConnectionSettings settings;
    settings.connectionId = 7;
    settings.channels = {{kind, 0}};
    return RunChannels(settings, seed);
}

std::uint64_t Dropped(const N::ChannelStats& stats, const N::DropReason reason) { return stats.piecesDropped[static_cast<std::size_t>(reason)]; }

// The conservation of one channel's pieces, printed whatever the result.
void CheckConservation(const Run& run, const std::size_t channel) {
    const auto& out = run.sender.channels[channel];
    const auto& in = run.receiver.channels[channel];
    std::uint64_t dropped = 0;
    std::string reasons;
    for (std::size_t r = 0; r < N::kDropReasonCount; ++r) {
        dropped += in.piecesDropped[r];
        reasons += std::string(" ") + N::ToString(static_cast<N::DropReason>(r)) + "=" + std::to_string(in.piecesDropped[r]);
    }
    MESSAGE("channel " << channel << ": pieces_sent=" << out.piecesSent << " in_duplicates=" << run.duplicatePieces[channel]
                       << " handed_out=" << in.piecesDelivered << " in_losses=" << run.lostPieces[channel] << " |" << reasons);
    CHECK(run.unreadable == 0);
    CHECK_MESSAGE(out.piecesSent + run.duplicatePieces[channel] == in.piecesDelivered + dropped + run.lostPieces[channel],
                  "pieces sent + in duplicates == handed out + dropped + in losses");
}

bool StrictlyIncreasing(const std::vector<std::uint32_t>& order) {
    for (std::size_t i = 1; i < order.size(); ++i) {
        if (order[i] <= order[i - 1]) return false;
    }
    return true;
}

} // namespace

TEST_CASE("channelkind: UnorderedReliable hands out every message exactly once, not waiting for a missing one") {
    const Run run = RunKind(N::ChannelKind::UnorderedReliable, 0xC1A0001u);
    REQUIRE_MESSAGE(run.drained, "[nch-c1-drained] every message is acknowledged and taken within the rounds");
    CHECK(run.injectedLosses > 0);
    const std::set<std::uint32_t> seen(run.order.begin(), run.order.end());
    CHECK_MESSAGE(run.order.size() == kMessages, "every message handed out once (no duplicate)");
    CHECK_MESSAGE(seen.size() == kMessages, "every message handed out");
    std::uint64_t overtaken = 0;
    for (std::size_t i = 1; i < run.order.size(); ++i) overtaken += run.order[i] < run.order[i - 1] ? 1 : 0;
    MESSAGE("handed out before an older one: " << overtaken);
    CHECK_MESSAGE(overtaken > 0, "a message is handed out before an older missing one arrives");
    CHECK(run.wrongContent == 0);
    CHECK(run.senderPending == 0);
    CHECK(Dropped(run.receiver.channels[0], N::DropReason::DuplicateMessage) > 0);
    CHECK_MESSAGE(Dropped(run.receiver.channels[0], N::DropReason::DecodeFailed) == 0, "[nch-c1-dedup] a piece received again is a duplicate");
    CheckConservation(run, 0);
}

TEST_CASE("channelkind: SequencedUnreliable never hands out an older message") {
    const Run run = RunKind(N::ChannelKind::SequencedUnreliable, 0xC1A0002u);
    REQUIRE_MESSAGE(run.drained, "[nch-c1-drained] every message is acknowledged and taken within the rounds");
    CHECK_MESSAGE(StrictlyIncreasing(run.order), "the ids handed out only increase");
    CHECK(!run.order.empty());
    CHECK(run.wrongContent == 0);
    CHECK_MESSAGE(Dropped(run.receiver.channels[0], N::DropReason::Superseded) > 0, "an older message arriving late is dropped as Superseded");
    CheckConservation(run, 0);
}

TEST_CASE("channelkind: SequencedReliable never hands out an older message, and always the newest") {
    const Run run = RunKind(N::ChannelKind::SequencedReliable, 0xC1A0003u);
    REQUIRE_MESSAGE(run.drained, "[nch-c1-drained] every message is acknowledged and taken within the rounds");
    CHECK_MESSAGE(StrictlyIncreasing(run.order), "the ids handed out only increase");
    REQUIRE(!run.order.empty());
    CHECK_MESSAGE(run.order.back() == kMessages - 1, "the newest message sent is handed out");
    CHECK_MESSAGE(run.senderPending == 0, "every piece sent is acknowledged: the sender holds nothing");
    CHECK(run.wrongContent == 0);
    CheckConservation(run, 0);
}

TEST_CASE("channelkind: OrderedReliable still hands out every message in order") {
    const Run run = RunKind(N::ChannelKind::OrderedReliable, 0xC1A0004u);
    REQUIRE_MESSAGE(run.drained, "[nch-c1-drained] every message is acknowledged and taken within the rounds");
    bool inOrder = run.order.size() == kMessages;
    for (std::size_t i = 0; inOrder && i < run.order.size(); ++i) inOrder = run.order[i] == i;
    CHECK(inOrder);
    CHECK(run.senderPending == 0);
    CheckConservation(run, 0);
}

TEST_CASE("channelkind: each channel resends after its own delay") {
    // Datagrams carried by hand: what is lost is what the test does not deliver.
    N::ConnectionSettings settings;
    settings.connectionId = 7;
    settings.channels = {{N::ChannelKind::OrderedReliable, 0}, {N::ChannelKind::OrderedReliable, 0}, {N::ChannelKind::SequencedReliable, 0}};
    settings.channels[0].resendMinDelay = Ms(400);
    settings.channels[1].resendMinDelay = Ms(100);
    settings.channels[2].resendFactor = 3.0;
    N::Connection a(settings);
    N::Connection b(settings);
    auto piecesOn = [](const std::vector<std::vector<std::byte>>& datagrams) {
        std::vector<std::uint32_t> pieces(3, 0);
        for (const auto& datagram : datagrams) {
            const auto summary = N::Connection::Inspect(datagram);
            REQUIRE(summary.has_value());
            for (std::size_t c = 0; c < summary->piecesPerChannel.size() && c < pieces.size(); ++c) pieces[c] += summary->piecesPerChannel[c];
        }
        return pieces;
    };
    // One round trip of 100 ms on channel 2 gives the RTT.
    REQUIRE(a.Send(2, NumberedMessage(0, 8)).has_value());
    for (const auto& datagram : a.Collect(Ms(0), {})) REQUIRE(b.Receive(datagram, Ms(50)).has_value());
    for (const auto& datagram : b.Collect(Ms(50), {})) REQUIRE(a.Receive(datagram, Ms(100)).has_value());
    REQUIRE(a.SmoothedRtt() == Ms(100));
    // One message on each channel, all lost.
    for (std::size_t c = 0; c < 3; ++c) REQUIRE(a.Send(c, NumberedMessage(1, 8)).has_value());
    REQUIRE((piecesOn(a.Collect(Ms(1000), {})) == std::vector<std::uint32_t>{1, 1, 1}));
    // Channel 1: max(1.5 x 100, 100) = 150 ms; channel 2: 3 x 100 = 300 ms; channel 0: 400 ms.
    CHECK_MESSAGE((piecesOn(a.Collect(Ms(1149), {})) == std::vector<std::uint32_t>{0, 0, 0}), "nothing is due before 150 ms");
    CHECK_MESSAGE((piecesOn(a.Collect(Ms(1150), {})) == std::vector<std::uint32_t>{0, 1, 0}), "channel 1 resends after its 150 ms");
    CHECK_MESSAGE((piecesOn(a.Collect(Ms(1299), {})) == std::vector<std::uint32_t>{0, 0, 0}), "channel 2 waits 3 x RTT");
    CHECK_MESSAGE((piecesOn(a.Collect(Ms(1300), {})) == std::vector<std::uint32_t>{0, 1, 1}), "channel 2 resends after its resendFactor x RTT");
    CHECK_MESSAGE((piecesOn(a.Collect(Ms(1400), {})) == std::vector<std::uint32_t>{1, 0, 0}), "channel 0 resends after its 400 ms floor");
}

TEST_CASE("channelkind: SequencedUnreliable hands out a newer message while older ones fill the reassembly") {
    // Datagrams carried by hand. Two fragmented messages each arrive with one piece only, filling the reassembly
    // (maxPendingFragmented 2); a newer whole message is handed out, and they are dropped behind it.
    N::ConnectionSettings settings;
    settings.connectionId = 7;
    settings.channels = {{N::ChannelKind::SequencedUnreliable, 0}};
    settings.maxPendingFragmented = 2;
    N::Connection a(settings);
    N::Connection b(settings);
    auto now = Ms(0);
    for (std::uint32_t i = 0; i < 2; ++i) {
        REQUIRE(a.Send(0, NumberedMessage(i, 3000)).has_value());
        const auto datagrams = a.Collect(now, {});
        REQUIRE(datagrams.size() > 1);
        REQUIRE(b.Receive(datagrams.front(), now).has_value());
        now += Ms(16);
    }
    REQUIRE(!b.Pop(0).has_value());
    REQUIRE(a.Send(0, NumberedMessage(2, 16)).has_value());
    for (const auto& datagram : a.Collect(now, {})) REQUIRE(b.Receive(datagram, now).has_value());
    const auto handed = b.Pop(0);
    REQUIRE_MESSAGE(handed.has_value(), "[nch-c1-seq-newest-wins] the newer whole message is handed out");
    CHECK(*handed == NumberedMessage(2, 16));
    CHECK_MESSAGE(Dropped(b.Stats().channels[0], N::DropReason::BufferFull) == 1, "[nch-c1-seq-newest-wins] the oldest gives way");
    CHECK_MESSAGE(Dropped(b.Stats().channels[0], N::DropReason::Superseded) == 1, "[nch-c1-seq-newest-wins] the other is superseded");
}
