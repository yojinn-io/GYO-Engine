#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// The moods of a kind of character that no player plays (character.json's "moods"; pvp-monster-notice declaration 3.4):
// what its brain says of a state (sim::BrainState::mood), for whoever is near to be told. The Match tells a Client the
// place of one (world::MonsterMood), so names and order are the rules'; what each sounds like is the picture's
// (present::MonsterCues).
//
//   "moods": [{ "name": "calm" }, { "name": "wary" }]

// What a mood's number has room for, 0 being none.
inline constexpr std::size_t kMaxMoods = 255;

// The number of the mood of that name: its place, from 1. 0: none of that name.
[[nodiscard]] std::uint8_t MoodNumber(const std::vector<std::string>& moods, std::string_view name) noexcept;
// The name of a number's. Empty: 0, or one there is not (a Client meets it before it leaves a Match of other content).
[[nodiscard]] std::string_view MoodName(const std::vector<std::string>& moods, std::uint8_t number) noexcept;

} // namespace object_fps_pvp::sim
