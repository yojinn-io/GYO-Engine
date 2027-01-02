// The placed sounds as the mixer plays them (client/PlacedSounds.hpp), on a clock of the test's own: every sample is heard.
#include <doctest/doctest.h>

#include "client/PlacedSounds.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/Mixer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace PC = object_fps_pvp::client;
namespace TM = GYO::Engine::Time;

namespace {

using namespace std::chrono_literals;
using object_fps_pvp::data::PlacedSound;
using Plays = std::vector<std::uint64_t>;

constexpr int kLevel = 8'000;
constexpr TM::Duration kFrame = 10ms;
constexpr std::size_t kFrameSamples = AU::kSampleRate / 100;

AU::Clip ClipOf(const std::vector<std::int16_t>& samples) {
    auto clip = AU::Clip::Make(Base::ConstSpan<std::int16_t>(samples.data(), samples.size()), 1, AU::kSampleRate);
    REQUIRE(clip.has_value());
    return *clip;
}
AU::Clip Steady(const int level) { return ClipOf(std::vector<std::int16_t>(4800, static_cast<std::int16_t>(level))); }

AU::Mixer NewMixer() {
    auto mixer = AU::Mixer::Create({});
    REQUIRE(mixer.has_value());
    return std::move(mixer).value();
}
AU::Submitter SubmitterOf(AU::Mixer& mixer) {
    auto submitter = mixer.CreateSubmitter();
    REQUIRE(submitter.has_value());
    return std::move(submitter).value();
}

struct Heard final {
    std::vector<int> left;
    std::vector<int> right;
    [[nodiscard]] int BiggestStep() const {
        int step = 0;
        for (const auto* side : {&left, &right}) {
            for (std::size_t at = 1; at < side->size(); ++at) step = std::max(step, std::abs((*side)[at] - (*side)[at - 1]));
        }
        return step;
    }
};

// A map with the sounds, and one in it who looks along +Z from the origin.
struct Map final {
    struct Placed final {
        PlacedSound sound;
        std::optional<AU::Clip> clip;
    };
    std::vector<Placed> placed;
    PC::PlacedSounds::Ear ear;
    PC::PlacedSounds::Settings settings{.volume = 1.0F, .occludedGain = 0.25F, .most = 8};
    bool isWalled = false;
    bool isLeft = false;      // the player is in no map
    bool isListened = true;   // the audio device asks for more

    AU::Mixer mixer = NewMixer();
    PC::PlacedSounds sounds{SubmitterOf(mixer)};
    TM::TimePoint now{5s};

    void Place(const Math::Vec3 at, std::optional<AU::Clip> clip, const float volume = 1.0F) {
        placed.push_back({{.at = at, .clip = "a", .volume = volume, .fullWithin = 2.0F, .heardWithin = 10.0F}, std::move(clip)});
    }
    Heard Hear(const TM::Duration time) {
        Heard heard;
        for (TM::Duration passed{}; passed < time; passed += kFrame, now += kFrame) {
            sounds.Settle(now);
            if (!isLeft) Play();
            if (!isListened) continue;
            std::vector<std::int16_t> both(2 * kFrameSamples);
            mixer.Render(Base::Span<std::int16_t>(both.data(), both.size()), now);
            for (std::size_t at = 0; at < both.size(); at += 2) {
                heard.left.push_back(both[at]);
                heard.right.push_back(both[at + 1]);
            }
        }
        return heard;
    }
    // Which plays, by their order from 1, there were at the end of what was last heard.
    [[nodiscard]] Plays Playing() const {
        Plays playing;
        for (std::uint64_t play = 1; play <= 16; ++play) {
            if (mixer.PlayheadOf(AU::SoundHandle{(std::uint64_t{1} << 57) | play}).status != AU::Playhead::Status::NotPlaying) playing.push_back(play);
        }
        return playing;
    }

private:
    void Play() {
        std::vector<PC::PlacedSounds::Placed> all;
        for (std::size_t i = 0; i < placed.size(); ++i) {
            all.push_back({static_cast<std::uint32_t>(1201 + i), &placed[i].sound, placed[i].clip ? &*placed[i].clip : nullptr});
        }
        sounds.Play(all, ear, settings, [this](const Math::Vec3&) { return isWalled; }, now);
    }
};

} // namespace

