#include "NavCells.hpp"

#include <string>

namespace voxel_map_editor::NavParts {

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
        if (out.boxes.empty()) out.volume = box;
        out.volume.minimum = {std::min(out.volume.minimum.x, box.minimum.x), std::min(out.volume.minimum.y, box.minimum.y),
                              std::min(out.volume.minimum.z, box.minimum.z)};
        out.volume.maximum = {std::max(out.volume.maximum.x, box.maximum.x), std::max(out.volume.maximum.y, box.maximum.y),
                              std::max(out.volume.maximum.z, box.maximum.z)};
        out.boxes.push_back(box);
    }
    return out;
}

} // namespace voxel_map_editor::NavParts
