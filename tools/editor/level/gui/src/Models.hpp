#pragma once

#include "editor/foundation/gui/Shapes.hpp"

#include "engine/math/geometry/Aabb.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

// The models the picture's pieces are of.
namespace editor::level::gui {

using editor::gui::ArrowModel;
using editor::gui::CubeModel;
using editor::gui::ImageRef;
using editor::gui::ModelRef;
using editor::gui::Shades;

// None for a chunk without faces.
[[nodiscard]] ModelRef ModelOf(const GYO::Engine::VoxelMap::VoxelChunkDocument& chunk, const GYO::Engine::VoxelMap::VoxelMapDocument& index);
[[nodiscard]] ImageRef PaletteOf(const GYO::Engine::VoxelMap::VoxelMapDocument& index);

[[nodiscard]] GYO::Engine::Math::Aabb BoundsOf(const GYO::Engine::Model::ModelData& model) noexcept;

} // namespace editor::level::gui
