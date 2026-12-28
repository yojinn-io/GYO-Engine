#include "client/BoxModel.hpp"

#include "object_fps_pvp/present/BlockBodies.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

namespace {

// The middle of a pixel of a picture that is one row.
Math::Vec2 PixelOf(const std::size_t pixel, const std::size_t row) {
    return {(static_cast<float>(pixel) + 0.5F) / static_cast<float>(row), 0.5F};
}

// Adds a box's six faces; uvOf: where in the picture a face (present::BoxFace) has its colour.
template <typename UvOf>
void AddBox(Model::Mesh& mesh, const Math::Aabb& box, const UvOf& uvOf) {
    const Math::Vec3 low = box.minimum;
    const Math::Vec3 high = box.maximum;
    // Each face: its outward normal and its four corners clockwise seen from outside.
    struct Face {
        present::BoxFace which;
        Math::Vec3 normal;
        std::array<Math::Vec3, 4> corners;
    };
    const std::array<Face, present::kBoxFaceCount> faces{{
        {present::BoxFace::PosX, {1, 0, 0}, {{{high.x, low.y, high.z}, {high.x, low.y, low.z}, {high.x, high.y, low.z}, {high.x, high.y, high.z}}}},
        {present::BoxFace::NegX, {-1, 0, 0}, {{{low.x, low.y, low.z}, {low.x, low.y, high.z}, {low.x, high.y, high.z}, {low.x, high.y, low.z}}}},
        {present::BoxFace::PosY, {0, 1, 0}, {{{low.x, high.y, high.z}, {high.x, high.y, high.z}, {high.x, high.y, low.z}, {low.x, high.y, low.z}}}},
        {present::BoxFace::NegY, {0, -1, 0}, {{{low.x, low.y, low.z}, {high.x, low.y, low.z}, {high.x, low.y, high.z}, {low.x, low.y, high.z}}}},
        {present::BoxFace::PosZ, {0, 0, 1}, {{{low.x, low.y, high.z}, {high.x, low.y, high.z}, {high.x, high.y, high.z}, {low.x, high.y, high.z}}}},
        {present::BoxFace::NegZ, {0, 0, -1}, {{{high.x, low.y, low.z}, {low.x, low.y, low.z}, {low.x, high.y, low.z}, {high.x, high.y, low.z}}}},
    }};
    for (const Face& face : faces) {
        const Math::Vec2 uv = uvOf(face.which);
        const auto first = static_cast<std::uint32_t>(mesh.positions.size());
        for (const Math::Vec3& corner : face.corners) {
            mesh.positions.push_back(corner);
            mesh.normals.push_back(face.normal);
            mesh.uvs.push_back(uv);
        }
        // Turned round: a front face is counter-clockwise on the screen (Mesh::indices), and a light counts by it.
        for (const std::uint32_t corner : {0U, 2U, 1U, 0U, 3U, 2U}) mesh.indices.push_back(first + corner);
    }
}

std::shared_ptr<const Model::ModelData> ModelOf(Model::Mesh mesh, const char* name) {
    auto model = std::make_shared<Model::ModelData>();
    model->nodes.push_back(Model::Node{.name = name});
    mesh.name = name;
    mesh.node = 0;
    model->meshes.push_back(std::move(mesh));
    return model;
}

} // namespace

std::shared_ptr<const Model::ModelData> BoxModel(const Math::Vec3 size, const Math::Vec3 origin) {
    const Math::Vec3 low{-origin.x * size.x, -origin.y * size.y, -origin.z * size.z};
    Model::Mesh mesh;
    AddBox(mesh, Math::Aabb{low, low + size},
           [](const present::BoxFace face) { return PixelOf(static_cast<std::size_t>(face), present::kBoxFaceCount); });
    return ModelOf(std::move(mesh), "box");
}

std::shared_ptr<const Model::ModelData> BoxesModel(const std::span<const PaintedBox> boxes, const std::size_t colors) {
    Model::Mesh mesh;
    for (const PaintedBox& box : boxes) {
        AddBox(mesh, box.box, [&](present::BoxFace) { return PixelOf(box.color, colors); });
    }
    return ModelOf(std::move(mesh), "boxes");
}

} // namespace object_fps_pvp::client
