#include "editor/level/MapShape.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace editor::level {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace VoxelMap = GYO::Engine::VoxelMap;

constexpr auto kChunk = static_cast<std::int32_t>(VoxelMap::kChunkUnits);

// How far up a face goes; the underside of something is there once the cut is above it.
std::int32_t TopOf(const VoxelMap::VoxelQuad& quad) {
    if (quad.face == VoxelMap::VoxelFace::PositiveY) return quad.y;
    return quad.y + (quad.face == VoxelMap::VoxelFace::NegativeY ? 1 : quad.height);
}

} // namespace

Result<MapShape> ReadShape(const Project& project, const MapEntry& map) {
    const Asset::CatalogEntry* found = nullptr;
    if (project.catalogs) {
        for (const Asset::Catalog& catalog : project.catalogs->catalogs) {
            for (const Asset::CatalogEntry& entry : catalog.assets) {
                if (entry.id.Text() == map.map) found = &entry;
            }
        }
    }
    if (found == nullptr) return Base::Err(Error::Make(ErrorCode::Unknown, "the catalogs have no such map", map.map));
    const auto text = ReadText(project.PathOf(found->path));
    if (!text) return Base::Err(text.error());
    auto index = VoxelMap::ParseVoxelMap(*text);
    if (!index) return Base::Err(detail::Invalid("not a map", Base::CauseDetail(index.error(), found->path)));
    std::vector<VoxelMap::VoxelChunkDocument> chunks;
    for (const VoxelMap::VoxelMapRegion& region : index->regions) {
        const auto path = Asset::ResolveReferencePath(found->path, region.file);
        if (!path) return Base::Err(detail::Invalid("not the name of a file", region.file));
        const auto regionText = ReadText(project.PathOf(*path));
        if (!regionText) return Base::Err(regionText.error());
        auto read = VoxelMap::ParseVoxelRegion(*regionText, *index, region.at);
        if (!read) return Base::Err(detail::Invalid("not a part of the map", Base::CauseDetail(read.error(), *path)));
        std::ranges::move(read->chunks, std::back_inserter(chunks));
    }
    return MapShape{std::move(*index), std::move(chunks), map.floor ? std::optional(static_cast<float>(*map.floor)) : std::nullopt};
}

Solid SolidOf(const MapShape& shape) {
    VoxelMap::VoxelGeometry geometry;
    for (const VoxelMap::VoxelChunkDocument& chunk : shape.chunks) {
        VoxelMap::AppendVoxelChunk(geometry, {chunk.at, {}, chunk.colliders}, shape.index);
    }
    return Solid(std::move(geometry.colliders), shape.floor);
}

std::int32_t CutIn(const VoxelMap::VoxelChunkDocument& chunk, const VoxelMap::VoxelMapDocument& index, const float height) {
    if (chunk.quads.empty()) return 0;
    std::int32_t lowest = kChunk;
    std::int32_t highest = 0;
    for (const VoxelMap::VoxelQuad& quad : chunk.quads) {
        lowest = std::min(lowest, quad.y);
        highest = std::max(highest, TopOf(quad));
    }
    // From the chunk's foot. In floating point until it is in the chunk's range: no cut is an infinite height.
    const double units = std::floor(static_cast<double>(height) / index.cellSize * VoxelMap::kUnitsPerCell + 1e-3) -
                         static_cast<double>(VoxelMap::kUnitsPerCell) * index.origin.y - static_cast<double>(kChunk) * chunk.at.y;
    // One below the lowest face shows none.
    return static_cast<std::int32_t>(std::clamp(units, lowest - 1.0, static_cast<double>(highest)));
}

VoxelMap::VoxelChunkDocument CutChunk(const VoxelMap::VoxelChunkDocument& chunk, const std::int32_t cut) {
    VoxelMap::VoxelChunkDocument shown;
    shown.at = chunk.at;
    for (VoxelMap::VoxelQuad quad : chunk.quads) {
        const bool isTop = quad.face == VoxelMap::VoxelFace::PositiveY;
        if (isTop ? quad.y > cut : quad.y >= cut) continue;
        // The height of a flat face is along the ground.
        if (!isTop && quad.face != VoxelMap::VoxelFace::NegativeY) quad.height = std::min(quad.height, cut - quad.y);
        shown.quads.push_back(quad);
    }
    return shown;
}

} // namespace editor::level
