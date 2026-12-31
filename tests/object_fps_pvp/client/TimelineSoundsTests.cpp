// The sounds of a timeline's segments, as the mixer plays them out (show-mechanism declaration S-8 to S-10): sent frame by
// frame, rendered block by block with the anchor off by a little each time, as an audio device calls.
#include <doctest/doctest.h>

#include "client/TimelineSounds.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Log.hpp"
#include "engine/timeline/Timeline.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace AU = GYO::Engine::Audio;
namespace PC = object_fps_pvp::client;
namespace TL = GYO::Engine::Timeline;
namespace TM = GYO::Engine::Time;

constexpr double kRate = AU::kSampleRate;
// What "even" is at gain 1: its samples are all the same, so what is heard is the gain.
constexpr int kFull = 10000;

AU::Clip ClipOf(const double seconds, const bool even) {
    std::vector<std::int16_t> samples(static_cast<std::size_t>(seconds * kRate));
    // Not even: no two places near each other alike, so that a sound a sample off is another.
    for (std::size_t i = 0; i < samples.size(); ++i) samples[i] = static_cast<std::int16_t>(even ? kFull : static_cast<int>(i * 7919 % 16001) - 8000);
    auto clip = AU::Clip::Make(std::move(samples), 1, AU::kSampleRate);
    REQUIRE(clip.has_value());
    return std::move(clip).value();
}

TL::Segment Piece(const float start, const float end, const float offset = 0.0F, std::string payload = "effects", std::string asset = "even") {
    TL::Segment segment;
    segment.start = start;
    segment.end = end;
    segment.offset = offset;
    segment.payload = std::move(payload);
    segment.asset = std::move(asset);
    return segment;
}

// A timeline of one sound track, played from a time on. What is heard is by the clock, which begins at 0 as it does.
class Heard final {
public:
    explicit Heard(TL::Segments segments, const PC::SoundFades& fades = {}, const double framesPerSecond = 60.0)
        : perFrame_(1.0 / framesPerSecond), sounds_(&submitter_, fades) {
        Becomes(std::move(segments));
        settings_.groups = std::vector<object_fps_pvp::present::SoundSettings::Group>{{"effects", 1.0F}, {"music", 0.5F}};
    }
    // Another timeline in its place.
    Heard& Becomes(TL::Segments segments) {
        TL::TimelineData data;
        data.duration = 10.0F;
        data.tracks.push_back({std::string(PC::kTimelineSoundTrack), "sky", std::move(segments)});
        auto made = TL::Timeline::Make(std::move(data));
        REQUIRE(made.has_value());
        timeline_ = std::make_unique<TL::Timeline>(std::move(made).value());
        return *this;
    }

    // The timeline is at this time now, and goes on from there.
    Heard& At(const double time) {
        ahead_ = time - clock_;
        Follow(true);
        return *this;
    }
    // As many frames as go into it.
    Heard& For(const double seconds) {
        const auto frames = std::lround(seconds / perFrame_);
        for (long i = 0; i < frames; ++i) Frame(perFrame_);
        return *this;
    }
    // One frame that long.
    Heard& Frame(const double seconds) {
        clock_ += seconds;
        Render();
        Follow(true);
        return *this;
    }
    // Held, with the clock going on.
    Heard& Pause() {
        Follow(false);
        return *this;
    }
    Heard& LetGo() {
        sounds_.LetGo(Now());
        return *this;
    }

