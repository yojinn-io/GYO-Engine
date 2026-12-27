#pragma once

#include "NavMessages.hpp"

#include "engine/navigation/NavMeshDocument.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Private to the core: the texts of gyo.nav_mesh and gyo.nav_tile, written and read back.
namespace voxel_map_editor::NavParts {

[[nodiscard]] std::string TileText(const Nav::NavTileDocument& tile);
[[nodiscard]] std::string IndexText(const Nav::NavMeshDocument& mesh);

// The name a tile is saved under, from its key and textSha256, and whether a name is one of these: only those are removed.
[[nodiscard]] std::string TileFile(const Nav::NavTileDocument& tile);
[[nodiscard]] bool IsTileFile(const std::string& name);

struct ReadNav final {
    Nav::NavMeshDocument index;
    std::vector<Nav::NavTileDocument> tiles;
};

// The texts as a game reads them, the tiles in the index's order.
[[nodiscard]] Result<ReadNav> ReadBack(std::string_view index, std::span<const std::string_view> tiles);

[[nodiscard]] Result<std::string> ReadText(const std::string& path, std::size_t limit);

} // namespace voxel_map_editor::NavParts
