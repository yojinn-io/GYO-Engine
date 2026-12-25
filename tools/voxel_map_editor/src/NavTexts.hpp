#pragma once

#include "NavMessages.hpp"

#include "engine/navigation/NavMeshDocument.hpp"

#include <cstddef>
#include <string>
#include <string_view>

// Private to the core: the texts of gyo.nav_mesh and gyo.nav_tile, written and read back.
namespace voxel_map_editor::NavParts {

[[nodiscard]] std::string TileText(const Nav::NavTileDocument& tile);
[[nodiscard]] std::string IndexText(const Nav::NavMeshDocument& mesh);

struct ReadNav final {
    Nav::NavMeshDocument index;
    Nav::NavTileDocument tile;
};

// The two texts as a game reads them.
[[nodiscard]] Result<ReadNav> ReadBack(std::string_view index, std::string_view tile);

[[nodiscard]] Result<std::string> ReadText(const std::string& path, std::size_t limit);

} // namespace voxel_map_editor::NavParts
