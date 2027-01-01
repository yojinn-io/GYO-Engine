// How a monster comes to notice whom it sees (sim/Noticing.hpp; pvp-monster-notice declaration 6.1: N1, N2, N4), without a
// World. What it does of it is world/MonsterNoticeTests.cpp's.
#include <doctest/doctest.h>

#include "object_fps_pvp/sim/Noticing.hpp"

#include <cstdint>
#include <numbers>
#include <optional>

namespace {
using namespace object_fps_pvp::sim;

constexpr float kDegree = std::numbers::pi_v<float> / 180.0F;
constexpr std::uint64_t kNanos = 15'625'000;  // 64 steps a second

Sight Eyes() {
    return {.zones = {{120.0F, 0.0F, 8.0F, 0.4, 2.0}, {220.0F, 1.0F, 4.0F, 0.8, 1.6}}, .crouchScale = 3.0F, .waryAt = 0.4F, .forgetSeconds = 5.0, .loseSeconds = 1.0};
}

// One player looked at every tenth of a second.
struct Eyeing {
    Sight sight = Eyes();
    Notice notice;
    LookTime time{.tick = 640, .stepNanos = kNanos, .passedSeconds = 0.1};
    // Thinks so many times; seconds as SecondsToNotice's.
    void Looks(const int times, const std::optional<double> seconds) {
        for (int i = 0; i < times; ++i) {
            time.tick += 7;
            Look(notice, sight, seconds ? std::optional(InView{seconds}) : std::nullopt, time);
        }
    }
    // How it has him in view right behind it, as far off as it sees.
    [[nodiscard]] std::optional<InView> Behind() const { return ViewAt(sight, notice, time, 8.0F, std::numbers::pi_v<float>, false); }
    [[nodiscard]] bool Remembers() const { return Behind() && !Behind()->seconds; }
    void LooksAway(const int times) {
        for (int i = 0; i < times; ++i) {
            time.tick += 7;
            Look(notice, sight, Behind(), time);
        }
    }
};
} // namespace

TEST_CASE("PvP noticing: how long it takes goes by the zone: near, far and between; of two the quicker; outside of all never; crouched longer") {
    const Sight sight = Eyes();
    const auto takes = [&](const float metres, const float degrees, const bool crouched = false) {
        return SecondsToNotice(sight, metres, degrees * kDegree, crouched).value_or(-1.0);
    };
    CHECK_MESSAGE(takes(0.0F, 0.0F) == doctest::Approx(0.4), "[mn-zone] its near end");
    CHECK_MESSAGE(takes(8.0F, 0.0F) == doctest::Approx(2.0), "[mn-zone] its far end");
    CHECK_MESSAGE(takes(6.0F, 0.0F) == doctest::Approx(1.6), "[mn-zone] between");
    CHECK_MESSAGE(takes(4.0F, 59.0F) == doctest::Approx(1.2), "[mn-zone-quicker] 1.6 in the other");
    CHECK_MESSAGE(takes(1.0F, 90.0F) == doctest::Approx(0.8), "[mn-zone] a zone counts from its own near end");
    CHECK_MESSAGE(takes(2.5F, 90.0F) == doctest::Approx(1.2), "[mn-zone]");
    CHECK_MESSAGE(takes(4.0F, 109.0F) == doctest::Approx(1.6), "[mn-zone]");
    CHECK_MESSAGE(takes(8.1F, 0.0F) == -1.0, "[mn-zone-out] too far");
    CHECK_MESSAGE(takes(5.0F, 61.0F) == -1.0, "[mn-zone-out] too far aside for the far one");
    CHECK_MESSAGE(takes(2.0F, 111.0F) == -1.0, "[mn-zone-out] and for both");
    CHECK_MESSAGE(takes(0.9F, 90.0F) == -1.0, "[mn-zone-out] nearer than it begins");
    CHECK_MESSAGE(takes(6.0F, 0.0F, true) == doctest::Approx(4.8), "[mn-crouched]");
    Sight quicker = sight;
    quicker.zones[1] = {220.0F, 0.0F, 4.0F, 0.1, 0.1};
    CHECK_MESSAGE(SecondsToNotice(quicker, 4.0F, 0.0F, false).value_or(-1.0) == doctest::Approx(0.1), "[mn-zone-quicker] whichever is written first");
    CHECK_MESSAGE(TakesTime(sight), "[mn-at-once]");
    const Sight atOnce{.zones = {{360.0F, 0.0F, 20.0F}}};
    CHECK_MESSAGE(!TakesTime(atOnce), "[mn-at-once]");
    CHECK_MESSAGE(SecondsToNotice(atOnce, 19.0F, 3.0F, true).value_or(-1.0) == 0.0, "[mn-at-once] crouched too");
    // Near it at once, and farther off after a while: the one sight takes both.
    Eyeing both;
    both.sight.zones.push_back({360.0F, 0.0F, 1.5F});
    CHECK_MESSAGE(TakesTime(both.sight), "[mn-mixed]");
    const std::optional<double> close = SecondsToNotice(both.sight, 1.4F, std::numbers::pi_v<float>, true);
    REQUIRE(close == std::optional(0.0));
    both.Looks(1, close);
    CHECK_MESSAGE(both.notice.certain, "[mn-mixed]");
    CHECK_MESSAGE(!SecondsToNotice({}, 0.0F, 0.0F, false), "[mn-blind]");
}

