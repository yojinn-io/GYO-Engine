#pragma once

// A baked chunk as what mesh_render draws (the tool's own region -> Mesh3d, about the game's RegionPictureOf in size,
// games/object_fps_pvp/src/data/ArenaMap.cpp:87-106, which a tool may not call): the voxel_map Module's expansion as a
// held model, the palette as a held image.

#include "engine/image/ImageData.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

#include <memory>

namespace voxel_map_editor::gui {

// One node, one mesh of the geometry's triangles (its colliders are not drawn).
[[nodiscard]] std::shared_ptr<const GYO::Engine::Model::ModelData> ModelOf(GYO::Engine::VoxelMap::VoxelGeometry geometry);
// The box of the vertices, in world space (the expansion places them); a geometry without vertices has the empty box
// at the origin.
[[nodiscard]] GYO::Engine::Math::Aabb BoundsOf(const GYO::Engine::Model::ModelData& model) noexcept;
[[nodiscard]] std::shared_ptr<const GYO::Engine::Image::ImageData> ImageOf(GYO::Engine::VoxelMap::VoxelPaletteImage palette);

} // namespace voxel_map_editor::gui
