#include "voxel_map_editor/NavBake.hpp"

#include "NavCells.hpp"
#include "NavFloors.hpp"
#include "NavSeams.hpp"
#include "NavTexts.hpp"
#include "NavTiles.hpp"
#include "SurfaceRefusal.hpp"

#include "engine/base/Sha256.hpp"

#include <algorithm>
#include <utility>

namespace voxel_map_editor {

using namespace NavParts;

Error SurfaceRefusal(const Recast::RecastError& cause, const NavVoxel& voxel, const Nav::NavTileKey tile) {
    if (!cause.where) return Refused("Recast", cause);
    return BakeRefused("Recast could not cut the floor" + RangeText(*cause.where, voxel) +
                           " into polygons: move a solid there by a voxel, or choose another voxel size",
                       TileName(tile) + "; " + cause.message);
}

std::string FallbackNote(const Recast::RecastError& cause, const NavVoxel& voxel, const Nav::NavTileKey tile) {
    return TileName(tile) + " was cut the second way (" + std::string(kNavFallbackMethod) + "), so paths over it may be longer: the usual one (" +
           std::string(kNavUsualMethod) + ") failed" + (cause.where ? RangeText(*cause.where, voxel) : std::string()) + ", " +
           cause.message + ". To avoid it, " + (cause.where ? "move a solid there by a voxel, or " : "") + "choose another voxel size";
}

namespace {

// How many cells beyond its radius from a tile a body is still baked with. Whether a cell is kept is decided by what is within
// the radius and the cell beside that, and the first cell beyond a line has to be decided as its own tile does: 2. The rest
// is room to spare.
constexpr std::int32_t kMarginCells = 4;

Result<CutTile> BakeTile(const NavSource& source, const CellSolids& solids, const Recast::WalkableBody& body, const TileCut& cut,
                         const std::size_t index) {
    CutTile tile;
    tile.document.at = source.tiling.tiles[index];
    const CellSolids reached = Within(solids, cut.VolumeOf(index, body.radius + kMarginCells));
    if (reached.boxes.empty()) return tile;
    const Math::Vec3i size = reached.volume.maximum - reached.volume.minimum;
    if (size.x > Recast::kMaxSurfaceSide || size.z > Recast::kMaxSurfaceSide || size.y > Recast::kMaxSurfaceHeight) {
        return Base::Err(BakeRefused("the solids span more cells than a tile holds (4096 sideways, 8190 up): larger voxels are needed",
                                     TileName(tile.document.at)));
    }
    const Clearance clearance(reached, source.body, source.voxel, body);
    auto surface = Recast::BuildWalkableSurface({reached.volume, reached.boxes, body, [&](const Math::Vec3i cell) { return clearance.Holds(cell); },
                                                 [&](const Math::Vec2i column) { return cut.Owner(column.x, column.y) == index; }});
    if (!surface) return Base::Err(SurfaceRefusal(surface.error(), source.voxel, tile.document.at));
    if (surface->polygons.empty()) return tile;
    auto document = TileOf(tile.document.at, *surface);
    if (!document) return Base::Err(std::move(document).error());
    tile.document = std::move(*document);
    tile.regions = std::move(surface->regions);
    if (surface->watershedRefused) tile.secondWay = FallbackNote(*surface->watershedRefused, source.voxel, tile.document.at);
    tile.exits = std::move(surface->exits);
    return tile;
}

} // namespace

Result<BakedNav> BakeNav(const NavSource& source) {
    const auto solids = ToCells(source.solids, source.voxel);
    if (!solids) return Base::Err(solids.error());
    if (solids->boxes.empty()) return Base::Err(BakeRefused("there is nothing solid to stand on"));
    const auto cut = TileCut::Of(source.tiling, source.voxel, solids->volume);
    if (!cut) return Base::Err(cut.error());
    const auto across = [](const double metres, const double unit) { return static_cast<std::int32_t>(Up(metres / unit)); };
    const Recast::WalkableBody body{across(source.body.radius, source.voxel.size), across(source.body.height, source.voxel.height),
                                    Nav::StepUnits(source.body.maxStep, static_cast<float>(source.voxel.height))};
    std::vector<CutTile> tiles;
    for (std::size_t t = 0; t < source.tiling.tiles.size(); ++t) {
        auto tile = BakeTile(source, *solids, body, *cut, t);
        if (!tile) return Base::Err(std::move(tile).error());
        tiles.push_back(std::move(*tile));
    }
    if (auto added = AddSeams(tiles, *cut); !added) return Base::Err(std::move(added).error());
    std::erase_if(tiles, [](const CutTile& tile) { return tile.document.polygons.empty(); });
    if (tiles.empty()) return Base::Err(BakeRefused("the body '" + source.body.name + "' can stand nowhere"));

    BakedNav baked;
    Nav::NavMeshDocument mesh{source.mapSha256,
                              source.settingsSha256,
                              std::string(kNavBuildVersion),
                              source.body,
                              static_cast<float>(source.voxel.size),
                              static_cast<float>(source.voxel.height),
                              {}};
    for (CutTile& tile : tiles) {
        Nav::NavTileDocument& document = tile.document;
        baked.vertices += document.vertices.size();
        baked.polygons += document.polygons.size();
        baked.floors += document.floors.size();
        if (!tile.secondWay.empty()) baked.notes.push_back(tile.secondWay);
        std::string text = TileText(document);
        document.textSha256 = Base::Sha256(AsBytes(text));
        const std::string file = TileFile(document);
        mesh.tiles.push_back({document.at, file, document.textSha256, std::string(tile.secondWay.empty() ? kNavUsualMethod : kNavFallbackMethod)});
        baked.tiles.push_back({file, std::move(text)});
    }
    baked.index = IndexText(mesh);
    std::vector<std::string_view> texts;
    for (const BakedTile& tile : baked.tiles) texts.push_back(tile.text);
    const auto read = ReadBack(baked.index, texts);
    if (!read) return Base::Err(read.error());
    const bool same = read->index == mesh && std::equal(read->tiles.begin(), read->tiles.end(), tiles.begin(), tiles.end(),
                                                        [](const Nav::NavTileDocument& document, const CutTile& tile) { return document == tile.document; });
    if (!same) return Base::Err(BakeRefused("the navigation data reads back different"));
    return baked;
}

} // namespace voxel_map_editor
