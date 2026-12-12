#include "model_viewer/Sounds.hpp"

#include "model_viewer/Files.hpp"

#include "engine/audio/AudioFormat.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <initializer_list>
#include <utility>

namespace model_viewer {
namespace {

namespace Audio = GYO::Engine::Audio;
namespace Time = GYO::Engine::Time;

Time::Duration Wall(const double seconds) {
    return std::chrono::duration_cast<Time::Duration>(std::chrono::duration<double>(seconds));
}

double Seconds(const Time::Duration duration) { return std::chrono::duration<double>(duration).count(); }

} // namespace

std::vector<ScheduledSound> ScheduleSounds(const ModelEvents& events, const ClipEvents& clip, const double durationSeconds,
                                           const double speed) {
    std::vector<ScheduledSound> schedule;
    if (!(speed > 0.0) || !std::isfinite(speed) || !(durationSeconds > 0.0)) return schedule;
    const double span = durationSeconds / speed; // the clip's wall length
    for (std::size_t index = 0; index < clip.events.size(); ++index) {
        const Event& event = clip.events[index];
        const NamedSound* named = events.FindSound(event.name);
        if (named == nullptr) continue;
        // games/object_fps_pvp ClientWorld: eventAt = start + span * seconds / duration; present::StartOf: the sound
        // starts its sync seconds before eventAt. The game holds the seconds and the sync seconds as float.
        const double seconds = static_cast<float>(event.seconds);
        const double sync = static_cast<float>(named->sound.syncSeconds.value_or(0.0));
        const double offset = span * seconds / durationSeconds - sync;
        schedule.push_back({.event = index,
                            .sound = named->sound.sound,
                            .gain = static_cast<float>(named->sound.gain),
                            .offsetSeconds = offset});
    }
    return schedule;
}

SoundStart StartOf(const Time::TimePoint due, const Time::TimePoint now) noexcept {
    if (due >= now) return {.at = due, .clipOffset = 0};
    // present::ClipFrameAt: the frames since the sound's start, rounded.
    const double frames = std::round(Seconds(now - due) * Audio::kSampleRate);
    constexpr auto kMost = std::numeric_limits<std::uint32_t>::max();
    const std::uint32_t offset =
        frames >= static_cast<double>(kMost) ? kMost : static_cast<std::uint32_t>(std::max(frames, 0.0));
    return {.at = now, .clipOffset = offset};
}

void SoundPlayback::Stop(SoundSink& sink, const Time::TimePoint now) {
    if (course_) sink.StopAll(now);
    course_ = false;
}

bool SoundPlayback::OnCourse(const SoundSchedule& schedule, const PlaybackClock& clock, const Time::TimePoint now) const {
    if (!course_ || version_ != schedule.version || speed_ != clock.speed || loop_ != clock.loop) return false;
    const double duration = clock.durationSeconds;
    const double elapsed = Seconds(now - start_) * clock.speed; // clip seconds since the course's start
    double expected = clock.loop ? std::fmod(elapsed, duration) : std::min(elapsed, duration);
    double apart = std::abs(expected - clock.seconds);
    if (clock.loop) apart = std::min(apart, duration - apart); // across the loop's seam
    constexpr double kToleranceSeconds = 0.05;               // a frame or two, in wall time
    return apart / clock.speed < kToleranceSeconds;
}

void SoundPlayback::Send(SoundSink& sink, const SoundSchedule& schedule, const PlaybackClock& clock,
                         const Time::TimePoint now, const SoundTiming& timing) {
    const Time::TimePoint until = now + timing.horizon;
    const double round = clock.durationSeconds / clock.speed;
    const double from = Seconds(sentUntil_ - start_); // the window, after the course's start
    const double to = Seconds(until - start_);
    const double late = Seconds(now - timing.lateness - start_);
    std::size_t sent = 0;
    for (const ScheduledSound& sound : schedule.sounds) {
        const double offset = sound.offsetSeconds;
        // The first round: a sound that leads it is due at the course's start (joined part way through).
        const double first = std::max(offset, 0.0);
        if (first >= from && first < to && first >= late && sent < timing.mostPerUpdate) {
            sink.Play(sound, StartOf(start_ + Wall(offset), now));
            ++sent;
        }
        if (!clock.loop) continue;
        // Later rounds k >= 1, due at k * round + offset: those in [from, to), none before the course's start.
        const double lowest = std::max({1.0, std::ceil((from - offset) / round), std::ceil(-offset / round)});
        for (double k = lowest; k * round + offset < to && sent < timing.mostPerUpdate; k += 1.0) {
            const double due = k * round + offset;
            if (due < from || due < late) continue;
            sink.Play(sound, StartOf(start_ + Wall(due), now));
            ++sent;
        }
    }
    sentUntil_ = until;
}

void SoundPlayback::Update(SoundSink& sink, const SoundSchedule& schedule, const PlaybackClock& clock,
                           const Time::TimePoint now, const SoundTiming& timing) {
    const bool moving = clock.playing && std::isfinite(clock.speed) && clock.speed > 0.0 && clock.durationSeconds > 0.0;
    if (!moving || schedule.sounds.empty()) {
        // A clamped clip at its end rings out; anything else stops.
        const bool ended = !clock.loop && clock.durationSeconds > 0.0 && clock.seconds >= clock.durationSeconds;
        if (ended) {
            course_ = false;
        } else {
            Stop(sink, now);
        }
        return;
    }
    if (!OnCourse(schedule, clock, now)) {
        Stop(sink, now);
        course_ = true;
        version_ = schedule.version;
        speed_ = clock.speed;
        loop_ = clock.loop;
        start_ = now - Wall(clock.seconds / clock.speed);
        sentUntil_ = start_;
    }
    Send(sink, schedule, clock, now, timing);
}

Audio::MixerConfig PreviewMixerConfig() noexcept {
    Audio::MixerConfig config;
    config.maxVoices = 16;
    config.maxSubmitters = 1;
    config.queueCapacity = 256;
    config.scheduleDelay = {};
    return config;
}

PreviewSounds::PreviewSounds(std::optional<Audio::Submitter> submitter) noexcept : submitter_(std::move(submitter)) {}

Result<void> PreviewSounds::Load(const std::string& path, const std::string& file) {
    if (Loaded(path)) return {};
    auto clip = LoadSound(file);
    if (!clip) return GYO::Engine::Base::Err(std::move(clip).error());
    clips_.emplace(path, std::move(clip).value());
    return {};
}

bool PreviewSounds::Loaded(const std::string_view path) const { return clips_.find(path) != clips_.end(); }

void PreviewSounds::Clear(const Time::TimePoint now) {
    StopAll(now);
    clips_.clear();
}

void PreviewSounds::Play(const ScheduledSound& sound, const SoundStart start) {
    if (!submitter_) return;
    const auto found = clips_.find(sound.sound);
    if (found == clips_.end()) return;
    // A full queue drops the play: the preview misses a sound, nothing else.
    static_cast<void>(submitter_->Play({.clip = found->second,
                                        .at = start.at,
                                        .gainLeft = sound.gain,
                                        .gainRight = sound.gain,
                                        .clipOffset = start.clipOffset}));
}

void PreviewSounds::StopAll(const Time::TimePoint now) {
    if (submitter_) static_cast<void>(submitter_->StopAll(now));
}

} // namespace model_viewer
