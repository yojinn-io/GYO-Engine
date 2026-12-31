#pragma once

#include "editor/level/MapChange.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Opening a new map: flat ground, somewhere to start, no things, and what the game plays it by. What files that is the
// game's description says (NewMap).
namespace editor::level {

inline constexpr std::size_t kMostIdBytes = 40;
inline constexpr std::uint32_t kLeastSize = 8; // in metres
inline constexpr std::uint32_t kMostSize = 250;

struct NewMapRequest final {
    std::string id;
    std::string name;
    std::uint32_t width = 40;
    std::uint32_t depth = 40;
};

// The lists a new map goes into: with changes to them that are not saved none is opened.
[[nodiscard]] std::vector<std::string> ListsOfMaps(const NewMap& how);

// It waits for the game, and writes nothing. When opening this one was stopped before, what is left of it goes out of the
// way and it is opened from the beginning; when only the last of the lists lacks it, the map is whole, there may be things in
// it by now, and it is put into that list alone. The game's description has a NewMap.
[[nodiscard]] Result<MapPlan> PlanNewMap(const Project& project, const Workspace& workspace, const NewMapRequest& asked, const PendingSave::Ask& ask);

} // namespace editor::level
