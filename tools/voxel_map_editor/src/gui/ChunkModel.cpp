#include "gui/ChunkModel.hpp"

#include <algorithm>
#include <utility>

namespace voxel_map_editor::gui {

namespace Image = GYO::Engine::Image;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;
namespace VM = GYO::Engine::VoxelMap;

std::shared_ptr<const Model::ModelData> ModelOf(VM::VoxelGeometry geometry) {
    Model::ModelData model;
    model.nodes.push_back(Model::Node{});
    Model::Mesh mesh;
    mesh.positions = std::move(geometry.positions);
    mesh.normals = std::move(geometry.normals);
    mesh.uvs = std::move(geometry.uvs);
    mesh.indices = std::move(geometry.indices);
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const Model::ModelData>(std::move(model));
}

Math::Aabb BoundsOf(const Model::ModelData& model) noexcept {
    const auto& positions = model.meshes.front().positions;
    if (positions.empty()) return {};
    Math::Vec3 low = positions.front();
    Math::Vec3 high = positions.front();
    for (const Math::Vec3& p : positions) {
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    return {low, high};
}

std::shared_ptr<const Image::ImageData> ImageOf(VM::VoxelPaletteImage palette) {
    return std::make_shared<const Image::ImageData>(palette.width, palette.height, Image::ColorSpace::Srgb,
                                                     std::move(palette.pixels));
}

} // namespace voxel_map_editor::gui
