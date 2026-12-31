#pragma once

// What the payload of a timeline's sound segment says of how the segment is heard (show-mechanism declaration S-7):
//
//   <group> [volume=<number>] [in=<seconds>] [out=<seconds>]
//
// words with spaces between them, the three after the group in any order and each at most once. The group is one of the
// sound settings' (audio/sfx.json). A payload that is only the group is heard as it is in the file.

#include "object_fps_pvp/present/SoundCues.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::present {

struct SegmentSound final {
    std::size_t group = 0;  // an index into the settings' groups
    float volume = 1.0F;    // 0 to 4, as a cue's; 1: as the file is
    // Seconds (none: not written, and the one who plays it decides whether an edge needs one).
    std::optional<float> fadeIn;
    std::optional<float> fadeOut;
};

// nullopt with error: a group that is empty or not one of the settings', a word that is none of the above or comes twice, a
// volume outside 0 to 4, a fade that is not a finite number of 0 or more.
[[nodiscard]] std::optional<SegmentSound> ParseSegmentSound(std::string_view payload, const SoundSettings& settings, std::string& error);

} // namespace object_fps_pvp::present
