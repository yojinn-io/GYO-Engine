#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// What a kind of character that no player plays sounds like where it is (character.json's "moods" and "footsteps";
// pvp-monster-notice declaration 3.4). A mood is what its brain says of a state (sim::BrainState::mood); its name and its
// place are the rules', since the Match tells a Client the place (world::MonsterMood). What it sounds like is the
// Client's alone: two ends with other sounds play together (as with other colors, sim/BlockColors.hpp).
//
//   "moods": [ { "name": "hunt",
//                "enter": { "clip": "...scream", "volume": 2, "maximum_distance": 45, "quiet_seconds": 10 },
//                "again": { "clip": "...pant", "volume": 1.2, "maximum_distance": 22, "seconds": 0.7, "to_seconds": 0.9 } } ],
//   "footsteps": { "clip": "...step", "volume": 1, "maximum_distance": 18, "stride_metres": 1.1 }

struct VoiceSound final {
    std::string clip;  // an asset id of type sound
    float volume = 0.0F;
    // Farther than this from who listens it is not heard.
    float maximumDistance = 0.0F;
    friend bool operator==(const VoiceSound&, const VoiceSound&) = default;
};

struct Mood final {
    // Once, as it comes to the mood.
    struct Enter final {
        VoiceSound sound;
        // How long after it sounded it does not sound again.
        double quietSeconds = 0.0;
        friend bool operator==(const Enter&, const Enter&) = default;
    };
    // Again and again while it is in the mood, each time after another while between the two.
    struct Again final {
        VoiceSound sound;
        double seconds = 0.0;
        double toSeconds = 0.0;
        friend bool operator==(const Again&, const Again&) = default;
    };
    std::string name;
    std::optional<Enter> enter;
    std::optional<Again> again;
    friend bool operator==(const Mood&, const Mood&) = default;
};

struct VoiceSteps final {
    VoiceSound sound;
    // The way over the ground between two of them.
    float strideMetres = 0.0F;
    friend bool operator==(const VoiceSteps&, const VoiceSteps&) = default;
};

struct Voice final {
    std::vector<Mood> moods;
    std::optional<VoiceSteps> steps;
    friend bool operator==(const Voice&, const Voice&) = default;
};

// What a mood's number has room for (world::MonsterMood), 0 being none.
inline constexpr std::size_t kMaxMoods = 255;

// The number of the mood of that name: its place, from 1. 0: it has none of that name.
[[nodiscard]] std::uint8_t MoodNumber(const Voice& voice, std::string_view name) noexcept;
// The mood of a number. nullptr: 0, or one it does not have (a Client meets it before it leaves a Match of other content).
[[nodiscard]] const Mood* MoodOf(const Voice& voice, std::uint8_t number) noexcept;

// Reads the voice of a character file; neither member written: a silent one without a mood. nullopt with error: moods
// empty or more than kMaxMoods, a name empty or given twice, a member missing or unknown, a clip empty, a volume not from
// 0 to 4, a distance, a stride or seconds not positive, or to_seconds under seconds.
[[nodiscard]] std::optional<Voice> ParseVoice(std::string_view characterText, std::string& error);

} // namespace object_fps_pvp::sim
