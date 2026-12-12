#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"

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
// through). The formula is the viewer's own copy; a test holds it to the game's.
namespace model_viewer {

struct ScheduledSound final {
    std::size_t event = 0;   // the index in the clip's events
    std::string sound;       // the sound file, as the document holds it
    float gain = 1.0F;
    double offsetSeconds = 0.0; // after the clip's start, in wall time; negative when the sound leads the clip
};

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

// The clip being played, as the preview's clock has it this frame.
struct SoundClock final {
    bool playing = false;
    bool loop = false;
    double speed = 0.0;           // clip seconds per wall second
    double seconds = 0.0;         // clip seconds, in [0, durationSeconds]
    double durationSeconds = 0.0;
    bool wrapped = false;         // the clock went past the end and round again this frame
};

// The sounds of a clip as it plays: each round of the clip sends its sounds once, at the times ScheduleSounds gives
// from the round's start. A looping clip has as many rounds ahead sent as the longest lead needs, so a sound that
// starts before its event is on time. A seek, a change of speed, of loop or of the schedule (a new version) stops
// what was sent and starts over; pausing stops; a clamped clip that reached its end lets its sounds ring out. A
// sound due more than `lateness` ago when it is sent is left out (a seek into the middle does not replay the
// sounds behind it); one due less is joined part way through (StartOf).
class SoundPlayback final {
public:
    void Update(SoundSink& sink, const std::vector<ScheduledSound>& schedule, std::uint64_t scheduleVersion,
                const SoundClock& clock, GYO::Engine::Time::TimePoint now, GYO::Engine::Time::Duration lateness);
    // Stops what was sent; the next Update starts over.
    void Stop(SoundSink& sink, GYO::Engine::Time::TimePoint now);

private:
    void SendRound(SoundSink& sink, const std::vector<ScheduledSound>& schedule, GYO::Engine::Time::TimePoint roundStart,
                   GYO::Engine::Time::TimePoint now, GYO::Engine::Time::Duration lateness);

    bool scheduled_ = false;
    std::uint64_t version_ = 0;
    double speed_ = 0.0;
    bool loop_ = false;
    GYO::Engine::Time::TimePoint roundStart_{};
    GYO::Engine::Time::TimePoint lastSent_{}; // the start of the last round sent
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