TEST_CASE("PvP noticing: in view it grows surer until it is certain, out of view it forgets; certain it stays for a while, then is only wary") {
    Eyeing one;
    one.Looks(9, 1.0);
    CHECK_MESSAGE(!one.notice.certain, "[mn-grow] nine tenths");
    CHECK_MESSAGE(one.notice.share == doctest::Approx(0.9F), "[mn-grow]");
    one.Looks(1, 1.0);
    CHECK_MESSAGE(one.notice.certain, "[mn-certain]");
    const std::uint64_t seen = one.time.tick;
    CHECK(one.notice.seenTick == seen);
    // 64 steps out of view, of which it thinks every seventh.
    one.Looks(9, std::nullopt);
    CHECK_MESSAGE(one.notice.certain, "[mn-lose] 63 steps");
    one.Looks(1, std::nullopt);
    CHECK_MESSAGE(!one.notice.certain, "[mn-lose] a second");
    CHECK_MESSAGE(one.notice.share == 0.4F, "[mn-lose] wary of him still");
    // In view again it wants the rest alone.
    Eyeing again = one;
    again.Looks(5, 1.0);
    CHECK(!again.notice.certain);
    again.Looks(1, 1.0);
    CHECK_MESSAGE(again.notice.certain, "[mn-lose] 0.6 more");
    // Else 0.4 of it is gone in 2 of the 5 seconds.
    one.Looks(19, std::nullopt);
    CHECK_MESSAGE(!Forgotten(one.notice, one.sight, one.time), "[mn-forget]");
    one.Looks(2, std::nullopt);
    CHECK_MESSAGE(Forgotten(one.notice, one.sight, one.time), "[mn-forget]");
    // Seen again before a second is over it was certain all the time.
    Eyeing kept;
    kept.Looks(10, 1.0);
    kept.Looks(8, std::nullopt);
    kept.Looks(1, 2.0);
    kept.Looks(8, std::nullopt);
    CHECK_MESSAGE(kept.notice.certain, "[mn-keep] counted from when it saw him last");
}

TEST_CASE("PvP noticing: one it has turned from it keeps in view for so long from when it last faced him, hidden meanwhile or not; lost, no longer") {
    Eyeing one;
    one.sight.turnedAwaySeconds = 0.5;
    one.Looks(9, 1.0);
    CHECK_MESSAGE(!one.Remembers(), "[mk-certain] not before it is certain of him");
    // Certain at the next, it faces him for longer than it keeps him.
    one.Looks(11, 1.0);
    // Of 32 steps, 28 and 35.
    Eyeing hidden = one;
    one.LooksAway(4);
    CHECK_MESSAGE(one.Remembers(), "[mk-keeps] 28 steps after it last faced him");
    one.LooksAway(1);
    CHECK_MESSAGE(!one.Remembers(), "[mk-over]");
    CHECK_MESSAGE(one.notice.certain, "[mk-over] and it has lose_seconds yet");
    hidden.Looks(5, std::nullopt);
    CHECK_MESSAGE((hidden.notice.certain && !hidden.Remembers()), "[mk-hidden]");
    Eyeing lost = hidden;
    lost.sight.turnedAwaySeconds = 5.0;
    CHECK_MESSAGE(lost.Remembers(), "[mk-lost]");
    lost.Looks(5, std::nullopt);
    CHECK_MESSAGE((!lost.notice.certain && !lost.Remembers()), "[mk-lost] before the time is over");
    // Of a brain that does not say it.
    Eyeing unsaid;
    unsaid.Looks(10, 1.0);
    CHECK_MESSAGE((unsaid.notice.certain && !unsaid.Remembers()), "[mk-unsaid]");
}

TEST_CASE("PvP noticing: who struck it lately it is certain of once it has them in view, not before, and not later") {
    Eyeing struck;
    struck.notice.struckTick = struck.time.tick;
    struck.Looks(3, std::nullopt);
    CHECK_MESSAGE(!struck.notice.certain, "[mn-struck] out of view");
    CHECK_MESSAGE(!Forgotten(struck.notice, struck.sight, struck.time), "[mn-struck] remembered, though it has noticed nothing else");
    Eyeing later = struck;
    struck.Looks(1, 6.0);
    CHECK_MESSAGE(struck.notice.certain, "[mn-struck]");
    // 5 s are 320 steps: 45 thoughts of seven steps are 315.
    later.Looks(42, std::nullopt);
    CHECK_MESSAGE(StruckLately(later.notice, later.sight, later.time), "[mn-struck-over] 315 steps");
    later.Looks(1, std::nullopt);
    CHECK_MESSAGE(!StruckLately(later.notice, later.sight, later.time), "[mn-struck-over]");
    CHECK_MESSAGE(Forgotten(later.notice, later.sight, later.time), "[mn-struck-over]");
    later.Looks(1, 6.0);
    CHECK_MESSAGE(!later.notice.certain, "[mn-struck-over] as anybody");
    // In the first seconds of a World too: never is not lately.
    Eyeing first;
    first.time.tick = 1;
    first.Looks(1, 6.0);
    CHECK_MESSAGE(!first.notice.certain, "[mn-never-struck]");
}
