#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"
#include "model_viewer/Playback.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The sounds of a clip's events in the preview, timed as the game times them (games/object_fps_pvp: the event at
// its share of the clip's wall length, the sound's sync point on it, a sound whose start has passed joined part way
// through). The formula is the viewer's own copy of the game's.
namespace model_viewer {

struct ScheduledSound final {
    std::size_t event = 0;   // the index in the clip's events
    std::string sound;       // the sound file, as the document holds it
    float gain = 1.0F;
    double offsetSeconds = 0.0; // after the clip's start, in wall time; negative when the sound leads the clip
};

// When the sound of an event starts, in wall seconds after its clip's start: the event at its share of the clip's wall
// length, less the sync seconds. durationSeconds and speed are above 0.
[[nodiscard]] double StartsAfter(double eventSeconds, double syncSeconds, double durationSeconds, double speed) noexcept;

// When each event's sound starts for a clip of durationSeconds played at speed (clip seconds per wall second): the
// event at its share of the clip's wall length (wall length * seconds / duration), less the sound's sync seconds,
// both as the float the game holds them in.
// Events without a sound are left out; none at all for a speed or a duration that is not above 0. In the order of the
// clip's events.
[[nodiscard]] std::vector<ScheduledSound> ScheduleSounds(const ModelEvents& events, const ClipEvents& clip,
                                                         double durationSeconds, double speed);

// Where and from which frame a sound due at `due` starts when sent at `now`: at due from its first frame, or, once
// due has passed, now and that far into the sound (frames at the mixer's rate, rounded, at most 2^32 - 1).
struct SoundStart final {
    GYO::Engine::Time::TimePoint at{};
    std::uint32_t clipOffset = 0;
};
[[nodiscard]] SoundStart StartOf(GYO::Engine::Time::TimePoint due, GYO::Engine::Time::TimePoint now) noexcept;

// Where a scheduled sound goes: the preview's mixer, or a test's record.
class SoundSink {
public:
    virtual ~SoundSink() = default;
    virtual void Play(const ScheduledSound& sound, SoundStart start) = 0;
    // Ends every sound sent so far, now.
    virtual void StopAll(GYO::Engine::Time::TimePoint now) = 0;
};

// The sounds of the clip shown, and a new version for each change of them.
struct SoundSchedule final {
    std::vector<ScheduledSound> sounds;
    std::uint64_t version = 0;
};

// How the preview sends its sounds.
struct SoundTiming final {
    GYO::Engine::Time::Duration horizon;  // sounds due this far ahead are sent (the mixer holds them till due)
    GYO::Engine::Time::Duration lateness; // a seek does not replay a sound due longer ago than this
    std::size_t mostPerUpdate = 0;        // the most sounds one Update sends (the mixer's queue)
};

// The sounds of a clip as it plays. A course starts when the clip starts playing at a point (a play, a seek, a change
// of speed, loop or schedule): what was sent is stopped and each sound is sent once per round of the clip, when it is
// due within the horizon. As the game's StartOf: in the round a course starts with, a sound whose start lies before
// that round is joined part way through at once; a sound due longer than `lateness` before the course started (a seek
// into the middle) is left out. A looping clip's later rounds have their sounds sent on time, before the round when
// they lead it. Pausing stops; a clamped clip that reached its end lets its sounds ring out.
class SoundPlayback final {
public:
    void Update(SoundSink& sink, const SoundSchedule& schedule, const PlaybackClock& clock,
                GYO::Engine::Time::TimePoint now, const SoundTiming& timing);
    // Stops what was sent; the next Update starts a course.
    void Stop(SoundSink& sink, GYO::Engine::Time::TimePoint now);

private:
    // Whether the clock is where this course has it at now.
    [[nodiscard]] bool OnCourse(const SoundSchedule& schedule, const PlaybackClock& clock,
                                GYO::Engine::Time::TimePoint now) const;
    void Send(SoundSink& sink, const SoundSchedule& schedule, const PlaybackClock& clock,
              GYO::Engine::Time::TimePoint now, const SoundTiming& timing);

    bool course_ = false;
    std::uint64_t version_ = 0;
    double speed_ = 0.0;
    bool loop_ = false;
    GYO::Engine::Time::TimePoint start_{};     // when the clip's 0 of the course's first round is
    GYO::Engine::Time::TimePoint sentUntil_{}; // sounds due before this are sent
};

// The mixer the preview plays on (the viewer gives it to sdl_audio): a few sounds at once and no schedule delay, so a
// play and a stop take effect in the block that takes them.
[[nodiscard]] GYO::Engine::Audio::MixerConfig PreviewMixerConfig() noexcept;

// The preview's sink: the sounds loaded by path (LoadSound), played through the mixer's submitter. A sound not
// loaded is not played. Without a submitter (no mixer in the Product) nothing plays. All members on one thread.
class PreviewSounds final : public SoundSink {
public:
    explicit PreviewSounds(std::optional<GYO::Engine::Audio::Submitter> submitter) noexcept;

    // Loads the sound once per path; ReadFailed or InvalidSound when it does not load (nothing is kept then).
    [[nodiscard]] Result<void> Load(const std::string& path);
    [[nodiscard]] bool Loaded(std::string_view path) const;
    // Stops everything and lets every sound go (the files may have changed).
    void Clear(GYO::Engine::Time::TimePoint now);

    void Play(const ScheduledSound& sound, SoundStart start) override;
    void StopAll(GYO::Engine::Time::TimePoint now) override;

private:
    std::optional<GYO::Engine::Audio::Submitter> submitter_;
    std::map<std::string, GYO::Engine::Audio::Clip, std::less<>> clips_;
};

} // namespace model_viewer
