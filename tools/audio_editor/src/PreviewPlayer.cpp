#include "audio_editor/PreviewPlayer.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/base/Error.hpp"

#include <algorithm>
#include <utility>

namespace audio_editor {

namespace Audio = GYO::Engine::Audio;
namespace Time = GYO::Engine::Time;

Audio::MixerConfig PreviewMixerConfig() noexcept {
    Audio::MixerConfig config;
    config.maxVoices = 2;
    config.maxSubmitters = 1;
    config.queueCapacity = 64;
    config.scheduleDelay = {};
    return config;
}

PreviewPlayer::PreviewPlayer(std::optional<Audio::Submitter> submitter, Audio::Mixer* mixer) noexcept
    : submitter_(std::move(submitter)), mixer_(mixer) {}

void PreviewPlayer::Play(ConvertedClip clip, const Time::TimePoint at) {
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
    auto made = Audio::Clip::Make(std::move(clip.samples), clip.channels, clip.sampleRate);
    if (!made) {
        problem_ = GYO::Engine::Base::Describe(made.error());
        return;
    }
    const Audio::SoundHandle sound = submitter_->Play({.clip = std::move(made).value(), .at = at});
    if (!sound.Valid()) {
        problem_ = "the preview's queue is full; play again";
        return;
    }
    sound_ = sound;
    shown_ = sound;
    stopPending_ = false;
    problem_.reset();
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
    if (!sound_.Valid() || !submitter_) return true;
    if (!submitter_->Stop(sound_, at)) return false;
    sound_ = {};
    return true;
}

} // namespace audio_editor
