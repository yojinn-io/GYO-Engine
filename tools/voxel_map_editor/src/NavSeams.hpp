#pragma once

#include "NavTiles.hpp"

#include <cstdint>
#include <string>
#include <vector>

// Private to the core: where a body goes on from one tile into the next.
namespace voxel_map_editor::NavParts {

struct CutTile final {
    // Without polygons where the body can stand nowhere in it.
    Nav::NavTileDocument document;
    // The Plugin's region of each polygon.
    std::vector<std::uint32_t> regions;
    // Where a cell is connected with one of another tile: what connects two cells inside a tile connects them here too.
    std::vector<Recast::WalkableExit> exits;
    // Why it is not of the usual method, for the author; empty when it is.
    std::string secondWay;
};

// Writes every seam into the first of its two tiles. tiles[i] is the cut's tile i. BuildRefused when two tiles do not say
// the same of the cells between them.
[[nodiscard]] Result<void> AddSeams(std::vector<CutTile>& tiles, const TileCut& cut);

} // namespace voxel_map_editor::NavParts
