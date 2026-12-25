#include "voxel_map_editor/NavBake.hpp"

#include "NavCells.hpp"
#include "NavFloors.hpp"
#include "NavTexts.hpp"
#include "SurfaceRefusal.hpp"

#include "engine/base/Sha256.hpp"

#include <utility>

namespace voxel_map_editor {

using namespace NavParts;

Error SurfaceRefusal(const Recast::RecastError& cause, const NavSource& source) {
    if (!cause.where) return Refused("Recast", cause);
    return BakeRefused("Recast could not cut the floor" + RangeText(*cause.where, source.voxel) +
                           " into polygons: move a solid there by a voxel, or choose another voxel size",
                       TileName(source.tile) + "; " + cause.message);
}

std::string FallbackNote(const Recast::RecastError& cause, const NavSource& source) {
    return TileName(source.tile) + " was cut the second way (" + std::string(kNavFallbackMethod) + "), so paths over it may be longer: the usual one (" +
           std::string(kNavUsualMethod) + ") failed" + (cause.where ? RangeText(*cause.where, source.voxel) : std::string()) + ", " +
           cause.message + ". To avoid it, " + (cause.where ? "move a solid there by a voxel, or " : "") + "choose another voxel size";
}

Result<BakedNav> BakeNav(const NavSource& source) {
    const auto cells = ToCells(source.solids, source.voxel);
    if (!cells) return Base::Err(cells.error());
    const CellSolids& solids = *cells;
    if (solids.boxes.empty()) return Base::Err(BakeRefused("there is nothing solid to stand on"));
    const Math::Vec3i size = solids.volume.maximum - solids.volume.minimum;
    if (size.x > Recast::kMaxSurfaceSide || size.z > Recast::kMaxSurfaceSide || size.y > Recast::kMaxSurfaceHeight) {
        return Base::Err(BakeRefused("the solids span more cells than a tile holds (4096 sideways, 8190 up): larger voxels are needed"));
    }
    const auto across = [](const double metres, const double unit) { return static_cast<std::int32_t>(Up(metres / unit)); };
    const Recast::WalkableBody body{across(source.body.radius, source.voxel.size), across(source.body.height, source.voxel.height),
                                    static_cast<std::int32_t>(Down(source.body.maxStep / source.voxel.height))};
    const Clearance clearance(solids, source.body, source.voxel, body);
    auto surface = Recast::BuildWalkableSurface(
        {solids.volume, solids.boxes, body, [&clearance](const Math::Vec3i cell) { return clearance.Holds(cell); }});
    if (!surface) return Base::Err(SurfaceRefusal(surface.error(), source));
    if (surface->polygons.empty()) return Base::Err(BakeRefused("the body '" + source.body.name + "' can stand nowhere"));
    auto tile = TileOf(source.tile, *surface);
    if (!tile) return Base::Err(std::move(tile).error());

    BakedNav baked;
    baked.vertices = tile->vertices.size();
    baked.polygons = tile->polygons.size();
    baked.floors = tile->floors.size();
    if (surface->watershedRefused) baked.notes.push_back(FallbackNote(*surface->watershedRefused, source));
    baked.tile = TileText(*tile);
    const std::string sha256 = Base::Sha256(AsBytes(baked.tile));
    tile->textSha256 = sha256;
    baked.tileFile = std::string(kNavTileDirectory) + "/t_" + std::to_string(source.tile.x) + "_" + std::to_string(source.tile.z) +
                     "_" + sha256.substr(0, 16) + ".json";
    const Nav::NavMeshDocument mesh{source.mapSha256,
                                    source.settingsSha256,
                                    std::string(kNavBuildVersion),
                                    source.body,
                                    static_cast<float>(source.voxel.size),
                                    static_cast<float>(source.voxel.height),
                                    {{source.tile, baked.tileFile, sha256, std::string(surface->watershedRefused ? kNavFallbackMethod : kNavUsualMethod)}}};
    baked.index = IndexText(mesh);
    const auto read = ReadBack(baked.index, baked.tile);
    if (!read) return Base::Err(read.error());
    if (read->index != mesh || read->tile != *tile) {
        return Base::Err(BakeRefused("the navigation data reads back different"));
    }
    return baked;
}

} // namespace voxel_map_editor
