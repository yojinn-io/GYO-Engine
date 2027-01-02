#pragma once

#include "editor/level/MapChange.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The ground of a map from a file of Goxel's, a layer of which is used or not. The file goes into the game's sources
// beside what is made of it, so that whoever has the game next goes on from there. The grid and the reading of the file
// are the voxel map editor's.
namespace editor::level {

struct TerrainLayer final {
    std::string name;
    std::size_t blocks = 0;
    bool isShown = true;    // in Goxel
    bool hasBlocks = true;  // it may have 0; false for a copy of another and for a figure: Goxel keeps none of theirs
    bool isUsed = false;
    std::vector<std::string> unread; // what else the file says of it
};

struct TerrainLayers final {
    std::vector<TerrainLayer> all; // in the file's order
    std::vector<std::string> unread; // what else is in the file, by its kinds: a picture of it, cameras
    // Others than the ones that were chosen from the last time: isUsed is what is shown then, and not what was chosen.
    bool isOther = false;
    FileVersion version{}; // of the file that has them

    [[nodiscard]] std::vector<std::size_t> Used() const;
};

struct TerrainRequest final {
    std::string map;
    std::string file;                // native
    std::vector<std::size_t> layers; // those that are used, from 0
    // The file they were chosen in: in another, which has been drawn on since, the numbers are of other layers.
    std::optional<FileVersion> version{};
};

// Whether the map's ground is one of the editor's own: only that of a map that was opened here.
[[nodiscard]] bool HasOwnTerrain(const Project& project, std::string_view map);
// Whether it is from such a file by now, also when it cannot be read which of the layers were used.
[[nodiscard]] bool IsImported(const Project& project, std::string_view map);
// The copy that goes with the game, a native path.
[[nodiscard]] std::string ImportedFile(const Project& project, std::string_view map);

// The layers of a file, used as the map used them the last time, or else those that are shown.
[[nodiscard]] Result<TerrainLayers> ReadLayers(const Project& project, std::string_view map, const std::string& file);

// As PlanNewMap. The first time the ground is moved so that it begins at 0 and the map is as large as it; from then on it
// stays where it was, for what is placed on it, and the map only grows. Who would start in a wall, over nothing or
// outside starts on the ground nearest to there. The surfaces to walk on are of the ground before: the map has none after
// it. The game's description has a NewMap.
[[nodiscard]] Result<MapPlan> PlanTerrain(const Project& project, const Workspace& workspace, const TerrainRequest& asked, const PendingSave::Ask& ask);

} // namespace editor::level