    // At a second of the clock (what is sent then is heard after the mixer's delay).
    [[nodiscard]] double Gain(const double second) const { return static_cast<double>(heard_.at(Index(second))) / kFull; }
    // The seconds in which it is neither silent nor at that gain.
    [[nodiscard]] double Between(const double from, const double to, const double gain = 1.0) const {
        const auto partly = [&](const std::int16_t sample) { return std::abs(sample) > 1 && std::abs(sample - gain * kFull) > 1.0; };
        return static_cast<double>(std::count_if(heard_.begin() + Index(from), heard_.begin() + Index(to), partly)) / kRate;
    }
    // The furthest the gain moves within a thousandth of a second: 1 is a click, 0.05 a fade of 0.02 s.
    [[nodiscard]] double Steepest() const {
        int most = 0;
        for (std::size_t i = 48; i < heard_.size(); ++i) most = std::max(most, std::abs(heard_[i] - heard_[i - 48]));
        return static_cast<double>(most) / kFull;
    }
    // How many sounds were begun.
    [[nodiscard]] std::uint64_t Plays() const { return mixer_.Stats().submitted; }
    // Whether that place of the clip "places" is what is heard then, at gain 1, give or take the anchors' being off.
    [[nodiscard]] bool IsAt(const double second, const double place) const {
        const auto sample = [](const std::ptrdiff_t i) { return static_cast<int>(i * 7919 % 16001) - 8000; };
        const std::ptrdiff_t first = std::lround(place * kRate);
        for (std::ptrdiff_t off = -200; off <= 200; ++off) {
            bool same = first + off >= 0;
            for (std::ptrdiff_t i = 0; i < 4 && same; ++i) same = heard_.at(static_cast<std::size_t>(Index(second) + i)) == sample(first + off + i);
            if (same) return true;
        }
        return false;
    }
    void Loaded(const bool are) { areLoaded_ = are; }
    [[nodiscard]] std::vector<std::int16_t> Until(const double second) const { return {heard_.begin(), heard_.begin() + Index(second)}; }

private:
    static constexpr std::size_t kBlock = 512;
    static std::ptrdiff_t Index(const double second) {
        return std::lround((second + std::chrono::duration<double>(AU::MixerConfig{}.scheduleDelay).count()) * kRate);
    }
    static TM::TimePoint Moment(const double second) {
        return TM::TimePoint{} + std::chrono::hours(1) + std::chrono::duration_cast<TM::Duration>(std::chrono::duration<double>(second));
    }
    [[nodiscard]] TM::TimePoint Now() const { return Moment(clock_); }
    [[nodiscard]] float Time() const { return static_cast<float>(clock_ + ahead_); }

    void Follow(const bool goesOn) {
        const PC::SoundMoment at{.name = "test", .timeline = timeline_.get(), .time = Time(), .goesOn = goesOn, .clock = clock_, .now = Now()};
        sounds_.Follow(at, settings_, [this](const std::string& asset) {
            const auto found = clips_.find(asset);
            return found != clips_.end() && areLoaded_ ? &found->second : nullptr;
        });
    }
    // The blocks a device has asked for by now, each a little early or late.
    void Render() {
        static constexpr std::array<double, 5> kOff{0.0, 0.0011, -0.0007, 0.0019, -0.0016};
        while (static_cast<double>(heard_.size()) < clock_ * kRate) {
            std::array<std::int16_t, 2 * kBlock> block{};
            mixer_.Render(GYO::Engine::Base::Span<std::int16_t>(block.data(), block.size()),
                          Moment(static_cast<double>(heard_.size()) / kRate + kOff[heard_.size() / kBlock % kOff.size()]));
            for (std::size_t i = 0; i < kBlock; ++i) heard_.push_back(block[2 * i]);
        }
    }

    AU::Mixer mixer_ = AU::Mixer::Create({}).value();
    AU::Submitter submitter_ = mixer_.CreateSubmitter().value();
    std::map<std::string, AU::Clip> clips_{
        {"even", ClipOf(4.0, true)}, {"even_1s", ClipOf(1.0, true)}, {"places", ClipOf(4.0, false)}};
    object_fps_pvp::present::SoundSettings settings_;
    std::unique_ptr<TL::Timeline> timeline_;
    bool areLoaded_ = true;
    std::vector<std::int16_t> heard_;
    double perFrame_;
    double clock_ = 0.0;
    double ahead_ = 0.0;
    PC::TimelineSounds sounds_;
};

