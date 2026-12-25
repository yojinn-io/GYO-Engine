#include "NavCells.hpp"

#include <string>

namespace voxel_map_editor::NavParts {

namespace {

void Add(CellSolids& solids, const Recast::CellBox& box) {
    Recast::CellBox& volume = solids.volume;
    if (solids.boxes.empty()) volume = box;
    volume.minimum = {std::min(volume.minimum.x, box.minimum.x), std::min(volume.minimum.y, box.minimum.y), std::min(volume.minimum.z, box.minimum.z)};
    volume.maximum = {std::max(volume.maximum.x, box.maximum.x), std::max(volume.maximum.y, box.maximum.y), std::max(volume.maximum.z, box.maximum.z)};
    solids.boxes.push_back(box);
}

} // namespace

Result<CellSolids> ToCells(const std::span<const Math::Aabbd> solids, const NavVoxel& voxel) {
    CellSolids out;
    bool inRange = true;
    bool whole = true;
    const auto cells = [&](const double metres, const double unit) {
        const double at = std::round(metres / unit);
        if (!(std::abs(at) <= Nav::kNavCoordinateLimit)) {
            inRange = false;
            return 0;
        }
        whole = whole && std::abs(metres / unit - at) <= Slack(at);
        return static_cast<std::int32_t>(at);
    };
    const auto corner = [&](const Math::Vec3d& at) {
        return Math::Vec3i{cells(at.x, voxel.size), cells(at.y, voxel.height), cells(at.z, voxel.size)};
    };
    for (const Math::Aabbd& solid : solids) {
        const Recast::CellBox box{corner(solid.minimum), corner(solid.maximum)};
        const std::string where = PointText(solid.minimum) + " to " + PointText(solid.maximum);
        if (!inRange) return Base::Err(BakeRefused("a solid is more than 2^20 cells from the origin", where));
        if (!whole) {
            return Base::Err(BakeRefused("a solid is not on whole voxels: move its sides onto them, or choose a voxel size and "
                                         "height that divide them",
                                         where));
        }
        Add(out, box);
    }
    return out;
}

CellSolids Within(const CellSolids& solids, const Recast::CellBox& volume) {
    CellSolids out;
    const Math::Vec3i& low = volume.minimum;
    const Math::Vec3i& high = volume.maximum;
    for (const Recast::CellBox& box : solids.boxes) {
        const Recast::CellBox part{{std::max(box.minimum.x, low.x), std::max(box.minimum.y, low.y), std::max(box.minimum.z, low.z)},
                                   {std::min(box.maximum.x, high.x), std::min(box.maximum.y, high.y), std::min(box.maximum.z, high.z)}};
        if (part.minimum.x < part.maximum.x && part.minimum.y < part.maximum.y && part.minimum.z < part.maximum.z) Add(out, part);
    }
    return out;
}

} // namespace voxel_map_editor::NavParts
