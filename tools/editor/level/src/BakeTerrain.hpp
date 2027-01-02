#pragma once

#include "editor/level/Terrain.hpp"

#include "voxel_map_editor/Grid.hpp"

#include <string_view>

namespace editor::level {

// Read back by what the game reads it with. An error for a grid it would not take.
[[nodiscard]] Result<Terrain> BakeTerrain(const NewMap::Terrain& how, std::string_view map, const voxel_map_editor::GridDocument& grid);

} // namespace editor::level