// A frame late, and the anchors' being off.
constexpr double kLate = 0.02;

// So many seconds of a fade (doctest's Approx is no closer than its epsilon of 1, which is longer than most of them).
bool Lasts(const double seconds, const double expected) { return std::abs(seconds - expected) < 0.003; }

std::vector<std::string> told;
} // namespace

TEST_CASE("client: timeline sounds: an edge inside the file has a short fade, the file's own start and end have none") {
    Heard whole({Piece(1.0F, 2.0F, 0.0F, "effects", "even_1s")});
    whole.At(0.0).For(3.0);
    CHECK_MESSAGE(whole.Gain(0.98) == 0.0, "[show-fade-none] not before");
    CHECK_MESSAGE(whole.Gain(1.5) == 1.0, "[show-fade-none] as the file is");
    CHECK_MESSAGE(whole.Between(0.0, 2.9) == 0.0, "[show-fade-none]");
    CHECK_MESSAGE(whole.Gain(2.0 + kLate) == 0.0, "[show-fade-none] over");

    Heard cutOff({Piece(1.0F, 2.0F)});
    cutOff.At(0.0).For(3.0);
    CHECK_MESSAGE(cutOff.Between(0.0, 1.9) == 0.0, "[show-fade-end] it starts at once");
    CHECK_MESSAGE(Lasts(cutOff.Between(1.9, 2.9), 0.02), "[show-fade-end]");
    CHECK_MESSAGE((cutOff.Gain(1.97) == 1.0 && cutOff.Gain(2.003) == 0.0), "[show-fade-end] by its end");

    Heard inside({Piece(1.0F, 2.0F, 0.5F)});
    inside.At(0.0).For(3.0);
    CHECK_MESSAGE(Lasts(inside.Between(0.0, 1.5), 0.02), "[show-fade-start]");
    CHECK_MESSAGE(inside.Steepest() < 0.06, "[show-fade-start] nor does it click");

    Heard other({Piece(1.0F, 2.0F, 0.5F)}, {.edge = 0.1F});
    other.At(0.0).For(3.0);
    CHECK_MESSAGE(Lasts(other.Between(0.0, 1.5), 0.1), "[show-fade-start] as long as it is told");
    CHECK_MESSAGE(Lasts(other.Between(1.5, 2.9), 0.1), "[show-fade-end] as long as it is told");
}

TEST_CASE("client: timeline sounds: a segment begins with the first of its file, however late in a frame its start is") {
    for (const double rate : {60.0, 144.0}) {
        for (const float start : {1.0F, 1.003F, 1.0121F}) {
            CAPTURE(rate);
            CAPTURE(start);
            Heard heard({Piece(start, 2.0F, 0.0F, "effects", "places")}, {}, rate);
            const std::vector<std::int16_t> all = heard.At(0.0).For(1.5).Until(1.3);
            const auto first = std::ranges::find_if(all, [](const std::int16_t sample) { return sample != 0; });
            REQUIRE(all.end() - first > 2);
            CHECK_MESSAGE((first[0] == -8000 && first[1] == -81 && first[2] == 7838), "[show-onset]");
            CHECK_MESSAGE((heard.Gain(start - 0.004F) == 0.0 && heard.Gain(start + 0.004F) != 0.0), "[show-onset] at its time");
        }
    }
}

TEST_CASE("client: timeline sounds: at 30 frames a second, entered later than the mixer is in time for, it is there as soon as it can be") {
    Heard heard({Piece(1.0015F, 2.0F)}, {}, 30.0);
    heard.At(0.0).For(1.5);
    CHECK_MESSAGE((heard.Gain(0.999) == 0.0 && heard.Gain(1.01) > 0.1), "[show-onset-late] " << heard.Gain(1.01));
    Heard places({Piece(1.0015F, 2.0F, 0.0F, "effects", "places")}, {}, 30.0);
    places.At(0.0).For(1.5);
    CHECK_MESSAGE(places.IsAt(1.2, 0.1985), "[show-onset-late] and where it should be");
}

