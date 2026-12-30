#pragma once

// The game's own random numbers: the same at every end and on every machine, from whole numbers alone (not the standard
// library's distributions, whose results are each library's own). The seed says what they are of.

#include <cstdint>

namespace object_fps_pvp::world {

// SplitMix64 (Steele, Lea and Flood 2014): the next number of the sequence that begins at state.
[[nodiscard]] constexpr std::uint64_t NextRandom(std::uint64_t& state) noexcept {
    state += 0x9E3779B97F4A7C15ULL;
    std::uint64_t mixed = state;
    mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31U);
}

} // namespace object_fps_pvp::world
