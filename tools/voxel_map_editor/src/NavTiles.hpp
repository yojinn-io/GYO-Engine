#pragma once

#include "NavMessages.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

// Private to the core: which cells are whose tile's.
namespace voxel_map_editor::NavParts {

// The tiles' squares in cells. Every column of cells is one tile's: that of the square it is in. A square without a tile goes
// with the nearest that has one, and the squares at the rim go on to the end of the volume, since an author's solids may
// reach past the map.
class TileCut final {
public:
    // BuildRefused when a line between two squares is not one between voxels.
    [[nodiscard]] static Result<TileCut> Of(const NavTiling& tiling, const NavVoxel& voxel, const Recast::CellBox& volume);

    // By index in NavTiling::tiles.
    [[nodiscard]] std::size_t Owner(std::int32_t x, std::int32_t z) const;
    // What holds a tile's columns and so many more on every side, as far as the volume goes. Empty (not above its minimum in
    // x or z) for a tile that has none.
    [[nodiscard]] Recast::CellBox VolumeOf(std::size_t tile, std::int32_t margin) const;

private:
    Recast::CellBox volume_;
    // The first cell of every square after the first.
    std::vector<std::int32_t> linesX_;
    std::vector<std::int32_t> linesZ_;
    // By square, by z, then x.
    std::vector<std::size_t> owners_;
};

} // namespace voxel_map_editor::NavParts
