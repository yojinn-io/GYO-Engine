// How a map's placed sounds are heard and which of them play (present/PlacedSounds.hpp).
#include <doctest/doctest.h>

#include "object_fps_pvp/present/PlacedSounds.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace object_fps_pvp::present;
using object_fps_pvp::data::PlacedSound;

namespace {

constexpr float kQuarter = std::numbers::pi_v<float> / 2;

PlacedSound At(const float x, const float z, const float fullWithin = 2.0F) {
    return {.at = {x, 0, z}, .clip = "radio", .volume = 1.0F, .fullWithin = fullWithin, .heardWithin = 10.0F};
}

} // namespace

TEST_CASE("PvP placed sounds: as loud as it is up close, then quieter all the way to nothing") {
    const PlacedSound sound = At(0, 0);
    CHECK((PlacedFalloff(sound, 0) == 1.0F && PlacedFalloff(sound, 2) == 1.0F));
    CHECK_MESSAGE(PlacedFalloff(sound, 6) == doctest::Approx(0.25), "[pvp-placed-falloff] half of the way");
    CHECK_MESSAGE((PlacedFalloff(sound, 10) == 0.0F && PlacedFalloff(sound, 500) == 0.0F), "[pvp-placed-falloff] no least gain");
    for (float metres = 2; metres < 10; metres += 0.1F) CHECK(PlacedFalloff(sound, metres + 0.1F) < PlacedFalloff(sound, metres));
    CHECK_MESSAGE((PlacedFalloff(At(0, 0, 0), 0) == 1.0F && PlacedFalloff(At(0, 0, 0), 0.1F) < 1.0F), "[pvp-placed-falloff] at once");
}

TEST_CASE("PvP placed sounds: from its side, and from no side on top of it") {
    // Yaw 0 looks along +Z; +X is to the right.
    const StereoGains right = PlacedGains(At(2, 0), {}, 0);
    CHECK_MESSAGE((right.left == doctest::Approx(0).epsilon(1e-6) && right.right == doctest::Approx(std::sqrt(2.0F))), "[pvp-placed-side]");
    const StereoGains turned = PlacedGains(At(2, 0), {}, kQuarter);
    CHECK_MESSAGE(turned.left == doctest::Approx(turned.right), "[pvp-placed-side] looked at");
    const StereoGains close = PlacedGains(At(0.1F, 0), {}, 0);
    CHECK_MESSAGE((close.right > close.left && close.right < close.left * 1.1F), "[pvp-placed-close] " << close.left << " " << close.right);
    const StereoGains on = PlacedGains(At(0, 0, 0), {}, 0);
    CHECK_MESSAGE((on.left == doctest::Approx(1) && on.right == doctest::Approx(1)), "[pvp-placed-close] at it, with no room about it");
    for (const float yaw : {0.0F, 0.5F, kQuarter}) {
        CHECK_MESSAGE(LoudnessOf(PlacedGains(At(6, 0), {}, yaw)) == doctest::Approx(0.25), "[pvp-placed-loudness] as loud whichever way one looks");
    }
}

TEST_CASE("PvP placed sounds: the loudest play, and one that plays gives way to a clearly louder one only") {
    using Chosen = std::vector<std::size_t>;
    const std::vector<PlacedCandidate> none{{0.2F, false}, {0.9F, false}, {0.0F, false}, {0.5F, false}};
    CHECK(LoudestPlaced(none, 2) == Chosen{1, 3});
    CHECK_MESSAGE((LoudestPlaced(none, 8) == Chosen{1, 3, 0}), "[pvp-placed-loudest] a silent one is not begun");
    CHECK(LoudestPlaced(none, 0).empty());
    CHECK_MESSAGE(LoudestPlaced(std::vector<PlacedCandidate>{{0.5F, true}, {0.6F, false}}, 1) == Chosen{0}, "[pvp-placed-stays]");
    CHECK_MESSAGE(LoudestPlaced(std::vector<PlacedCandidate>{{0.5F, true}, {0.7F, false}}, 1) == Chosen{1}, "[pvp-placed-stays] clearly louder");
    CHECK_MESSAGE(LoudestPlaced(std::vector<PlacedCandidate>{{0.625F, false}, {0.5F, true}}, 1) == Chosen{1}, "[pvp-placed-stays] just so");
    CHECK_MESSAGE(LoudestPlaced(std::vector<PlacedCandidate>{{0.0F, true}}, 1) == Chosen{0}, "[pvp-placed-stays] a little past where it is heard");
}

TEST_CASE("PvP placed sounds: one goes round by the time, however long the clock has run") {
    using namespace std::chrono_literals;
    CHECK(LoopFrameAt(0s, 4800, 48'000) == 0);
    CHECK(LoopFrameAt(50ms, 4800, 48'000) == 2400);
    CHECK(LoopFrameAt(1050ms, 4800, 48'000) == 2400);
    CHECK(LoopFrameAt(4s, 144'000, 48'000) == 48'000);
    // Ten years: the frames gone by times the nanoseconds of a second would be past 64 bits.
    CHECK_MESSAGE(LoopFrameAt(87'600h + 1s + 250ms, 144'000, 48'000) == 60'000, "[pvp-placed-clock]");
}
