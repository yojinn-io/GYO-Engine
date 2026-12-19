#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/model/ModelData.hpp"
#include "engine/model/Tangents.hpp"

// The tangents of normal mapping (model.zh-Hant.md section 2; render-pipeline
// declaration 19.3 point 8): GenerateTangents on meshes written here, where
// MikkTSpace's answer is known. Model space is left-handed (+X right, +Y up,
// +Z forward) and uv (0, 0) is the texture's top-left corner, so on a quad
// facing a camera that looks along +Z, u grows to the right and v downwards.

using namespace GYO::Engine;
using Math::Vec2;
using Math::Vec3;
using Model::Mesh;

namespace {

bool Near(const float a, const float b, const float epsilon = 1.0e-4F) { return std::fabs(a - b) <= epsilon; }

Vec3 TangentOf(const Mesh& mesh, const std::uint32_t v) { return {mesh.tangents[v][0], mesh.tangents[v][1], mesh.tangents[v][2]}; }

// w * cross(normal, tangent): where the normal map's green points.
Vec3 BitangentOf(const Mesh& mesh, const std::uint32_t v) {
    return Math::Cross(mesh.normals[v], TangentOf(mesh, v)) * mesh.tangents[v][3];
}

bool NearVec(const Vec3 a, const Vec3 b) { return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z); }

// The unit square at z 0 facing -Z (towards a camera that looks along +Z), counter-clockwise on that camera's
// screen; uv the texture laid on it upright (its top-left corner at the square's top-left).
Mesh Square() {
    Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    mesh.normals = {{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}};
    mesh.uvs = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    mesh.indices = {0, 1, 2, 0, 2, 3};
    return mesh;
}

} // namespace

TEST_CASE("GenerateTangents: an upright texture's tangent is where u grows and its bitangent where v falls (up)") {
    Mesh mesh = Square();
    REQUIRE(Model::GenerateTangents(mesh));
    REQUIRE(mesh.tangents.size() == mesh.positions.size());
    CHECK(mesh.positions.size() == 4);
    for (std::uint32_t v = 0; v < 4; ++v) {
        CAPTURE(v);
        CHECK_MESSAGE(NearVec(TangentOf(mesh, v), {1, 0, 0}), "[tg-upright-tangent] the tangent points +X, where u grows");
        CHECK_MESSAGE(NearVec(BitangentOf(mesh, v), {0, 1, 0}),
                      "[tg-upright-bitangent] w * cross(N, T) points +Y: up in the texture, where v falls (a normal map's green)");
        CHECK_MESSAGE(std::fabs(mesh.tangents[v][3]) == 1.0F, "[tg-sign] w is +1 or -1");
    }
}

TEST_CASE("GenerateTangents: a texture mirrored in u flips the tangent and its sign; the bitangent still up") {
    Mesh mesh = Square();
    for (Vec2& uv : mesh.uvs) uv.x = 1.0F - uv.x;
    REQUIRE(Model::GenerateTangents(mesh));
    Mesh upright = Square();
    REQUIRE(Model::GenerateTangents(upright));
    for (std::uint32_t v = 0; v < 4; ++v) {
        CAPTURE(v);
        CHECK_MESSAGE(NearVec(TangentOf(mesh, v), {-1, 0, 0}), "[tg-mirror-tangent] u grows to the left");
        CHECK_MESSAGE(mesh.tangents[v][3] == -upright.tangents[v][3], "[tg-mirror-sign] the sign is the other one");
        CHECK_MESSAGE(NearVec(BitangentOf(mesh, v), {0, 1, 0}), "[tg-mirror-bitangent] v still falls upwards");
    }
}

TEST_CASE("GenerateTangents: a texture turned a quarter follows it") {
    Mesh mesh = Square();
    // u grows up the square, v to the right: (x, y) has uv (y, x).
    for (std::uint32_t v = 0; v < 4; ++v) mesh.uvs[v] = {mesh.positions[v].y, mesh.positions[v].x};
    REQUIRE(Model::GenerateTangents(mesh));
    for (std::uint32_t v = 0; v < 4; ++v) {
        CAPTURE(v);
        CHECK_MESSAGE(NearVec(TangentOf(mesh, v), {0, 1, 0}), "[tg-turned-tangent] u grows up");
        CHECK_MESSAGE(NearVec(BitangentOf(mesh, v), {-1, 0, 0}), "[tg-turned-bitangent] v falls to the left");
    }
}

