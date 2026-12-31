#pragma once

#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace audio_preview {

// The mixer the preview plays on (the tool gives it to sdl_audio): a few sounds at once and no schedule delay, so a
// play and a stop take effect in the block that takes them. The queue holds a burst of plays and stops in one frame.
[[nodiscard]] GYO::Engine::Audio::MixerConfig PreviewMixerConfig() noexcept;

// Plays a clip as it is, as loud as asked: the preview volume is the mixer's master gain and never reaches the clip. A
// new Play stops what plays; PlayBeside does not. All members on one thread (the tool's document World).
//
// The mixer is the authority for where a sound is (audio Design Invariant 4): the player keeps no position and decides
// nothing from one; Position is for display only.
class PreviewPlayer final {
public:
    // No submitter: no mixer in the Product (sdl_audio not carried); plays are refused with a Problem. mixer may be
    // null too: Position is then NotPlaying and the volume changes nothing.
    PreviewPlayer(std::optional<GYO::Engine::Audio::Submitter> submitter, GYO::Engine::Audio::Mixer* mixer) noexcept;

    // Whether there is a mixer to play on.
    [[nodiscard]] bool CanPlay() const noexcept { return submitter_.has_value(); }
    // Stops what plays, then plays the clip at `at` from that frame of it on, both sides at gain (0 to Audio::kMaxGain; 1:
    // as it is).
    void Play(GYO::Engine::Audio::Clip clip, float gain, GYO::Engine::Time::TimePoint at, std::uint32_t from = 0);
    // As well as what plays; Current stays the other. Invalid when there is no mixer or its queue is full: it is not heard.
    [[nodiscard]] GYO::Engine::Audio::SoundHandle PlayBeside(GYO::Engine::Audio::Clip clip, float gain, GYO::Engine::Time::TimePoint at, std::uint32_t from = 0);
    // How loud one of these is from now on, or once it starts. False when the queue is full: it is as it was.
    [[nodiscard]] bool SetGain(GYO::Engine::Audio::SoundHandle sound, float gain, GYO::Engine::Time::TimePoint at);
    // Stops all that plays.
    void Stop(GYO::Engine::Time::TimePoint at);
    // Once per frame of the tool: sends a Stop a full queue held back (the sound playing is left alone otherwise).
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
    bool hasBeside_ = false;                // of PlayBeside
    bool stopPending_ = false;              // a Stop the full queue held back; Update sends it
    std::optional<std::string> problem_;
};

} // namespace audio_preview
