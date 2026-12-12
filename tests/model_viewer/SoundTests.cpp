// The sounds of the events: their times are the game's (games/object_fps_pvp ClientWorld's reload sound and
// present::StartOf, written out below as the expected values), and SoundPlayback sends each round once.
#include "TestSupport.hpp"

#include "model_viewer/Sounds.hpp"

#include <chrono>
#include <cmath>
#include <vector>

using namespace model_viewer;
using namespace model_viewer_tests;
namespace Time = GYO::Engine::Time;

namespace {

ModelEvents WithSounds() {
    ModelEvents events;
    events.clips.push_back({.model = "/a.fbx",
                            .clip = "Reload",
                            .events = {{.seconds = 0.4, .name = "quiet"}, {.seconds = 1.887, .name = "magazine_in"}}});
    events.sounds.push_back({.event = "magazine_in", .sound = {.sound = "/in.wav", .syncSeconds = 0.33, .gain = 0.8}});
    return events;
}

struct Sent final {
    std::size_t event;
    Time::TimePoint at;
    std::uint32_t clipOffset;
};

struct Record final : SoundSink {
    std::vector<Sent> plays;
    int stops = 0;
    void Play(const ScheduledSound& sound, const SoundStart start) override {
        plays.push_back({sound.event, start.at, start.clipOffset});
    }
    void StopAll(Time::TimePoint) override { ++stops; }
};

Time::Duration Wall(const double seconds) {
    return std::chrono::duration_cast<Time::Duration>(std::chrono::duration<double>(seconds));
}

} // namespace

TEST_CASE("A sound starts where the game starts it") {
    const ModelEvents events = WithSounds();
    const float duration = 2.5F; // the clip's, as the model holds it
    for (const double speed : {1.0, 0.75, 2.0}) {
        const auto schedule = ScheduleSounds(events, events.clips[0], duration, speed);
        REQUIRE(schedule.size() == 1);
        CHECK(schedule[0].event == 1);
        CHECK(schedule[0].sound == "/in.wav");
        CHECK(schedule[0].gain == 0.8F);
        // ClientWorld: span = the reload's wall length, eventAt = start + span * magazineInSeconds / Duration(), with
        // magazineInSeconds and Duration() floats; StartOf: the sound starts syncSeconds (a float) before eventAt.
        const double span = static_cast<double>(duration) / speed;
        const float magazineInSeconds = 1.887F;
        const float syncSeconds = 0.33F;
        const double eventAt = span * magazineInSeconds / static_cast<double>(duration);
        CHECK(Bits(schedule[0].offsetSeconds) == Bits(eventAt - static_cast<double>(syncSeconds)));
    }
    CHECK(ScheduleSounds(events, events.clips[0], duration, 0.0).empty());
    CHECK(ScheduleSounds(events, events.clips[0], 0.0, 1.0).empty());
}

TEST_CASE("A sound whose start has passed joins part way through, as the game's ClipFrameAt") {
    const Time::TimePoint now = Time::MonotonicClock::now();
    const SoundStart ahead = StartOf(now + Wall(0.25), now);
    CHECK(ahead.at == now + Wall(0.25));
    CHECK(ahead.clipOffset == 0);
    const SoundStart late = StartOf(now - Wall(0.5), now);
    CHECK(late.at == now);
    CHECK(late.clipOffset == static_cast<std::uint32_t>(std::round(0.5 * 48000.0)));
}

TEST_CASE("Each round of a playing clip sends its sounds once; a seek starts over") {
    const ModelEvents events = WithSounds();
    const auto schedule = ScheduleSounds(events, events.clips[0], 2.5, 1.0);
    SoundPlayback playback;
    Record sink;
    const Time::TimePoint now = Time::MonotonicClock::now();
    const SoundClock clock{.playing = true, .loop = false, .speed = 1.0, .seconds = 0.0, .durationSeconds = 2.5};
    playback.Update(sink, schedule, 1, clock, now, Wall(0.1));
    REQUIRE(sink.plays.size() == 1);
    CHECK(sink.plays[0].at == now + Wall(schedule[0].offsetSeconds));
    SoundClock later = clock;
    later.seconds = 0.5;
    playback.Update(sink, schedule, 1, later, now + Wall(0.5), Wall(0.1));
    CHECK(sink.plays.size() == 1); // on course: nothing more

    SoundClock seek = clock;
    seek.seconds = 1.6; // the sound was due at 1.557: 43 ms late, joined part way through
    playback.Update(sink, schedule, 1, seek, now + Wall(1.0), Wall(0.1));
    CHECK(sink.stops == 1);
    REQUIRE(sink.plays.size() == 2);
    CHECK(sink.plays[1].clipOffset > 0);

    seek.seconds = 2.2; // due 0.64 s ago: left out
    playback.Update(sink, schedule, 1, seek, now + Wall(2.0), Wall(0.1));
    CHECK(sink.plays.size() == 2);
}

TEST_CASE("A looping clip has the next round sent ahead; pausing stops, a clamped end rings out") {
    const ModelEvents events = WithSounds();
    const auto schedule = ScheduleSounds(events, events.clips[0], 2.5, 1.0);
    SoundPlayback playback;
    Record sink;
    const Time::TimePoint now = Time::MonotonicClock::now();
    SoundClock clock{.playing = true, .loop = true, .speed = 1.0, .seconds = 0.0, .durationSeconds = 2.5};
    playback.Update(sink, schedule, 1, clock, now, Wall(0.1));
    REQUIRE(sink.plays.size() == 2); // this round and the next
    CHECK(sink.plays[1].at - sink.plays[0].at == Wall(2.5));
    clock.seconds = 0.1;
    clock.wrapped = true;
    playback.Update(sink, schedule, 1, clock, now + Wall(2.6), Wall(0.1));
    CHECK(sink.plays.size() == 3); // one more round ahead

    clock.playing = false;
    playback.Update(sink, schedule, 1, clock, now + Wall(2.7), Wall(0.1));
    CHECK(sink.stops == 1);

    Record ringing;
    SoundPlayback clamped;
    SoundClock end{.playing = true, .loop = false, .speed = 1.0, .seconds = 0.0, .durationSeconds = 2.5};
    clamped.Update(ringing, schedule, 1, end, now, Wall(0.1));
    end.playing = false;
    end.seconds = 2.5;
    clamped.Update(ringing, schedule, 1, end, now + Wall(2.5), Wall(0.1));
    CHECK(ringing.stops == 0);
}