TEST_CASE("GenerateTangents: a vertex whose corners get two tangents is split; the rest kept") {
    // Two squares side by side sharing the edge x = 1, the right one's texture mirrored in u about that edge (a
    // symmetric model's uv seam): the shared vertices have one uv, but the left face's tangent is +X, the right's -X.
    Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {2, 0, 0}, {2, 1, 0}};
    mesh.normals.assign(6, Vec3{0, 0, -1});
    mesh.uvs = {{0, 1}, {1, 1}, {1, 0}, {0, 0}, {0, 1}, {0, 0}};
    mesh.indices = {0, 1, 2, 0, 2, 3, 1, 4, 5, 1, 5, 2};
    mesh.skin = 0;
    mesh.vertexJoints.assign(6, std::array<std::uint16_t, 4>{0, 0, 0, 0});
    mesh.vertexJoints[1] = {1, 0, 0, 0};
    mesh.vertexWeights.assign(6, std::array<float, 4>{1, 0, 0, 0});
    REQUIRE(Model::GenerateTangents(mesh));
    CHECK_MESSAGE(mesh.positions.size() == 8, "[tg-split-count] the two shared vertices get a copy each");
    REQUIRE(mesh.tangents.size() == 8);
    REQUIRE(mesh.normals.size() == 8);
    REQUIRE(mesh.uvs.size() == 8);
    REQUIRE(mesh.vertexJoints.size() == 8);
    REQUIRE(mesh.vertexWeights.size() == 8);
    for (std::size_t i = 0; i < 6; ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(mesh.indices[i] < 4, "[tg-split-first-kept] the left face keeps its vertices");
        CHECK(NearVec(TangentOf(mesh, mesh.indices[i]), {1, 0, 0}));
    }
    for (std::size_t i = 6; i < 12; ++i) {
        CAPTURE(i);
        const std::uint32_t v = mesh.indices[i];
        CHECK_MESSAGE(NearVec(TangentOf(mesh, v), {-1, 0, 0}), "[tg-split-tangent] the right face's corners have its tangent");
        CHECK_MESSAGE(NearVec(BitangentOf(mesh, v), {0, 1, 0}), "[tg-split-bitangent] both faces' bitangents are up");
    }
    // The copies are the shared vertices, every value kept.
    for (const std::uint32_t copy : {std::uint32_t{6}, std::uint32_t{7}}) {
        CAPTURE(copy);
        const std::uint32_t of = mesh.positions[copy].y == 0.0F ? 1 : 2;
        CHECK_MESSAGE(NearVec(mesh.positions[copy], mesh.positions[of]), "[tg-split-values] the copy is at its vertex");
        CHECK(mesh.uvs[copy].x == mesh.uvs[of].x);
        CHECK(mesh.uvs[copy].y == mesh.uvs[of].y);
        CHECK(mesh.vertexJoints[copy] == mesh.vertexJoints[of]);
        CHECK(mesh.vertexWeights[copy] == mesh.vertexWeights[of]);
    }
    CHECK(Model::Validate([&] {
              Model::ModelData model;
              model.nodes.resize(2);
              model.nodes[1].parent = 0;
              Model::Skin skin;
              skin.joints = {0, 1};
              skin.inverseBindMatrices = {Math::Matrix4{}, Math::Matrix4{}};
              model.skins.push_back(skin);
              model.meshes.push_back(mesh);
              return model;
          }())
              .has_value());
}

TEST_CASE("GenerateTangents gives a vertex no triangle names a tangent of a unit length and a sign") {
    Mesh mesh = Square();
    mesh.positions.push_back({5, 5, 5});
    mesh.normals.push_back({0, 0, -1});
    mesh.uvs.push_back({0, 0});
    REQUIRE(Model::GenerateTangents(mesh));
    REQUIRE(mesh.tangents.size() == 5);
    CHECK_MESSAGE((mesh.tangents[4] == std::array<float, 4>{1, 0, 0, 1}), "[tg-unnamed] (1, 0, 0, 1)");
}

TEST_CASE("GenerateTangents makes none for a mesh it cannot read") {
    SUBCASE("no uv") {
        Mesh mesh = Square();
        mesh.uvs.clear();
        CHECK_FALSE(Model::GenerateTangents(mesh));
        CHECK(mesh.tangents.empty());
    }
    SUBCASE("a normal short") {
        Mesh mesh = Square();
        mesh.normals.pop_back();
        CHECK_FALSE(Model::GenerateTangents(mesh));
        CHECK(mesh.tangents.empty());
    }
    SUBCASE("indices not three per triangle") {
        Mesh mesh = Square();
        mesh.indices.pop_back();
        CHECK_FALSE(Model::GenerateTangents(mesh));
        CHECK(mesh.tangents.empty());
    }
    SUBCASE("an index naming no vertex") {
        Mesh mesh = Square();
        mesh.indices[4] = 9;
        CHECK_FALSE(Model::GenerateTangents(mesh));
        CHECK(mesh.tangents.empty());
    }
    SUBCASE("joints not one per position") {
        Mesh mesh = Square();
        mesh.vertexJoints.assign(3, std::array<std::uint16_t, 4>{});
        mesh.vertexWeights.assign(4, std::array<float, 4>{1, 0, 0, 0});
        CHECK_FALSE(Model::GenerateTangents(mesh));
        CHECK(mesh.tangents.empty());
    }
}
