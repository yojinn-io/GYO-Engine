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
    // A cell with another tile's beside it, and the lowest solid over its floor.
    struct Border final {
        Math::Vec3i at{};
        std::uint32_t region = 0;
        std::int32_t ceiling = 0;
    };
    std::vector<Border> border;
    // Why it is not of the usual method, for the author; empty when it is.
    std::string secondWay;
};

// Writes every seam into the first of its two tiles. Cells decide, as inside a tile: two side by side are one way on when
// their floors are no more than a step apart and the body has room over both. tiles[i] is the cut's tile i.
void AddSeams(std::vector<CutTile>& tiles, const TileCut& cut, const Recast::WalkableBody& body);

} // namespace voxel_map_editor::NavParts
