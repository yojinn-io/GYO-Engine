#pragma once

#include "object_fps_pvp/data/PlacedSound.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace object_fps_pvp::present {

// How a map's placed sounds are heard, and which of them play. A cue of SoundCues.hpp is over before its least gain is
// noticed; one that goes on and on has to come to nothing at a distance, or it would be cut off there.

// Of how loud it is, what is left at a distance: all of it up to fullWithin, nothing from heardWithin on.
[[nodiscard]] float PlacedFalloff(const data::PlacedSound& sound, float distance) noexcept;
// On each side, at its volume and distance. Within fullWithin the side fades out toward the sound: turning round on top
// of it does not throw it from ear to ear.
[[nodiscard]] StereoGains PlacedGains(const data::PlacedSound& sound, GYO::Engine::Math::Vec3 listener, float listenerYaw) noexcept;

// How loud gains are, on whichever side: a panned volume, again.
[[nodiscard]] float LoudnessOf(const StereoGains& gains) noexcept;

// One that may play: how loud it is heard now, on whichever side.
struct PlacedCandidate final {
    float loudness = 0.0F;
    bool isPlaying = false;
};
// The loudest, at most so many, by their places. One that plays is passed over only for one clearly louder, so that two
// about as loud do not take turns. A silent one is not begun.
[[nodiscard]] std::vector<std::size_t> LoudestPlaced(std::span<const PlacedCandidate> candidates, std::size_t most);

// Where a sound of so many frames is, having gone round for so long: it goes on while nobody hears it.
[[nodiscard]] std::uint32_t LoopFrameAt(std::chrono::nanoseconds since, std::uint32_t frames, std::uint32_t framesPerSecond) noexcept;

} // namespace object_fps_pvp::present
