#pragma once

// Where every sound the game sends goes out (the Frame World's Systems: ClientWorld.cpp's, DepartureView's).

#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <cstddef>
#include <cstdint>

namespace object_fps_pvp::client {

// A sound at its gains times its group's coefficient (audio/sfx.json's groups), from clipOffset frames into its clip. The
// sound, for one that may be stopped. (A timeline's have fades of their own: TimelineSounds.hpp.)
inline GYO::Engine::Audio::SoundHandle SendSound(GYO::Engine::Audio::Submitter& submitter, const GYO::Engine::Audio::Clip& clip,
                                                 const present::StereoGains gains, const std::size_t group,
                                                 const present::SoundSettings& settings, const GYO::Engine::Time::TimePoint at,
                                                 const std::uint32_t clipOffset = 0) {
    const present::StereoGains sent = present::Grouped(gains, group, settings);
    return submitter.Play(GYO::Engine::Audio::PlayRequest{.clip = clip, .at = at, .gainLeft = sent.left, .gainRight = sent.right, .clipOffset = clipOffset});
}

} // namespace object_fps_pvp::client