TEST_CASE("client: timeline sounds: another timeline in its place: the sounds of the one before fade away, its own are heard") {
    Heard heard({Piece(0.0F, 3.0F)});
    heard.At(0.0).For(1.0).Becomes({Piece(1.5F, 3.0F, 0.0F, "music")}).For(1.0);
    CHECK_MESSAGE((heard.Plays() == 2U && std::abs(heard.Gain(1.15) - 0.5) < 0.1 && heard.Gain(1.4) == 0.0 && heard.Gain(1.7) == 0.5), "[show-replaced]");
}

TEST_CASE("client: timeline sounds: the volume, the group and the fades of the payload; 0 is no fade") {
    Heard asked({Piece(1.0F, 3.0F, 0.5F, "music volume=1.5 in=0.5 out=0.25")});
    asked.At(0.0).For(4.0);
    constexpr double kWhole = 0.75;
    CHECK_MESSAGE(asked.Gain(2.0) == doctest::Approx(kWhole).epsilon(1e-3), "[show-fade-asked] the group's half of 1.5");
    CHECK_MESSAGE(std::abs(asked.Gain(1.25) - kWhole / 2) < 0.05, "[show-fade-asked] in");
    CHECK_MESSAGE(Lasts(asked.Between(0.0, 2.0, kWhole), 0.5), "[show-fade-asked] in");
    CHECK_MESSAGE(std::abs(asked.Gain(2.875) - kWhole / 2) < 0.05, "[show-fade-asked] out");
    CHECK_MESSAGE(Lasts(asked.Between(2.0, 3.9, kWhole), 0.25), "[show-fade-asked] out");
    CHECK_MESSAGE(asked.Gain(3.003) == 0.0, "[show-fade-asked] by its end");
    Heard none({Piece(1.0F, 2.0F, 0.5F, "effects in=0 out=0")});
    none.At(0.0).For(3.0);
    CHECK_MESSAGE((none.Gain(1.5) == 1.0 && none.Between(0.0, 2.9) == 0.0), "[show-fade-asked] none");
    // Longer than it lasts together: it still comes and goes without a click.
    Heard brief({Piece(1.0F, 1.4F, 0.0F, "effects in=0.3 out=0.3")});
    brief.At(0.0).For(3.0);
    CHECK_MESSAGE((brief.Gain(1.29) > 0.25 && brief.Gain(1.4 + kLate) == 0.0 && brief.Steepest() < 0.06), "[show-fade-brief] " << brief.Steepest());
    for (const char* const in : {"effects in=0.5", "effects in=1e30"}) {
        CAPTURE(in);
        Heard late({Piece(1.0F, 1.4F, 0.0F, in)});
        late.At(0.0).For(3.0);
        CHECK_MESSAGE((late.Gain(1.3) > 0.6 && late.Gain(1.4 + kLate) == 0.0 && late.Steepest() < 0.06), "[show-fade-long] it is heard: " << late.Gain(1.3));
    }
}

TEST_CASE("client: timeline sounds: joined part way through it plays from there, never with a click") {
    Heard joined({Piece(1.0F, 2.0F, 0.0F, "effects", "even_1s")});
    joined.At(1.5).For(1.0);
    CHECK_MESSAGE(Lasts(joined.Between(0.0, 0.4), 0.02), "[show-join]");
    CHECK_MESSAGE((joined.Gain(0.3) == 1.0 && joined.Gain(0.5 + kLate) == 0.0), "[show-join] the half that is left");
    Heard fading({Piece(1.0F, 3.0F, 0.0F, "effects in=1")});
    fading.At(1.5).For(1.0);
    CHECK_MESSAGE(Lasts(fading.Between(0.0, 0.9), 0.5), "[show-join] what is left of its fade in");
    Heard ending({Piece(1.0F, 3.0F, 0.0F, "effects out=1")});
    ending.At(2.5).For(0.8);
    CHECK_MESSAGE(ending.Gain(0.05) < 0.55, "[show-join] no louder than it would be by then: " << ending.Gain(0.05));
    CHECK_MESSAGE((ending.Gain(0.5 + kLate) == 0.0 && ending.Steepest() < 0.06), "[show-join] and down to nothing");
}

