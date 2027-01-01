#include "model_viewer/Sounds.hpp"

#include "model_viewer/Files.hpp"

#include <cmath>
#include <utility>

// The sounds a document names: which start when, and playing them from their files.
namespace model_viewer {

namespace Audio = GYO::Engine::Audio;
namespace Time = GYO::Engine::Time;

std::vector<ScheduledSound> ScheduleSounds(const ModelEvents& events, const ClipEvents& clip, const double durationSeconds,
                                           const double speed) {
    std::vector<ScheduledSound> schedule;
    if (!(speed > 0.0) || !std::isfinite(speed) || !(durationSeconds > 0.0)) return schedule;
    for (std::size_t index = 0; index < clip.events.size(); ++index) {
        const Event& event = clip.events[index];
        const NamedSound* named = events.FindSound(event.name);
        if (named == nullptr) continue;
        schedule.push_back({.event = index,
                            .sound = named->sound.sound,
                            .gain = static_cast<float>(named->sound.gain),
                            .offsetSeconds = StartsAfter(event.seconds, named->sound.syncSeconds.value_or(0.0), durationSeconds, speed)});
    }
    return schedule;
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
