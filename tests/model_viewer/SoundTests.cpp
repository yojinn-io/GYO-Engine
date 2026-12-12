// The sounds of the events: their times are the game's (games/object_fps_pvp ClientWorld's reload sound and
// present::StartOf, written out below as the expected values), and SoundPlayback sends each round's once.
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

namespace {

// The preview's timing in the tests: a quarter second ahead, 100 ms late at most.
SoundTiming Timing(const std::size_t most = 256) {
    return {.horizon = Wall(0.25), .lateness = Wall(0.1), .mostPerUpdate = most};
}

SoundSchedule Scheduled(const ModelEvents& events, const double duration) {
    return {.sounds = ScheduleSounds(events, events.clips[0], duration, 1.0), .version = 1};
}

PlaybackClock Playing(const double duration, const bool loop, const double seconds) {
    return {.durationSeconds = duration, .speed = 1.0, .loop = loop, .playing = true, .seconds = seconds};
}

// An event at 0.1 s whose sound meets it 0.33 s in: the sound starts before the clip does.
ModelEvents Leading() {
    ModelEvents events;
    events.clips.push_back({.model = "/a.fbx", .clip = "Reload", .events = {{.seconds = 0.1, .name = "in"}}});
    events.sounds.push_back({.event = "in", .sound = {.sound = "/in.wav", .syncSeconds = 0.33, .gain = 1.0}});
    return events;
}

} // namespace

TEST_CASE("Each round sends its sounds once, when they come within the horizon; a seek starts over") {
    const ModelEvents events = WithSounds();
    const SoundSchedule schedule = Scheduled(events, 2.5);
    const double offset = schedule.sounds.at(0).offsetSeconds; // 1.557 s
    SoundPlayback playback;
    Record sink;
    const Time::TimePoint now = Time::MonotonicClock::now();
    playback.Update(sink, schedule, Playing(2.5, false, 0.0), now, Timing());
    CHECK(sink.plays.empty()); // not yet within the horizon
    playback.Update(sink, schedule, Playing(2.5, false, 1.4), now + Wall(1.4), Timing());
    REQUIRE(sink.plays.size() == 1);
    CHECK(sink.plays[0].at == now + Wall(offset));
    CHECK(sink.plays[0].clipOffset == 0);
    playback.Update(sink, schedule, Playing(2.5, false, 1.5), now + Wall(1.5), Timing());
    CHECK(sink.plays.size() == 1); // on course: nothing more

    // The sound was due at 1.557: a seek to 1.6 is 43 ms late, joined part way through; to 2.2, left out.
    playback.Update(sink, schedule, Playing(2.5, false, 1.6), now + Wall(3.0), Timing());
    CHECK(sink.stops == 1);
    REQUIRE(sink.plays.size() == 2);
    CHECK(sink.plays[1].clipOffset > 0);
    playback.Update(sink, schedule, Playing(2.5, false, 2.2), now + Wall(5.0), Timing());
    CHECK(sink.stops == 2);
    CHECK(sink.plays.size() == 2);
}

TEST_CASE("A sound that starts before the clip is joined part way through when the clip plays from its start") {
    const ModelEvents events = Leading();
    const double duration = 2.5;
    const SoundSchedule schedule = Scheduled(events, duration);
    SoundPlayback playback;
    Record sink;
    const Time::TimePoint now = Time::MonotonicClock::now();
    playback.Update(sink, schedule, Playing(duration, false, 0.0), now, Timing());
    REQUIRE(sink.plays.size() == 1);
    CHECK(sink.plays[0].at == now);
    // The game at the reload's start (ClientWorld, present::ClipFrameAt): eventAt = start + span * 0.1F / duration,
    // and the sound is (0.33F + now - eventAt) seconds in, in frames, rounded.
    const double eventAt = duration * static_cast<double>(0.1F) / duration;
    const double frames = std::round((static_cast<double>(0.33F) - eventAt) * 48000.0);
    CHECK(sink.plays[0].clipOffset == static_cast<std::uint32_t>(frames));

    // A seek into the clip past the lateness does not replay it.
    playback.Update(sink, schedule, Playing(duration, false, 0.5), now + Wall(2.0), Timing());
    CHECK(sink.plays.size() == 1);
}

TEST_CASE("A looping clip sends later rounds on time, a leading sound before its round; pausing stops") {
    const ModelEvents events = Leading();
    const SoundSchedule schedule = Scheduled(events, 2.5);
    const double offset = schedule.sounds.at(0).offsetSeconds; // -0.23 s
    SoundPlayback playback;
    Record sink;
    const Time::TimePoint now = Time::MonotonicClock::now();
    playback.Update(sink, schedule, Playing(2.5, true, 0.0), now, Timing());
    REQUIRE(sink.plays.size() == 1); // the first round's, joined
    playback.Update(sink, schedule, Playing(2.5, true, 2.2), now + Wall(2.2), Timing());
    REQUIRE(sink.plays.size() == 2); // the second round's, ahead of that round
    CHECK(sink.plays[1].at == now + Wall(2.5 + offset));
    CHECK(sink.plays[1].clipOffset == 0);
    playback.Update(sink, schedule, Playing(2.5, true, 0.1), now + Wall(2.6), Timing());
    CHECK(sink.stops == 0); // across the loop's seam, on course
    CHECK(sink.plays.size() == 2);

    PlaybackClock paused = Playing(2.5, true, 0.2);
    paused.playing = false;
    playback.Update(sink, schedule, paused, now + Wall(2.7), Timing());
    CHECK(sink.stops == 1);
}

TEST_CASE("A clamped clip at its end rings out; the rest pose stops") {
    const ModelEvents events = Leading();
    const SoundSchedule schedule = Scheduled(events, 2.5);
    const Time::TimePoint now = Time::MonotonicClock::now();
    Record ringing;
    SoundPlayback clamped;
    clamped.Update(ringing, schedule, Playing(2.5, false, 0.0), now, Timing());
    PlaybackClock end = Playing(2.5, false, 2.5);
    end.playing = false;
    clamped.Update(ringing, schedule, end, now + Wall(2.5), Timing());
    CHECK(ringing.stops == 0);

    Record stopped;
    SoundPlayback rest;
    rest.Update(stopped, schedule, Playing(2.5, false, 0.0), now, Timing());
    PlaybackClock none; // the rest pose: no clip, nothing playing
    none.loop = false;
    rest.Update(stopped, {.sounds = {}, .version = 2}, none, now + Wall(0.1), Timing());
    CHECK(stopped.stops == 1);
}

TEST_CASE("However far a sound leads, one update sends no more than the most it may") {
    ModelEvents events = Leading();
    events.sounds[0].sound.syncSeconds = 1000.0;
    const SoundSchedule schedule = Scheduled(events, 0.05);
    SoundPlayback playback;
    Record sink;
    const Time::TimePoint now = Time::MonotonicClock::now();
    playback.Update(sink, schedule, Playing(0.05, true, 0.0), now, Timing(3));
    CHECK(sink.plays.size() == 3);
    playback.Update(sink, schedule, Playing(0.05, true, 0.01), now + Wall(0.01), Timing(3));
    CHECK(sink.plays.size() <= 6);
}