TEST_CASE("client: timeline sounds: a sound cut in two and not moved is the sound it was, to the sample") {
    for (const PC::SoundFades& fades : {PC::SoundFades{}, PC::SoundFades{.edge = 0.07F, .cut = 0.05F, .letGo = 0.11F}}) {
        for (const double rate : {30.0, 60.0, 144.0}) {
            const auto play = [&](TL::Segments segments) {
                Heard heard(std::move(segments), fades, rate);
                heard.At(0.0).For(4.0);
                return heard.Until(3.8);
            };
            const std::vector<std::int16_t> whole = play({Piece(0.5F, 3.0F, 0.25F, "effects", "places")});
            REQUIRE(std::ranges::count_if(whole, [](const std::int16_t sample) { return sample != 0; }) > 2.4 * kRate);
            // In the middle of a frame and at its edge, of a block and at its edge.
            for (const float seam : {0.6F, 1.0F, 1.0666667F, 1.507F, 2.0F, 2.9F}) {
                CAPTURE(fades.edge);
                CAPTURE(rate);
                CAPTURE(seam);
                CHECK_MESSAGE(play({Piece(0.5F, seam, 0.25F, "effects", "places"), Piece(seam, 3.0F, 0.25F + (seam - 0.5F), "effects", "places")}) == whole,
                              "[show-seam]");
            }
            CHECK_MESSAGE(play({Piece(0.5F, 1.2F, 0.25F, "effects", "places"), Piece(1.2F, 2.1F, 0.95F, "effects", "places"),
                                Piece(2.1F, 3.0F, 1.85F, "effects", "places")}) == whole,
                          "[show-seam] in three");
        }
    }
}

TEST_CASE("client: timeline sounds: the two of a cut may be of different volume; moved apart, or with a fade asked for, they are two sounds") {
    for (const float edge : {0.02F, 0.1F}) {
        CAPTURE(edge);
        Heard louder({Piece(0.5F, 1.5F, 0.0F, "effects volume=0.5"), Piece(1.5F, 2.5F, 1.0F)}, {.edge = edge});
        louder.At(0.0).For(3.0);
        CHECK_MESSAGE((louder.Gain(1.49) == 0.5 && louder.Gain(1.5 + edge + 0.005) == 1.0), "[show-seam-volume]");
        CHECK_MESSAGE(std::abs(louder.Gain(1.5 + edge / 2.0) - 0.75) < 0.1, "[show-seam-volume]");
        CHECK_MESSAGE(louder.Steepest() == doctest::Approx(0.5), "the premise: it starts at once, and only there is a step");
    }
    const auto quietestAtSeam = [](TL::Segments segments) {
        Heard heard(std::move(segments));
        heard.At(0.0).For(3.0);
        double quietest = 1.0;
        for (double second = 1.45; second < 1.55; second += 0.0005) quietest = std::min(quietest, heard.Gain(second));
        return quietest;
    };
    CHECK_MESSAGE(quietestAtSeam({Piece(0.5F, 1.5F), Piece(1.5F, 2.5F, 1.0F)}) == 1.0, "the premise: as one");
    CHECK_MESSAGE(quietestAtSeam({Piece(0.5F, 1.5F), Piece(1.5F, 2.5F, 1.1F)}) < 0.1, "[show-seam-moved] another place in the file");
    CHECK_MESSAGE(quietestAtSeam({Piece(0.5F, 1.5F), Piece(1.52F, 2.5F, 1.0F)}) == 0.0, "[show-seam-moved] a gap");
    CHECK_MESSAGE(quietestAtSeam({Piece(0.5F, 1.5F, 0.0F, "effects out=0.1"), Piece(1.5F, 2.5F, 1.0F)}) < 0.1, "[show-seam-moved] a fade out");
}

