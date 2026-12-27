#pragma once

#include "editor/foundation/Project.hpp"
#include "editor/level/Placing.hpp"

#include "engine/voxel_map/VoxelMap.hpp"

#include <cstdint>
#include <optional>
#include <vector>

// A map as its files have it: what its picture and its walls are made of. A map without a scene file has one too.
namespace editor::level {

struct MapShape final {
    GYO::Engine::VoxelMap::VoxelMapDocument index;
    std::vector<GYO::Engine::VoxelMap::VoxelChunkDocument> chunks;
    std::optional<float> floor;
};

// Through the catalog. An error when a file of the map cannot be read.
[[nodiscard]] Result<MapShape> ReadShape(const Project& project, const MapEntry& map);
[[nodiscard]] Solid SolidOf(const MapShape& shape);

// Cutting the roof off. Where a chunk is cut, in its own units; a chunk whose cut did not change looks the same, so from
// one height to another only the chunks between them are done again. A height goes down to a whole unit.
[[nodiscard]] std::int32_t CutIn(const GYO::Engine::VoxelMap::VoxelChunkDocument& chunk,
                                 const GYO::Engine::VoxelMap::VoxelMapDocument& index, float height);
// The faces of a chunk up to its cut, upright ones shortened; there may be none. Without its colliders: it is for a
// picture, which has both sides of a face, or one would see through a cut wall what the mouse does not reach.
[[nodiscard]] GYO::Engine::VoxelMap::VoxelChunkDocument CutChunk(const GYO::Engine::VoxelMap::VoxelChunkDocument& chunk,
                                                                 std::int32_t cut);

} // namespace editor::level
