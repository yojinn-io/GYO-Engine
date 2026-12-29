#include "Models.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace editor::level::gui {
namespace {

namespace Image = GYO::Engine::Image;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;
namespace VoxelMap = GYO::Engine::VoxelMap;

// Of the sides across X, across Y and across Z.
constexpr std::array<std::uint8_t, 3> kShades{200, 255, 160};

ModelRef Held(Model::Mesh mesh) {
    Model::ModelData model;
    model.nodes.push_back(Model::Node{});
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const Model::ModelData>(std::move(model));
}

// A flat piece of points around its edge.
void Add(Model::Mesh& mesh, const std::vector<Math::Vec3>& around, const Math::Vec3 normal, const std::size_t shade) {
    const auto first = static_cast<std::uint32_t>(mesh.positions.size());
    for (const Math::Vec3 point : around) {
        mesh.positions.push_back(point);
        mesh.normals.push_back(normal);
        mesh.uvs.push_back({(static_cast<float>(shade) + 0.5F) / static_cast<float>(kShades.size()), 0.5F});
    }
    for (std::uint32_t next = 2; next < around.size(); ++next) mesh.indices.insert(mesh.indices.end(), {first, first + next - 1, first + next});
}

} // namespace

ModelRef ModelOf(const VoxelMap::VoxelChunkDocument& chunk, const VoxelMap::VoxelMapDocument& index) {
    if (chunk.quads.empty()) return nullptr;
    VoxelMap::VoxelGeometry geometry = VoxelMap::ExpandVoxelChunk(chunk, index);
    Model::Mesh mesh;
    mesh.positions = std::move(geometry.positions);
    mesh.normals = std::move(geometry.normals);
    mesh.uvs = std::move(geometry.uvs);
    mesh.indices = std::move(geometry.indices);
    return Held(std::move(mesh));
}

ImageRef PaletteOf(const VoxelMap::VoxelMapDocument& index) {
    VoxelMap::VoxelPaletteImage palette = VoxelMap::ExpandVoxelPalette(index);
    return std::make_shared<const Image::ImageData>(palette.width, palette.height, Image::ColorSpace::Srgb, std::move(palette.pixels));
}

ModelRef CubeModel() {
    static const ModelRef model = [] {
        Model::Mesh mesh;
        for (const std::size_t axis : {0U, 1U, 2U}) {
            for (const float side : {-0.5F, 0.5F}) {
                const auto point = [&](const float a, const float b) {
                    std::array<float, 3> at{};
                    at[axis] = side;
                    at[(axis + 1) % 3] = a;
                    at[(axis + 2) % 3] = b;
                    return Math::Vec3{at[0], at[1], at[2]};
                };
                Add(mesh, {point(-0.5F, -0.5F), point(0.5F, -0.5F), point(0.5F, 0.5F), point(-0.5F, 0.5F)},
                    (point(0, 0)) * 2.0F, axis);
            }
        }
        return Held(std::move(mesh));
    }();
    return model;
}

ModelRef ArrowModel() {
    static const ModelRef model = [] {
        Model::Mesh mesh;
        Add(mesh, {{-0.08F, 0, 0}, {0.08F, 0, 0}, {0.08F, 0, 0.6F}, {-0.08F, 0, 0.6F}}, {0, 1, 0}, 1);
        Add(mesh, {{-0.25F, 0, 0.6F}, {0.25F, 0, 0.6F}, {0, 0, 1}}, {0, 1, 0}, 1);
        return Held(std::move(mesh));
    }();
    return model;
}

ImageRef Shades() {
    static const ImageRef image = [] {
        std::vector<std::uint8_t> pixels;
        for (const std::uint8_t shade : kShades) pixels.insert(pixels.end(), {shade, shade, shade, 255});
        return std::make_shared<const Image::ImageData>(static_cast<std::uint32_t>(kShades.size()), 1U, Image::ColorSpace::Srgb, std::move(pixels));
    }();
    return image;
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