TEST_CASE("client: placed sounds: one comes from nothing, at its volume times the whole's, and goes on over its end") {
    Map map;
    map.settings.volume = 0.5F;
    map.Place({0, 0, 1}, Steady(kLevel), 1.5F);
    const Heard coming = map.Hear(500ms);
    CHECK_MESSAGE((coming.left.front() == 0 && coming.BiggestStep() <= 8), "[pvp-placed-comes] no click: " << coming.BiggestStep());
    CHECK_MESSAGE(coming.left.back() == doctest::Approx(kLevel * 0.75).epsilon(0.02), "[pvp-placed-comes]");
    CHECK_MESSAGE(coming.left.back() == coming.right.back(), "[pvp-placed-comes] it is ahead");
    const Heard later = map.Hear(1s);
    CHECK_MESSAGE((later.BiggestStep() <= 8 && later.left.back() == doctest::Approx(kLevel * 0.75).epsilon(0.01)), "[pvp-placed-loop] well after its 0.1 s");
    CHECK_MESSAGE(map.Playing() == Plays{1}, "[pvp-placed-loop] one play");
}

TEST_CASE("client: placed sounds: one is louder the nearer, and not there from where it is not heard") {
    Map map;
    map.Place({0, 0, 20}, Steady(kLevel));
    CHECK(map.Hear(200ms).left.back() == 0);
    CHECK_MESSAGE(map.Playing().empty(), "[pvp-placed-near] too far away");
    int last = 0;
    for (const float at : {11.5F, 13.0F, 15.0F, 17.0F}) {
        map.ear.at.z = at;
        const Heard heard = map.Hear(1s);
        CHECK_MESSAGE(heard.left.back() > last, "[pvp-placed-near] at " << at);
        CHECK_MESSAGE(heard.BiggestStep() <= 8, "[pvp-placed-near] " << heard.BiggestStep());
        last = heard.left.back();
    }
    map.ear.at.z = 9.5F;
    CHECK(map.Hear(1s).left.back() == 0);
    CHECK_MESSAGE(map.Playing() == Plays{1}, "[pvp-placed-edge] a little past it, still the same play");
    map.ear.at.z = 17.0F;
    (void)map.Hear(1s);
    CHECK(map.Playing() == Plays{1});
    map.ear.at.z = 0;
    const Heard going = map.Hear(1s);
    CHECK_MESSAGE((going.BiggestStep() <= 8 && going.left.back() == 0), "[pvp-placed-goes] no click: " << going.BiggestStep());
    CHECK_MESSAGE(map.Playing().empty(), "[pvp-placed-goes]");
}

TEST_CASE("client: placed sounds: the sides change over as the head turns") {
    Map map;
    map.Place({2, 0, 0}, Steady(kLevel));
    const Heard before = map.Hear(1s);
    REQUIRE(before.right.back() > before.left.back() + kLevel);
    map.ear.yaw = std::numbers::pi_v<float>;
    const Heard after = map.Hear(100ms);
    CHECK_MESSAGE(after.left.back() > 4 * after.right.back(), "[pvp-placed-turn] " << after.left.back() << " " << after.right.back());
    CHECK_MESSAGE(after.BiggestStep() <= 8, "[pvp-placed-turn] no click: " << after.BiggestStep());
}

TEST_CASE("client: placed sounds: a wall between comes and goes gradually, and one begun behind it is never louder") {
    Map map;
    map.Place({0, 0, 1}, Steady(kLevel));
    SUBCASE("between as it plays") {
        (void)map.Hear(1s);
        map.isWalled = true;
        const int midway = map.Hear(150ms).left.back();
        CHECK_MESSAGE((midway > kLevel * 0.4 && midway < kLevel * 0.95), "[pvp-placed-wall] " << midway);
        CHECK_MESSAGE(map.Hear(500ms).left.back() == doctest::Approx(kLevel * 0.25).epsilon(0.02), "[pvp-placed-wall]");
        map.isWalled = false;
        CHECK_MESSAGE(map.Hear(1s).left.back() == doctest::Approx(kLevel).epsilon(0.01), "[pvp-placed-wall] and away");
    }
    SUBCASE("before it plays") {
        map.isWalled = true;
        const Heard heard = map.Hear(1s);
        CHECK_MESSAGE(std::ranges::max(heard.left) <= kLevel * 0.25 + 1, "[pvp-placed-wall] " << std::ranges::max(heard.left));
        CHECK(heard.left.back() == doctest::Approx(kLevel * 0.25).epsilon(0.01));
    }
}

