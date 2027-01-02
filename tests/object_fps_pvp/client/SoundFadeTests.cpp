// Two volumes of one sound that move at a time, sent to the mixer in legs (client/SoundFades.hpp).
#include <doctest/doctest.h>

#include "client/SoundFades.hpp"

#include <chrono>
#include <cmath>
#include <optional>

namespace PC = object_fps_pvp::client;
namespace TM = GYO::Engine::Time;
using namespace std::chrono_literals;

namespace {

constexpr TM::TimePoint kStart{100s};

PC::SoundFade Fade(const float from, const float to, const TM::Duration after, const TM::Duration lasts) {
    return {.from = from, .to = to, .begins = kStart + after, .lasts = lasts};
}

} // namespace

TEST_CASE("client: sound fades: with one that moves there is one leg, as long as it has left") {
    const PC::SoundFade place = Fade(0.0F, 0.5F, 0s, 1500ms);
    const PC::SoundFade whole{.from = 1.0F, .to = 1.0F};
    for (const TM::Duration passed : {TM::Duration{0s}, TM::Duration{600ms}}) {
        const PC::SoundLeg leg = PC::NextLeg(place, whole, kStart + passed);
        CHECK_MESSAGE((leg.to == 0.5F && leg.lasts == 1500ms - passed && !leg.next), "[pvp-sound-legs] one");
    }
    const PC::SoundLeg done = PC::NextLeg(place, whole, kStart + 3s);
    CHECK_MESSAGE((done.to == 0.5F && done.lasts == 0s && !done.next), "[pvp-sound-legs] none moves");
    const PC::SoundLeg both = PC::NextLeg(place, Fade(1.0F, 0.5F, 500ms, 1s), kStart + 500ms);
    CHECK_MESSAGE((both.to == 0.25F && both.lasts == 1s && !both.next), "[pvp-sound-legs] both end at a time");
}

TEST_CASE("client: sound fades: with two that move the first leg is to where the first of them ends") {
    // A cutscene takes it to nothing in 10 s; at 4 s of it the player goes into a house.
    const PC::SoundFade cutscene = Fade(1.0F, 0.0F, 0s, 10s);
    const PC::SoundFade house = Fade(1.0F, 0.3F, 4s, 1500ms);
    const PC::SoundLeg first = PC::NextLeg(house, cutscene, kStart + 4s);
    CHECK_MESSAGE((first.to == doctest::Approx(0.3 * 0.45) && first.lasts == 1500ms && first.next == kStart + 5500ms), "[pvp-sound-legs] two: " << first.to);
    const PC::SoundLeg rest = PC::NextLeg(house, cutscene, *first.next);
    CHECK_MESSAGE((rest.to == 0.0F && rest.lasts == 4500ms && !rest.next), "[pvp-sound-legs] the rest");
}

TEST_CASE("client: sound fades: what the legs make of two that move stays by their product, also where a third comes") {
    PC::SoundFade place = Fade(1.0F, 0.3F, 4s, 1500ms);
    const PC::SoundFade cutscene = Fade(1.0F, 0.0F, 0s, 10s);
    // As the mixer carries a leg out, from what it was at when it was sent.
    PC::SoundFade sent = Fade(1.0F, 0.0F, 0s, 10s);
    std::optional<TM::TimePoint> next = kStart + 4s;
    float last = sent.At(kStart + 4s);
    for (TM::TimePoint now = kStart + 4s; now <= kStart + 10s; now += 10ms) {
        // Out of the house again before it is done.
        const bool isOut = now == kStart + 5s;
        if (isOut) place = {.from = place.At(now), .to = 1.0F, .begins = now, .lasts = 1500ms};
        if (isOut || (next && now >= *next)) {
            const PC::SoundLeg leg = PC::NextLeg(place, cutscene, now);
            sent = {.from = sent.At(now), .to = leg.to, .begins = now, .lasts = leg.lasts};
            next = leg.next;
        }
        const float heard = sent.At(now);
        CHECK_MESSAGE(std::abs(heard - place.At(now) * cutscene.At(now)) < 0.05F, "[pvp-sound-legs-near] " << heard);
        CHECK_MESSAGE(std::abs(heard - last) < 0.02F, "[pvp-sound-legs-near] no jump");
        if (now < kStart + 9900ms) CHECK_MESSAGE(heard > 0.0F, "[pvp-sound-legs-near] not silent before the cutscene has it so");
        last = heard;
    }
    CHECK_MESSAGE(last == 0.0F, "[pvp-sound-legs-near] silent when it is over");
}
