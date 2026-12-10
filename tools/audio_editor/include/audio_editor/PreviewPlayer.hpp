#pragma once

#include "audio_editor/Conversion.hpp"

#include "engine/audio/Mixer.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <optional>
#include <string>

namespace audio_editor {

// The mixer the preview plays on (the editor gives it to sdl_audio): one sound at a time and no schedule delay, so a
// play and a stop take effect in the block that takes them. The queue holds a burst of plays and stops in one frame.
[[nodiscard]] GYO::Engine::Audio::MixerConfig PreviewMixerConfig() noexcept;

// Plays the clip RenderClip made, as it is: the samples become the audio Module's Clip unchanged and play at gain 1;
// the preview volume is the mixer's master gain and never reaches the clip. One sound at a time: a new play stops the
// one before. All members on one thread (the editor's document World).
//
// The mixer is the authority for where a sound is (audio Design Invariant 4): the player keeps no position and decides
// nothing from one; Position is for display only.
class PreviewPlayer final {
public:
    // No submitter: no mixer in the Product (sdl_audio not carried); plays are refused with a Problem. mixer may be
    // null too: Position is then NotPlaying and the volume changes nothing.
    PreviewPlayer(std::optional<GYO::Engine::Audio::Submitter> submitter, GYO::Engine::Audio::Mixer* mixer) noexcept;

    // Stops what plays, then plays the clip from its start at `at`.
    void Play(ConvertedClip clip, GYO::Engine::Time::TimePoint at);
    // Stops what plays.
    void Stop(GYO::Engine::Time::TimePoint at);
    // Once per editor frame: sends a Stop a full queue held back (the sound playing is left alone otherwise).
    void Update(GYO::Engine::Time::TimePoint at);
    // 0 to 1, applied by the mixer at playback only.
    void SetVolume(float volume);

    // The sound last played (stopped or not), invalid before the first.
    [[nodiscard]] GYO::Engine::Audio::SoundHandle Current() const noexcept { return shown_; }
    // Display only: as Mixer::PlayheadOf.
    [[nodiscard]] GYO::Engine::Audio::Playhead Position() const noexcept;
    // Why the last play did not start, cleared by the next one that does.
    [[nodiscard]] const std::optional<std::string>& Problem() const noexcept { return problem_; }

private:
    // Sends the stop of the sound played last; false while the queue is full.
    bool Release(GYO::Engine::Time::TimePoint at);

    std::optional<GYO::Engine::Audio::Submitter> submitter_;
    GYO::Engine::Audio::Mixer* mixer_;
    GYO::Engine::Audio::SoundHandle sound_; // the play to stop; cleared once its stop is queued
    GYO::Engine::Audio::SoundHandle shown_; // the play last started; Position shows it
    bool stopPending_ = false;              // a Stop the full queue held back; Update sends it
    std::optional<std::string> problem_;
};

} // namespace audio_editor