TEST_CASE("client: timeline sounds: a jump to near where it is leaves the sound alone; further, it goes on from the new place") {
    const auto jumped = [](const double by) {
        Heard heard({Piece(0.5F, 3.5F, 0.0F, "effects", "places")});
        heard.At(0.0).For(1.5);
        if (by != 0.0) heard.At(1.5 + by);
        return heard.For(1.0).Until(2.3);
    };
    const std::vector<std::int16_t> still = jumped(0.0);
    CHECK_MESSAGE((jumped(0.2) == still && jumped(-0.2) == still), "[show-jump-near]");
    CHECK_MESSAGE((jumped(0.4) != still && jumped(-0.4) != still), "[show-jump-far]");
    Heard away({Piece(0.5F, 1.8F, 0.0F, "effects in=0")});
    away.At(0.0).For(1.0);
    away.At(3.0).For(1.0);
    CHECK_MESSAGE((Lasts(away.Between(0.9, 1.9), 0.02) && away.Gain(1.0 + kLate + 0.02) == 0.0), "[show-jump-far] faded out shortly");
}

TEST_CASE("client: timeline sounds: a chain is one sound: over a seam by a jump or a frame that hangs, and from its middle") {
    const auto chain = [](std::string payload = "effects") {
        return TL::Segments{Piece(0.5F, 1.2F, 0.0F, payload, "places"), Piece(1.2F, 1.5F, 0.7F, payload, "places"), Piece(1.5F, 3.0F, 1.0F, payload, "places")};
    };
    Heard close(chain());
    close.At(0.0).For(1.1).At(1.3).For(0.1).At(1.25).For(1.0);
    CHECK_MESSAGE((close.Plays() == 1U && close.IsAt(1.9, 1.4)), "[show-chain-jump] a little, over a seam and back: it goes on as it was");
    Heard hung(chain());
    hung.At(0.0).For(1.0).Frame(0.75).For(2.0);
    CHECK_MESSAGE((hung.Plays() == 1U && hung.IsAt(2.5, 2.0)), "[show-chain-hang] over the whole middle segment");
    CHECK_MESSAGE(hung.Gain(3.0 + kLate) == 0.0, "[show-chain-hang] and it ends with the chain");
    Heard away(chain());
    away.At(0.0).For(0.75).At(2.25).For(0.7);
    CHECK_MESSAGE((away.Plays() == 2U && away.IsAt(1.0, 2.0)), "[show-chain-jump] far, over both seams: from the right place");
    Heard back(chain());
    back.At(0.0).For(2.0).At(0.75).For(1.0);
    CHECK_MESSAGE((back.Plays() == 2U && back.IsAt(2.5, 0.75)), "[show-chain-jump] back");
    Heard resumed(chain());
    resumed.At(1.3).For(0.3).Pause().At(1.6).For(0.6);
    CHECK_MESSAGE((resumed.Plays() == 2U && resumed.IsAt(0.7, 1.5)), "[show-chain-pause] from where it was held");
    // Loud over both seams, and back to what it was.
    Heard loud({Piece(0.5F, 1.2F, 0.0F, "effects volume=0.5"), Piece(1.2F, 1.5F, 0.7F, "effects volume=1"), Piece(1.5F, 3.0F, 1.0F, "effects volume=0.5")});
    loud.At(0.0).For(3.5);
    CHECK_MESSAGE((loud.Plays() == 1U && loud.Gain(1.0) == 0.5 && loud.Gain(1.4) == 1.0 && loud.Gain(1.7) == 0.5), "[show-chain-volume]");
}

