#include "object_fps_pvp/present/PlacedSounds.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Scalar.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>

namespace object_fps_pvp::present {

namespace Math = GYO::Engine::Math;

float PlacedFalloff(const data::PlacedSound& sound, const float distance) noexcept {
    if (distance <= sound.fullWithin) return 1.0F;
    if (distance >= sound.heardWithin) return 0.0F;
    const float remaining = 1.0F - (distance - sound.fullWithin) / (sound.heardWithin - sound.fullWithin);
    return remaining * remaining;
}

StereoGains PlacedGains(const data::PlacedSound& sound, const Math::Vec3 listener, const float listenerYaw) noexcept {
    const float distance = Math::Distance(listener, sound.at);
    const float aside = distance < sound.fullWithin ? distance / sound.fullWithin : 1.0F;
    return PannedGains(aside * PanOf(listener, listenerYaw, sound.at), sound.volume * PlacedFalloff(sound, distance));
}

float LoudnessOf(const StereoGains& gains) noexcept { return std::sqrt((gains.left * gains.left + gains.right * gains.right) / 2.0F); }

std::vector<std::size_t> LoudestPlaced(const std::span<const PlacedCandidate> candidates, const std::size_t most) {
    constexpr float kClearlyLouder = 1.25F;
    std::vector<std::size_t> chosen(candidates.size());
    std::iota(chosen.begin(), chosen.end(), std::size_t{0});
    std::erase_if(chosen, [&](const std::size_t i) { return !candidates[i].isPlaying && !(candidates[i].loudness > 0.0F); });
    std::ranges::sort(chosen, [&](const std::size_t a, const std::size_t b) {
        const auto weight = [&](const std::size_t i) { return candidates[i].loudness * (candidates[i].isPlaying ? kClearlyLouder : 1.0F); };
        if (weight(a) != weight(b)) return weight(a) > weight(b);
        if (candidates[a].isPlaying != candidates[b].isPlaying) return candidates[a].isPlaying;
        return a < b;
    });
    if (chosen.size() > most) chosen.resize(most);
    return chosen;
}

std::uint32_t LoopFrameAt(const std::chrono::nanoseconds since, const std::uint32_t frames, const std::uint32_t framesPerSecond) noexcept {
    GYO_ASSERT(frames > 0 && "a sound has something to hear");
    const auto seconds = std::chrono::floor<std::chrono::seconds>(since);
    // The whole seconds apart from the rest: together, times the frames of a second, they would not fit after two days.
    const std::int64_t rest = std::chrono::nanoseconds(since - seconds).count() * framesPerSecond / 1'000'000'000;
    return static_cast<std::uint32_t>((seconds.count() % frames * framesPerSecond + rest) % frames);
}

} // namespace object_fps_pvp::present
