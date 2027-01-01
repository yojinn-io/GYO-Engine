#include "Models.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace editor::level::gui {
namespace {

namespace Image = GYO::Engine::Image;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;
namespace VoxelMap = GYO::Engine::VoxelMap;

} // namespace

ModelRef ModelOf(const VoxelMap::VoxelChunkDocument& chunk, const VoxelMap::VoxelMapDocument& index) {
    if (chunk.quads.empty()) return nullptr;
    VoxelMap::VoxelGeometry geometry = VoxelMap::ExpandVoxelChunk(chunk, index);
    Model::Mesh mesh;
    mesh.positions = std::move(geometry.positions);
    mesh.normals = std::move(geometry.normals);
    mesh.uvs = std::move(geometry.uvs);
    mesh.indices = std::move(geometry.indices);
    return editor::gui::ModelOfMesh(std::move(mesh));
}

ImageRef PaletteOf(const VoxelMap::VoxelMapDocument& index) {
    VoxelMap::VoxelPaletteImage palette = VoxelMap::ExpandVoxelPalette(index);
    return std::make_shared<const Image::ImageData>(palette.width, palette.height, Image::ColorSpace::Srgb, std::move(palette.pixels));
}

Math::Aabb BoundsOf(const Model::ModelData& model) noexcept {
    const auto& positions = model.meshes.front().positions;
    if (positions.empty()) return {};
    Math::Aabb bounds{positions.front(), positions.front()};
    for (const Math::Vec3 p : positions) {
        bounds.minimum = {std::min(bounds.minimum.x, p.x), std::min(bounds.minimum.y, p.y), std::min(bounds.minimum.z, p.z)};
        bounds.maximum = {std::max(bounds.maximum.x, p.x), std::max(bounds.maximum.y, p.y), std::max(bounds.maximum.z, p.z)};
    }
    return bounds;
}

} // namespace editor::level::gui