TEST_CASE("client: timeline sounds: a fade out of seconds is begun once, and one that is joined in its middle is heard") {
    Heard whole({Piece(0.5F, 4.0F, 0.0F, "effects out=3")});
    whole.At(0.0).For(4.5);
    CHECK_MESSAGE(whole.Plays() == 1U, "[show-fade-once] " << whole.Plays());
    CHECK_MESSAGE((std::abs(whole.Gain(2.5) - 0.5) < 0.02 && whole.Gain(4.0 + kLate) == 0.0), "[show-fade-once]");
    Heard joined({Piece(0.5F, 4.0F, 0.0F, "effects out=3")});
    joined.At(2.5).For(2.0);
    CHECK_MESSAGE(joined.Plays() == 1U, "[show-fade-join] " << joined.Plays());
    CHECK_MESSAGE((std::abs(joined.Gain(0.06) - 0.5) < 0.02 && std::abs(joined.Gain(0.8) - 0.25) < 0.04), "[show-fade-join] as loud as it would be: " << joined.Gain(0.06));
    CHECK_MESSAGE((joined.Gain(1.5 + kLate) == 0.0 && joined.Steepest() < 0.06), "[show-fade-join] to its end");
    Heard over({Piece(0.5F, 4.0F, 0.0F, "effects out=3")});
    over.At(3.95).For(0.5);
    CHECK_MESSAGE(over.Plays() == 0U, "[show-fade-join] too little is left of it");
}

TEST_CASE("client: timeline sounds: one that is loaded late is joined once it is there") {
    Heard heard({Piece(0.5F, 3.0F, 0.0F, "effects", "places")});
    heard.Loaded(false);
    heard.At(0.0).For(1.0);
    CHECK_MESSAGE(heard.Plays() == 0U, "[show-loaded-late]");
    heard.Loaded(true);
    heard.For(1.0);
    CHECK_MESSAGE((heard.Plays() == 1U && heard.IsAt(1.5, 1.0)), "[show-loaded-late]");
}

TEST_CASE("client: timeline sounds: which segments are one chain") {
    const auto of = [](const TL::Segments& segments, const std::vector<std::uint32_t>& silent = {}) {
        std::vector<std::optional<object_fps_pvp::present::SegmentSound>> sounds(segments.size(), object_fps_pvp::present::SegmentSound{});
        for (const std::uint32_t segment : silent) sounds[segment].reset();
        return PC::ChainsOf(segments, sounds);
    };
    using Chains = std::vector<std::vector<std::uint32_t>>;
    CHECK_MESSAGE((of({Piece(2.0F, 3.0F, 2.0F), Piece(0.0F, 1.0F), Piece(0.5F, 1.5F, 0.0F, "effects", "places"), Piece(1.0F, 2.0F, 1.0F)}) == Chains{{1, 3, 0}, {2}}),
                  "[show-chains] by their times, whatever the order and what is between them");
    CHECK_MESSAGE((of({Piece(0.0F, 1.0F), Piece(1.0F, 2.0F, 1.0F), Piece(1.0F, 3.0F, 1.0F)}) == Chains{{0, 1}, {2}}), "[show-chains] of two, the first written");
    CHECK_MESSAGE((of({Piece(0.0F, 1.0F), Piece(1.0009F, 2.0F, 0.9992F)}) == Chains{{0, 1}}), "[show-chains] as near as a file writes it");
    CHECK_MESSAGE((of({Piece(0.0F, 1.0F), Piece(1.01F, 2.0F, 1.0F)}) == Chains{{0}, {1}}), "[show-chains] a gap");
    CHECK_MESSAGE((of({Piece(0.0F, 1.0F), Piece(1.0F, 2.0F, 1.01F)}) == Chains{{0}, {1}}), "[show-chains] another place in the file");
    CHECK_MESSAGE((of({Piece(0.0F, 1.0F), Piece(1.0F, 2.0F, 1.0F), Piece(2.0F, 3.0F, 2.0F)}, {1}) == Chains{{0}, {2}}), "[show-chains] the one between cannot be played");
}

