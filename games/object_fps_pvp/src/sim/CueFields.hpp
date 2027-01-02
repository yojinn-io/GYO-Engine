#pragma once

// A sound that a character's file gives to something of it, as the file writes it. What it sounds like is the picture's
// (present::ParseMonsterCues), which finds the group; that the numbers are ones is said here, so the Match refuses the file
// that the Client would.

#include "data/FieldTable.hpp"

#include <optional>
#include <string>

namespace object_fps_pvp::sim {

struct CueFields final {
    std::string clip;
    float volume = 0.0F;
    // Not written: heard at any distance.
    std::optional<float> maximumDistance;
    std::string group;
};
[[nodiscard]] const data::FieldTable<CueFields, data::NoTables>& CueTable();

} // namespace object_fps_pvp::sim
