#include "audio_preview/PreviewPlayer.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace audio_preview {

namespace Audio = GYO::Engine::Audio;
namespace Time = GYO::Engine::Time;

Audio::MixerConfig PreviewMixerConfig() noexcept {
    Audio::MixerConfig config;
    config.maxVoices = 16; // the sounds of a clip are heard together
    config.maxSubmitters = 1;
    config.queueCapacity = 256;
    config.scheduleDelay = {};
    return config;
}

PreviewPlayer::PreviewPlayer(std::optional<Audio::Submitter> submitter, Audio::Mixer* mixer) noexcept
    : submitter_(std::move(submitter)), mixer_(mixer) {}

void PreviewPlayer::Play(Audio::Clip clip, const float gain, const Time::TimePoint at, const std::uint32_t from) {
    if (!submitter_) {
        problem_ = "no audio mixer: the preview is silent";
        return;
    }
    if (!Release(at)) {
        // The sound before still plays: Update keeps asking to stop it.
        stopPending_ = true;
        problem_ = "the preview's queue is full; play again";
        return;
    }
    const Audio::SoundHandle sound = submitter_->Play({.clip = std::move(clip), .at = at, .gainLeft = gain, .gainRight = gain, .clipOffset = from});
    if (!sound.Valid()) {
        problem_ = "the preview's queue is full; play again";
        return;
    }
    sound_ = sound;
    shown_ = sound;
    stopPending_ = false;
    problem_.reset();
}

Audio::SoundHandle PreviewPlayer::PlayBeside(Audio::Clip clip, const float gain, const Time::TimePoint at, const std::uint32_t from) {
    if (!submitter_) return {};
    const Audio::SoundHandle sound = submitter_->Play({.clip = std::move(clip), .at = at, .gainLeft = gain, .gainRight = gain, .clipOffset = from});
    hasBeside_ |= sound.Valid();
    return sound;
}

bool PreviewPlayer::SetGain(const Audio::SoundHandle sound, const float gain, const Time::TimePoint at) {
    return !submitter_ || submitter_->SetGain(sound, gain, gain, at, std::chrono::milliseconds(10)); // at once it would click
}

void PreviewPlayer::Stop(const Time::TimePoint at) { stopPending_ = !Release(at); }

void PreviewPlayer::Update(const Time::TimePoint at) {
    if (stopPending_) stopPending_ = !Release(at);
}

void PreviewPlayer::SetVolume(const float volume) {
    if (mixer_ != nullptr) mixer_->SetMasterGain(std::clamp(volume, 0.0F, 1.0F));
}

Audio::Playhead PreviewPlayer::Position() const noexcept {
    return mixer_ != nullptr ? mixer_->PlayheadOf(shown_) : Audio::Playhead{};
}

bool PreviewPlayer::Release(const Time::TimePoint at) {
    if ((!sound_.Valid() && !hasBeside_) || !submitter_) return true;
    if (!(hasBeside_ ? submitter_->StopAll(at) : submitter_->Stop(sound_, at))) return false;
    sound_ = {};
    hasBeside_ = false;
    return true;
}

} // namespace audio_preview
