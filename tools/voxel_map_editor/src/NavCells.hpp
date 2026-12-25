#pragma once

#include "NavMessages.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

// Private to the core: metres into the cells the bake works in, and the check of each cell a body would stand on.
namespace voxel_map_editor::NavParts {

// ---- metres into cells

// How far from a whole number still is that one, so that 0.3 / 0.1 is 3: a millionth of a cell, and what a float is off
// by where that is more, since a map's boxes and the body are floats. The body is rounded to be no smaller; how many cells
// its step is, Navigation::StepUnits says, which the Module checks seams by.
inline double Slack(const double cells) { return std::max(1.0e-6, std::abs(cells) * 0x1p-22); }
inline double Up(const double cells) { return std::ceil(cells - Slack(cells)); }

struct CellSolids final {
    std::vector<Recast::CellBox> boxes;
    Recast::CellBox volume;
};

// The solids in whole cells. One between cells is refused, not rounded: rounded out, its top would be a floor the body
// does not stand on, higher than the real one or over a cell the solid covers in part, and what is measured from there
// (a step, a wall beside it) would be wrong by up to a cell.
[[nodiscard]] Result<CellSolids> ToCells(std::span<const Math::Aabbd> solids, const NavVoxel& voxel);

// What of the solids is within a volume.
[[nodiscard]] CellSolids Within(const CellSolids& solids, const Recast::CellBox& volume);

// ---- the check behind the bake's promise

// Whether a body can stand anywhere in a cell and, lifted by one step, touch no solid. Keeping Recast's radius is not
// enough: it counts in steps between cells, so it stays too near to an outer corner, and where two steps meet
// diagonally it does not see the higher one at all (every cell is within a step of the one beside it).
class Clearance final {
public:
    // The volume must be one the Plugin takes: a column is kept for each of its cells.
    Clearance(const CellSolids& solids, const Nav::NavBody& body, const NavVoxel& voxel, const Recast::WalkableBody& cells)
        : volume_(solids.volume), width_(volume_.maximum.x - volume_.minimum.x), depth_(volume_.maximum.z - volume_.minimum.z),
          lift_(cells.maxStep), height_(cells.height),
          columns_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(depth_)) {
        for (const Recast::CellBox& box : solids.boxes) {
            for (std::int32_t z = box.minimum.z; z < box.maximum.z; ++z) {
                for (std::int32_t x = box.minimum.x; x < box.maximum.x; ++x) {
                    columns_[Column(x - volume_.minimum.x, z - volume_.minimum.z)].push_back({box.minimum.y, box.maximum.y});
                }
            }
        }
        // The columns some point of a cell is nearer to than the radius.
        const auto reach = static_cast<std::int32_t>(std::ceil(static_cast<double>(body.radius) / voxel.size)) + 1;
        const auto gap = [&voxel](const std::int32_t cellsAway) { return std::max(0, std::abs(cellsAway) - 1) * voxel.size; };
        for (std::int32_t z = -reach; z <= reach; ++z) {
            for (std::int32_t x = -reach; x <= reach; ++x) {
                const double nearest = std::sqrt(gap(x) * gap(x) + gap(z) * gap(z));
                if (nearest < body.radius - Slack(body.radius / voxel.size) * voxel.size) near_.push_back({x, z});
            }
        }
    }

    [[nodiscard]] bool Holds(const Math::Vec3i cell) const {
        const std::int32_t from = cell.y + lift_;
        const std::int32_t to = cell.y + height_;
        for (const Math::Vec2i offset : near_) {
            const std::int32_t x = cell.x - volume_.minimum.x + offset.x;
            const std::int32_t z = cell.z - volume_.minimum.z + offset.y;
            if (x < 0 || x >= width_ || z < 0 || z >= depth_) continue;
            for (const Span& solid : columns_[Column(x, z)]) {
                if (solid.low < to && solid.high > from) return false;
            }
        }
        return true;
    }

    // The lowest underside over a cell's floor, or higher than any.
    [[nodiscard]] std::int32_t CeilingOver(const Math::Vec3i cell) const {
        std::int32_t lowest = std::numeric_limits<std::int32_t>::max();
        for (const Span& solid : columns_[Column(cell.x - volume_.minimum.x, cell.z - volume_.minimum.z)]) {
            if (solid.low >= cell.y) lowest = std::min(lowest, solid.low);
        }
        return lowest;
    }

private:
    struct Span final {
        std::int32_t low = 0;
        std::int32_t high = 0;
    };
    [[nodiscard]] std::size_t Column(const std::int32_t x, const std::int32_t z) const {
        return static_cast<std::size_t>(z) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x);
    }

    Recast::CellBox volume_;
    std::int32_t width_;
    std::int32_t depth_;
    std::int32_t lift_;
    std::int32_t height_;
    std::vector<std::vector<Span>> columns_;
    std::vector<Math::Vec2i> near_;
};

} // namespace voxel_map_editor::NavParts
