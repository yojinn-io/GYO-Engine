#pragma once

#include <cstdint>

namespace object_fps_pvp::sim {

// SplitMix64 (Steele, Lea and Flood 2014). Whole numbers only, and not the standard library's distributions, whose results
// are each library's own.
inline constexpr std::uint64_t kSplitMix64Step = 0x9E3779B97F4A7C15ULL;

// The number it gives at state: states side by side give numbers far apart.
[[nodiscard]] constexpr std::uint64_t MixBits(const std::uint64_t state) noexcept {
    std::uint64_t mixed = state + kSplitMix64Step;
    mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31U);
}

// The next number of the sequence that begins at state.
[[nodiscard]] constexpr std::uint64_t NextRandom(std::uint64_t& state) noexcept {
    const std::uint64_t mixed = MixBits(state);
    state += kSplitMix64Step;
    return mixed;
}

// One of these numbers as one from 0 to under 1.
[[nodiscard]] constexpr double ShareOf(const std::uint64_t bits) noexcept { return static_cast<double>(bits >> 11U) * 0x1.0p-53; }

} // namespace object_fps_pvp::sim
