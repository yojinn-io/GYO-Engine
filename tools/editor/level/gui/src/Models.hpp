#pragma once

#include "engine/image/ImageData.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

#include <memory>

// The models the picture's pieces are of.
namespace editor::level::gui {

using ModelRef = std::shared_ptr<const GYO::Engine::Model::ModelData>;
using ImageRef = std::shared_ptr<const GYO::Engine::Image::ImageData>;

// None for a chunk without faces.
[[nodiscard]] ModelRef ModelOf(const GYO::Engine::VoxelMap::VoxelChunkDocument& chunk, const GYO::Engine::VoxelMap::VoxelMapDocument& index);
[[nodiscard]] ImageRef PaletteOf(const GYO::Engine::VoxelMap::VoxelMapDocument& index);

// A metre each way about its middle; Shades gives its sides the light they are told apart by.
[[nodiscard]] ModelRef CubeModel();
// Flat on the ground, a metre long along +Z from its middle.
[[nodiscard]] ModelRef ArrowModel();
[[nodiscard]] ImageRef Shades();

[[nodiscard]] GYO::Engine::Math::Aabb BoundsOf(const GYO::Engine::Model::ModelData& model) noexcept;

} // namespace editor::level::gui
