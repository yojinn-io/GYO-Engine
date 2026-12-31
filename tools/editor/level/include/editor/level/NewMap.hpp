#pragma once

#include "editor/level/MapChange.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

// Opening a new map: flat ground, somewhere to start, no things, and what the game plays it by; and removing one that was
// opened so. What files that is the game's description says (NewMap).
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

// The lists a new map goes into: with changes to them that are not saved none is opened, and none removed.
[[nodiscard]] std::vector<std::string> ListsOfMaps(const NewMap& how);

// It waits for the game, and writes nothing. When opening this one was stopped before, what is left of it goes out of the
// way and it is opened from the beginning; when only the last of the lists lacks it, the map is whole, there may be things in
// it by now, and it is put into that list alone. The game's description has a NewMap.
[[nodiscard]] Result<MapPlan> PlanNewMap(const Project& project, const Workspace& workspace, const NewMapRequest& asked, const PendingSave::Ask& ask);

// As PlanNewMap. Only one that was opened here, which is known by its blocks: they go last, so that removing it again goes
// on where it was stopped. A file of its id that by now is about more than this map stays (a way over several), and the
// game says no to the map going while something still leads to it. open: as StepsOf has it.
[[nodiscard]] Result<MapPlan> PlanRemoveMap(const Project& project, const Workspace& workspace, const std::string& id, std::span<const Candidate> open,
                                            const PendingSave::Ask& ask);

} // namespace editor::level
