#include "editor/foundation/gui/Shapes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace editor::gui {
namespace {

namespace Image = GYO::Engine::Image;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

// Of the sides across X, across Y and across Z.
constexpr std::array<std::uint8_t, 3> kShades{200, 255, 160};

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

ModelRef ModelOfMesh(Model::Mesh mesh) {
    Model::ModelData model;
    model.nodes.push_back(Model::Node{});
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const Model::ModelData>(std::move(model));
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
        return ModelOfMesh(std::move(mesh));
    }();
    return model;
}

ModelRef ArrowModel() {
    static const ModelRef model = [] {
        Model::Mesh mesh;
        Add(mesh, {{-0.08F, 0, 0}, {0.08F, 0, 0}, {0.08F, 0, 0.6F}, {-0.08F, 0, 0.6F}}, {0, 1, 0}, 1);
        Add(mesh, {{-0.25F, 0, 0.6F}, {0.25F, 0, 0.6F}, {0, 0, 1}}, {0, 1, 0}, 1);
        return ModelOfMesh(std::move(mesh));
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

} // namespace editor::gui