TEST_CASE("client: placed sounds: of more than play at once, the loudest do") {
    Map map;
    for (int i = 1; i <= 10; ++i) map.Place({0, 0, 1}, Steady(1'000), 0.1F * static_cast<float>(i));
    const Heard heard = map.Hear(1s);
    CHECK_MESSAGE(heard.left.back() == doctest::Approx(100 * (3 + 4 + 5 + 6 + 7 + 8 + 9 + 10)).epsilon(0.01), "[pvp-placed-most]");
    CHECK_MESSAGE(map.Playing().size() == 8, "[pvp-placed-most]");
    map.settings.most = 0;
    CHECK_MESSAGE(map.Hear(1s).left.back() == 0, "[pvp-placed-most] none");
}

TEST_CASE("client: placed sounds: one come back to has gone on meanwhile") {
    std::vector<std::int16_t> rising(AU::kSampleRate);
    for (std::size_t at = 0; at < rising.size(); ++at) rising[at] = static_cast<std::int16_t>(at / 4);
    Map map;
    map.Place({0, 0, 1}, ClipOf(rising));
    // It is heard the mixer's delay after its time.
    const auto due = [&] { return std::fmod(std::chrono::duration<double>(map.now - AU::MixerConfig{}.scheduleDelay - TM::TimePoint{}).count(), 1.0) * 12'000; };
    // (apart from due(): of the sides of a comparison either may be first, and hearing moves the time on)
    const int first = map.Hear(1560ms).left.back();
    CHECK_MESSAGE(first == doctest::Approx(due()).epsilon(0.01), "[pvp-placed-time]");
    map.ear.at.z = 100;
    (void)map.Hear(730ms);
    CHECK(map.Playing().empty());
    map.ear.at.z = 0;
    const int back = map.Hear(1560ms).left.back();
    CHECK_MESSAGE(back == doctest::Approx(due()).epsilon(0.01), "[pvp-placed-time] back");
    CHECK(map.Playing() == Plays{2});
}

TEST_CASE("client: placed sounds: one that is not loaded waits, the others do not") {
    Map map;
    map.Place({0, 0, 1}, std::nullopt);
    map.Place({0, 0, 1}, Steady(1'000));
    CHECK_MESSAGE(map.Hear(1s).left.back() == doctest::Approx(1'000).epsilon(0.01), "[pvp-placed-loading]");
    map.placed.front().clip = Steady(kLevel);
    CHECK_MESSAGE(map.Hear(1s).left.back() == doctest::Approx(kLevel + 1'000).epsilon(0.01), "[pvp-placed-loading] there now");
}

TEST_CASE("client: placed sounds: a map that is left goes quiet, also where the mixer had no room to be told") {
    Map map;
    map.Place({0, 0, 1}, Steady(kLevel));
    (void)map.Hear(1s);
    SUBCASE("told at once") {}
    SUBCASE("no room") {
        // The mixer takes nothing in while nobody listens: a change a frame fills what it holds of them.
        map.isListened = false;
        (void)map.Hear(kFrame * AU::MixerConfig{}.queueCapacity);
        map.sounds.Leave();
        map.isLeft = true;
        (void)map.Hear(50ms);
        REQUIRE_MESSAGE(map.mixer.Stats().gainsDroppedQueueFull > 0, "the premise: there was no room");
        map.isListened = true;
    }
    map.sounds.Leave();
    map.isLeft = true;
    const Heard going = map.Hear(500ms);
    CHECK_MESSAGE((going.BiggestStep() <= 8 && going.left.back() == 0), "[pvp-placed-leave] no click: " << going.BiggestStep());
    CHECK_MESSAGE(map.Playing().empty(), "[pvp-placed-leave]");
    map.isLeft = false;
    CHECK_MESSAGE(map.Hear(1s).left.back() == doctest::Approx(kLevel).epsilon(0.01), "[pvp-placed-leave] entered again");
    CHECK(map.Playing() == Plays{2});
}
