#include "NavTiles.hpp"

#include "NavCells.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace voxel_map_editor::NavParts {

Result<TileCut> TileCut::Of(const NavTiling& tiling, const NavVoxel& voxel, const Recast::CellBox& volume) {
    Nav::NavTileKey low = tiling.tiles.front();
    Nav::NavTileKey high = low;
    for (const Nav::NavTileKey& tile : tiling.tiles) {
        low = {std::min(low.x, tile.x), std::min(low.z, tile.z)};
        high = {std::max(high.x, tile.x), std::max(high.z, tile.z)};
    }
    std::optional<double> between;
    const auto lines = [&](const double origin, const std::int32_t first, const std::int32_t last, const std::int32_t from, const std::int32_t to) {
        std::vector<std::int32_t> cells;
        for (std::int32_t square = first + 1; square <= last; ++square) {
            const double metres = origin + square * tiling.side;
            const double at = std::round(metres / voxel.size);
            if (std::abs(metres / voxel.size - at) > Slack(at) && !between) between = metres;
            cells.push_back(static_cast<std::int32_t>(std::clamp(at, static_cast<double>(from), static_cast<double>(to))));
        }
        return cells;
    };
    TileCut cut;
    cut.volume_ = volume;
    cut.linesX_ = lines(tiling.originX, low.x, high.x, volume.minimum.x, volume.maximum.x);
    cut.linesZ_ = lines(tiling.originZ, low.z, high.z, volume.minimum.z, volume.maximum.z);
    if (between) {
        return Base::Err(BakeRefused("the map's regions do not meet between voxels: choose a voxel size that divides a region's side",
                                     "at " + std::to_string(*between)));
    }
    for (std::int32_t z = low.z; z <= high.z; ++z) {
        for (std::int32_t x = low.x; x <= high.x; ++x) {
            const auto away = [&](const Nav::NavTileKey& tile) {
                const std::int64_t dx = std::int64_t{tile.x} - x;
                const std::int64_t dz = std::int64_t{tile.z} - z;
                return dx * dx + dz * dz;
            };
            const auto nearest = std::min_element(tiling.tiles.begin(), tiling.tiles.end(), [&](const auto& a, const auto& b) { return away(a) < away(b); });
            cut.owners_.push_back(static_cast<std::size_t>(nearest - tiling.tiles.begin()));
        }
    }
    return cut;
}

std::size_t TileCut::Owner(const std::int32_t x, const std::int32_t z) const {
    const auto square = [](const std::vector<std::int32_t>& lines, const std::int32_t at) {
        return static_cast<std::size_t>(std::upper_bound(lines.begin(), lines.end(), at) - lines.begin());
    };
    return owners_[square(linesZ_, z) * (linesX_.size() + 1) + square(linesX_, x)];
}

Recast::CellBox TileCut::VolumeOf(const std::size_t tile, const std::int32_t margin) const {
    Recast::CellBox own{volume_.maximum, volume_.minimum};
    const auto from = [](const std::vector<std::int32_t>& lines, const std::size_t square, const std::int32_t first) {
        return square == 0 ? first : lines[square - 1];
    };
    const auto to = [](const std::vector<std::int32_t>& lines, const std::size_t square, const std::int32_t last) {
        return square == lines.size() ? last : lines[square];
    };
    for (std::size_t z = 0; z <= linesZ_.size(); ++z) {
        for (std::size_t x = 0; x <= linesX_.size(); ++x) {
            if (owners_[z * (linesX_.size() + 1) + x] != tile) continue;
            const Math::Vec2i low{from(linesX_, x, volume_.minimum.x), from(linesZ_, z, volume_.minimum.z)};
            const Math::Vec2i high{to(linesX_, x, volume_.maximum.x), to(linesZ_, z, volume_.maximum.z)};
            if (!(low.x < high.x && low.y < high.y)) continue;
            own.minimum = {std::min(own.minimum.x, low.x), own.minimum.y, std::min(own.minimum.z, low.y)};
            own.maximum = {std::max(own.maximum.x, high.x), own.maximum.y, std::max(own.maximum.z, high.y)};
        }
    }
    if (!(own.minimum.x < own.maximum.x && own.minimum.z < own.maximum.z)) return {};
    return {{std::max(volume_.minimum.x, own.minimum.x - margin), volume_.minimum.y, std::max(volume_.minimum.z, own.minimum.z - margin)},
            {std::min(volume_.maximum.x, own.maximum.x + margin), volume_.maximum.y, std::min(volume_.maximum.z, own.maximum.z + margin)}};
}

} // namespace voxel_map_editor::NavParts
