#include "model_viewer/Sounds.hpp"

#include "model_viewer/Files.hpp"

#include "engine/audio/AudioFormat.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <utility>

namespace model_viewer {
namespace {

namespace Audio = GYO::Engine::Audio;
namespace Time = GYO::Engine::Time;

Time::Duration Wall(const double seconds) {
    return std::chrono::duration_cast<Time::Duration>(std::chrono::duration<double>(seconds));
}

double Seconds(const Time::Duration duration) { return std::chrono::duration<double>(duration).count(); }

// How many rounds of a looping clip are sent ahead of the one playing: one, or more when a sound leads its event by
// more than a round.
int LeadRounds(const std::vector<ScheduledSound>& schedule, const double round) {
    double lead = 0.0;
    for (const ScheduledSound& sound : schedule) lead = std::max(lead, -sound.offsetSeconds);
    return 1 + static_cast<int>(std::ceil(lead / round));
}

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

void SoundPlayback::SendRound(SoundSink& sink, const std::vector<ScheduledSound>& schedule, const Time::TimePoint roundStart,
                              const Time::TimePoint now, const Time::Duration lateness) {
    for (const ScheduledSound& sound : schedule) {
        const Time::TimePoint due = roundStart + Wall(sound.offsetSeconds);
        if (due < now - lateness) continue;
        sink.Play(sound, StartOf(due, now));
    }
}

void SoundPlayback::Stop(SoundSink& sink, const Time::TimePoint now) {
    if (scheduled_) sink.StopAll(now);
    scheduled_ = false;
}

void SoundPlayback::Update(SoundSink& sink, const std::vector<ScheduledSound>& schedule, const std::uint64_t scheduleVersion,
                           const SoundClock& clock, const Time::TimePoint now, const Time::Duration lateness) {
    if (!clock.playing || !(clock.speed > 0.0) || !(clock.durationSeconds > 0.0) || schedule.empty()) {
        // A clamped clip at its end rings out; anything else stops.
        if (!(clock.seconds >= clock.durationSeconds && !clock.loop)) Stop(sink, now);
        scheduled_ = false;
        return;
    }
    const double round = clock.durationSeconds / clock.speed;
    const Time::Duration roundLength = Wall(round);
    const Time::TimePoint clipStart = now - Wall(clock.seconds / clock.speed);
    if (scheduled_ && clock.wrapped && clock.loop) roundStart_ += roundLength;
    constexpr auto kTolerance = std::chrono::milliseconds(50);
    const bool onCourse = scheduled_ && version_ == scheduleVersion && speed_ == clock.speed && loop_ == clock.loop &&
                          roundStart_ - clipStart < kTolerance && clipStart - roundStart_ < kTolerance;
    if (onCourse) {
        // Keep the rounds ahead: each wrap adds the next one.
        while (clock.loop && lastSent_ < roundStart_ + LeadRounds(schedule, round) * roundLength) {
            lastSent_ += roundLength;
            SendRound(sink, schedule, lastSent_, now, lateness);
        }
        return;
    }
    Stop(sink, now);
    roundStart_ = clipStart;
    lastSent_ = clipStart;
    SendRound(sink, schedule, clipStart, now, lateness);
    if (clock.loop) {
        for (int ahead = LeadRounds(schedule, round); ahead > 0; --ahead) {
            lastSent_ += roundLength;
            SendRound(sink, schedule, lastSent_, now, lateness);
        }
    }
    scheduled_ = true;
    version_ = scheduleVersion;
    speed_ = clock.speed;
    loop_ = clock.loop;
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

Result<void> PreviewSounds::Load(const std::string& path) {
    if (Loaded(path)) return {};
    auto clip = LoadSound(path);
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
