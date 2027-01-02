#include "editor/level/Terrain.hpp"

#include "editor/foundation/Values.hpp"

#include "BakeTerrain.hpp"

#include "engine/voxel_map/VoxelMapLoaders.hpp"

#include "voxel_map_editor/ChunkedMap.hpp"

#include <cmath>
#include <utility>

namespace editor::level {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Grids = voxel_map_editor;
namespace VoxelMap = GYO::Engine::VoxelMap;

constexpr std::string_view kFilePlace = "{file}";

// "r_0_0_50fa801b2d7c2f45" of "regions/r_0_0_50fa801b2d7c2f45.json".
std::string NameOf(const std::string& file) {
    const std::size_t from = file.rfind('/') + 1; // 0 without one
    return file.substr(from, file.rfind('.') - from);
}

} // namespace

Result<Terrain> BakeTerrain(const NewMap::Terrain& how, const std::string_view map, const Grids::GridDocument& grid) {
    const auto refused = [&](const Grids::Error& error) { return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the ground cannot be baked", Base::CauseDetail(error, map))); };
    std::string source = Grids::WriteGrid(grid);
    auto baked = Grids::BakeMap(grid);
    if (!baked) return refused(baked.error());
    auto text = Grids::WriteMap(*baked, Grids::AsBytes(source));
    if (!text) return refused(text.error());

    const std::string folder = WithId(how.folder, map) + "/";
    std::string region = WithId(how.region, map);
    const std::size_t place = region.find(kFilePlace); // there, or the description is not read
    Terrain terrain{{SourceOf(how, map), std::move(source)}, {}, {}, {std::move(baked->index), {}, {}}};
    for (auto& [at, chunk] : baked->chunks) terrain.shape.chunks.push_back(std::move(chunk));
    for (Grids::MapRegionText& part : text->regions) {
        std::string id = region;
        id.replace(place, kFilePlace.size(), NameOf(part.file));
        terrain.registrations.push_back({std::move(id), std::string(Asset::AssetTypeName<VoxelMap::VoxelRegionDocument>::value), folder + part.file});
        terrain.baked.push_back({folder + part.file, std::move(part.text)});
    }
    const std::string index = folder + std::string(Grids::kMapIndexFile);
    terrain.registrations.push_back({WithId(how.map, map), std::string(Asset::AssetTypeName<VoxelMap::VoxelMapAsset>::value), index});
    terrain.baked.push_back({index, std::move(text->index)});
    return terrain;
}

std::string SourceOf(const NewMap::Terrain& how, const std::string_view map) { return WithId(how.source, map) + "/terrain.voxel_grid.json"; }

Result<Terrain> FlatTerrain(const NewMap::Terrain& how, const std::string_view map, const std::uint32_t width, const std::uint32_t depth) {
    Grids::GridDocument grid;
    grid.cellSize = static_cast<float>(how.cell);
    grid.shapes = Grids::DefaultShapes(); // the first is the whole cell
    grid.blocks = {{"ground", 0, {120, 150, 90, 255}}};
    // Whole ones, but for what a division leaves.
    const auto cells = [&](const std::uint32_t metres) { return static_cast<std::int32_t>(std::ceil(metres / how.cell - 1e-6)); };
    for (std::int32_t z = 0; z < cells(depth); ++z) {
        for (std::int32_t x = 0; x < cells(width); ++x) grid.Set({x, -1, z}, {1, 0});
    }
    return BakeTerrain(how, map, grid);
}

} // namespace editor::level