TEST_CASE("client: timeline sounds: held or let go it fades away, over no more than is left of it; a cutscene's stops at once") {
    for (const bool held : {true, false}) {
        CAPTURE(held);
        const auto end = [&](Heard& heard) { held ? heard.Pause() : heard.LetGo(); };
        // (At 5 s it has nothing to play: the clock goes on without it.)
        Heard longer({Piece(0.5F, 3.0F)});
        longer.At(0.0).For(1.0);
        end(longer);
        longer.At(5.0).For(1.0);
        CHECK_MESSAGE(Lasts(longer.Between(0.9, 1.9), 0.3), "[show-let-go]");
        CHECK_MESSAGE((std::abs(longer.Gain(1.15) - 0.5) < 0.05 && longer.Gain(1.3 + kLate) == 0.0), "[show-let-go]");

        Heard nearEnd({Piece(0.5F, 1.1F)});
        nearEnd.At(0.0).For(1.0);
        end(nearEnd);
        nearEnd.At(5.0).For(1.0);
        CHECK_MESSAGE(Lasts(nearEnd.Between(0.9, 1.9), 0.1), "[show-let-go] what is left of it");

        Heard cutscene({Piece(0.5F, 3.0F)}, PC::kCutsceneFades);
        cutscene.At(0.0).For(1.0);
        end(cutscene);
        cutscene.At(5.0).For(1.0);
        CHECK_MESSAGE((cutscene.Between(0.0, 1.9) == 0.0 && cutscene.Gain(0.99) == 1.0 && cutscene.Gain(1.0 + kLate) == 0.0), "[show-let-go-cutscene]");
    }
}

TEST_CASE("client: timeline sounds: a frame that hangs over its end does not make it click") {
    Heard heard({Piece(0.5F, 1.5F, 0.5F)});
    heard.At(0.0).For(1.2).Frame(0.6).For(1.0);
    CHECK_MESSAGE(heard.Steepest() < 0.06, "[show-hang] " << heard.Steepest());
    CHECK_MESSAGE(heard.Gain(1.8 + kLate) == 0.0, "[show-hang]");
}

TEST_CASE("client: timeline sounds: a segment that cannot be played is told of once, which and why, and the others play") {
    told.clear();
    const auto before = GYO::Engine::Base::SetLogHandler([](const GYO::Engine::Base::LogMessage& message) noexcept { told.emplace_back(message.text); });
    TL::Segment faster = Piece(2.5F, 2.6F);
    faster.speed = 2.0F;
    Heard heard({Piece(0.5F, 1.0F, 0.0F, "effects loud"), Piece(1.0F, 1.5F, 0.0F, "effects", "nowhere"), Piece(2.0F, 2.5F), faster, Piece(2.6F, 2.7F, -1.0F), Piece(2.7F, 2.8F, 9.0F)});
    heard.At(0.0).For(1.6).At(0.0).For(3.0);
    GYO::Engine::Base::SetLogHandler(before);
    REQUIRE_MESSAGE(told.size() == 5U, "[show-payload-told] " << told.size());
    CHECK_MESSAGE((told[0].starts_with("the timeline test, track 1, segment 1 is not played: ") && told[0].find("loud") != std::string::npos), "[show-payload-told] " << told[0]);
    CHECK_MESSAGE((told[1].starts_with("the timeline test, track 1, segment 4 is not played: ") && told[1].find("speed") != std::string::npos), "[show-payload-told] " << told[1]);
    CHECK_MESSAGE((told[2].starts_with("the timeline test, track 1, segment 5 is not played: ") && told[2].find("before its sound") != std::string::npos), "[show-payload-told] " << told[2]);
    CHECK_MESSAGE((told[4].starts_with("the timeline test, track 1, segment 6 is not played: ") && told[4].find("is over") != std::string::npos), "[show-payload-told] " << told[4]);
    CHECK_MESSAGE((told[3].starts_with("the timeline test, track 1, segment 2 is not played: ") && told[3].find("nowhere") != std::string::npos), "[show-payload-told] " << told[3]);
    CHECK_MESSAGE(heard.Gain(1.6 + 2.25) == 1.0, "[show-payload-told] the third");
}
