// The 3D pipeline's functions and the composing of cameras (docs/architecture/target/v2/render.zh-Hant.md section 8,
// RD-7 to RD-9): one camera's Pass3D (order of the groups, distance, layers, retained and per-frame geometry), CPU
// skinning, the retained model meshes, ComposePasses (camera order, the clears). No World, no backend. Tags "[p3-...]"
// and "[cp-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <ostream>
#include <string>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/Shadows.hpp"
#include "engine/transform/Transform.hpp"

namespace C = GYO::Engine::Camera;
namespace Md = GYO::Engine::Model;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

namespace {

M::Matrix4 At(const float x, const float y, const float z) {
    T::Transform t;
    t.translation = {x, y, z};
    return T::ToMatrix(t);
}

bool Near(const float a, const float b) { return std::fabs(a - b) <= 1e-4F; }

// A 3D camera at (1, 0, -2) looking along +Z on a 100 x 100 target.
R::ExtractedCamera Camera3d(const std::optional<R::TextureId> target = std::nullopt, const std::int32_t order = 0) {
    const C::TargetSize size{{100, 100}, 1.0F};
    R::ExtractedCamera camera;
    camera.computed = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
    // The view as UpdateCameraViews makes it (camera's ViewOf): Queue3d takes its clipFromWorld and viewFromWorld.
    camera.view = C::ViewOf(camera.computed, T::GlobalTransform{At(1, 0, -2)});
    camera.is3d = true;
    camera.order = order;
    camera.target = target;
    return camera;
}

R::Extracted3dItem Item(const std::uint64_t entity, const float z, const R::BlendMode blend = R::BlendMode::Opaque, const bool depthTest = true) {
    R::Extracted3dItem item;
    item.entity = entity;
    item.world = At(0, 0, z);
    item.blend = blend;
    item.depthTest = depthTest;
    item.mesh = R::MeshId{static_cast<std::uint32_t>(entity)};
    item.indexCount = 3;
    return item;
}

// The materials the items name: 0, the white texture's unlit (every Item's); 1, the unlit one of texture 7.
R::ExtractedMaterial Unlit(const R::TextureId texture) {
    R::ExtractedMaterial material;
    material.shaders = {{R::FragmentKey(R::ColourSpace::Encoded), R::ShaderId{1}}, {R::FragmentKey(R::ColourSpace::Linear), R::ShaderId{2}}};
    material.textures = {texture};
    return material;
}
const std::vector<R::ExtractedMaterial> kMaterials{Unlit(R::TextureId{}), Unlit(R::TextureId{7})};

} // namespace

TEST_CASE("pipeline3d: a 3D camera's pass: opaque near to far, then blended far to near, then overlays; layers pick") {
    std::vector<R::Extracted3dItem> items{Item(1, 10.0F), Item(2, 5.0F), Item(3, 8.0F, R::BlendMode::Alpha), Item(4, 20.0F, R::BlendMode::Alpha),
                                          Item(5, 1.0F, R::BlendMode::Opaque, false), Item(6, 30.0F, R::BlendMode::Alpha, false), Item(7, 5.0F)};
    items.push_back(Item(8, 2.0F));
    items.back().layers = 2;
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, {});
    REQUIRE(pass.has_value());
    std::vector<std::uint32_t> order;
    for (const R::Draw3D& d : pass->draws) order.push_back(d.mesh.value);
    CHECK_MESSAGE((order.size() == 7), "[p3-layers] the item on another layer is left out");
    CHECK_MESSAGE((order.size() >= 3 && order[0] == 2 && order[1] == 7 && order[2] == 1), "[p3-opaque-near-first] opaque near to far, ties by entity");
    CHECK_MESSAGE((order.size() >= 5 && order[3] == 4 && order[4] == 3), "[p3-blend-far-first] blended far to near, after the opaque");
    CHECK_MESSAGE((order.size() == 7 && order[5] == 6 && order[6] == 5), "[p3-overlay-last] not depth-tested last, far to near");
    CHECK_MESSAGE(pass->draws[0].indexCount == 3, "[p3-retained] a retained mesh's index count");
    const R::ExtractedCamera camera = Camera3d();
    const std::optional<M::Matrix4> viewFromWorld = M::Inverse(At(1, 0, -2));
    REQUIRE(viewFromWorld.has_value());
    const M::Matrix4 expected = M::Multiply(camera.computed.clipFromView, *viewFromWorld);
    bool same = true;
    for (std::size_t i = 0; i < 16; ++i) same = same && pass->clipFromWorld.values[i] == expected.values[i];
    CHECK_MESSAGE(same, "[p3-clip-from-world] clip from view times view from world");
    CHECK_MESSAGE((pass->viewport == R::PixelRect{0, 0, 100, 100}), "[p3-viewport] the camera's viewport");
    CHECK_MESSAGE(pass->clearDepth, "[p3-clear-depth] the camera's depth setting (cleared by default)");
    R::ExtractedCamera keeps = Camera3d();
    keeps.clearDepth = false;
    const std::optional<R::Pass3D> kept = R::Queue3d(keeps, items, kMaterials, {});
    REQUIRE(kept.has_value());
    CHECK_MESSAGE(!kept->clearDepth, "[p3-clear-depth] a camera that keeps the depth");
}

TEST_CASE("pipeline3d: a skinned item's vertices go into the pass, each draw naming its own range") {
    R::Extracted3dItem a = Item(1, 5.0F);
    a.mesh = R::MeshId{};
    a.vertices.resize(3);
    a.indices = {0, 1, 2};
    R::Extracted3dItem b = a;
    b.entity = 2;
    b.world = At(0, 0, 6.0F);
    b.vertices.resize(4);
    b.indices = {0, 1, 2, 0, 2, 3};
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), std::vector<R::Extracted3dItem>{a, b}, kMaterials, {});
    REQUIRE(pass.has_value());
    REQUIRE(pass->draws.size() == 2);
    CHECK_MESSAGE((pass->vertices.size() == 7 && pass->indices.size() == 9), "[p3-own-geometry] both items' vertices and indices");
    CHECK_MESSAGE((pass->draws[1].vertexOffset == 3 && pass->draws[1].indexOffset == 3 && pass->draws[1].indexCount == 6 &&
                   pass->draws[1].mesh == R::MeshId{}),
                  "[p3-own-offsets] the second draw names its range");
}

namespace {

// An opaque item of mesh 10 (no texture), its colour's red the entity.
R::Extracted3dItem Copy(const std::uint64_t entity, const float z) {
    R::Extracted3dItem item = Item(entity, z);
    item.mesh = R::MeshId{10};
    item.color = R::Color8{static_cast<std::uint8_t>(entity), 0, 0, 255};
    return item;
}

// The red of each instance of a draw (Copy's entity), in the draw's order.
std::vector<std::uint32_t> Reds(const R::Pass3D& pass, const R::Draw3D& draw) {
    std::vector<std::uint32_t> out;
    for (std::uint32_t i = 0; i < draw.instanceCount; ++i) out.push_back(pass.instances[draw.instanceOffset + i].color.r);
    return out;
}

} // namespace

TEST_CASE("pipeline3d: opaque items of one mesh, texture and pipeline are instances of one draw, where the nearest stands") {
    // big-map declaration section 16, I1, I2, I4.
    std::vector<R::Extracted3dItem> items{Copy(1, 9.0F), Copy(2, 3.0F), Copy(3, 6.0F), Copy(4, 12.0F)};
    items.push_back(Copy(5, 5.0F));
    items.back().mesh = R::MeshId{11};  // another mesh
    items.push_back(Copy(6, 4.0F));
    items.back().material = 1;  // another material (another texture)
    items.push_back(Copy(7, 2.0F));
    items.back().cull = R::CullMode::Back;  // another cull
    items.push_back(Copy(8, 1.0F));
    items.back().depthWrite = false;  // another depth write
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, {});
    REQUIRE(pass.has_value());
    CHECK_MESSAGE(pass->instances.size() == 8, "[in-every-item] every item is an instance");
    CHECK_MESSAGE(pass->draws.size() == 5, "[in-one-draw] the four copies are one draw, the four others one each");
    // The instances (by entity) of the draw that matches, or none when no draw does.
    const auto of = [&](const auto& match) {
        for (const R::Draw3D& d : pass->draws) {
            if (match(d)) return Reds(*pass, d);
        }
        return std::vector<std::uint32_t>{};
    };
    CHECK_MESSAGE(of([](const R::Draw3D& d) { return !d.depthWrite; }) == (std::vector<std::uint32_t>{8}),
                  "[in-depth-write-apart] another depth write is a draw of its own");
    CHECK_MESSAGE(of([](const R::Draw3D& d) { return d.cull == R::CullMode::Back; }) == (std::vector<std::uint32_t>{7}),
                  "[in-cull-apart] another cull is a draw of its own");
    CHECK_MESSAGE(of([&](const R::Draw3D& d) { return pass->materials[d.material] == kMaterials[1]; }) == (std::vector<std::uint32_t>{6}),
                  "[in-material-apart] another material (another texture) is a draw of its own");
    CHECK_MESSAGE(of([](const R::Draw3D& d) { return d.mesh == R::MeshId{11}; }) == (std::vector<std::uint32_t>{5}),
                  "[in-mesh-apart] another mesh is a draw of its own");
    const auto isCopies = [&](const R::Draw3D& d) {
        return d.mesh == R::MeshId{10} && pass->materials[d.material] == kMaterials[0] && d.cull == R::CullMode::None && d.depthWrite;
    };
    CHECK_MESSAGE(of(isCopies) == (std::vector<std::uint32_t>{2, 3, 1, 4}), "[in-bin-near-first] the copies, one draw, near to far");
    // Bins where their nearest item stands: 8 (z 1), 7 (z 2), the copies (from z 3), 6 (z 4), 5 (z 5).
    std::vector<std::uint32_t> firsts;
    for (const R::Draw3D& d : pass->draws) firsts.push_back(pass->instances[d.instanceOffset].color.r);
    CHECK_MESSAGE(firsts == (std::vector<std::uint32_t>{8, 7, 2, 6, 5}), "[in-bins-by-nearest] each draw where its nearest instance stands");
    for (const R::Draw3D& d : pass->draws) {
        if (!isCopies(d)) continue;
        CHECK_MESSAGE(d.indexCount == 3, "[in-draw-mesh] the draw names the shared mesh's indices");
        CHECK_MESSAGE((Near(pass->instances[d.instanceOffset].world.values[14], 3.0F) &&
                       Near(pass->instances[d.instanceOffset + 3].world.values[14], 12.0F)),
                      "[in-instance-world] each instance carries its item's world");
    }
}

TEST_CASE("pipeline3d: materials of one value are one; items of materials that differ only in parameters are two draws") {
    // render-pipeline declaration 17.3 point 7 (IN-1's key: the material's value).
    const auto tinted = [](const std::uint8_t lane) {
        R::ExtractedMaterial material = Unlit(R::TextureId{3});
        material.parameters.assign(16, 0);
        material.parameters[0] = lane;
        return material;
    };
    std::vector<R::ExtractedMaterial> materials;
    const std::uint32_t a = R::AddMaterial(materials, tinted(1));
    const std::uint32_t b = R::AddMaterial(materials, tinted(2));
    const std::uint32_t again = R::AddMaterial(materials, tinted(1));
    CHECK_MESSAGE((a == 0 && b == 1 && again == a && materials.size() == 2),
                  "[in-material-value] a material of the same value as one there is that one, whatever it was made from");
    // Copies of mesh 10: two of material a, one of b; one of mesh 11 with b.
    std::vector<R::Extracted3dItem> items{Copy(1, 3.0F), Copy(2, 4.0F), Copy(3, 5.0F), Copy(4, 6.0F)};
    items[0].material = a;
    items[1].material = a;
    items[2].material = b;
    items[3].material = b;
    items[3].mesh = R::MeshId{11};
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, materials, {});
    REQUIRE(pass.has_value());
    REQUIRE_MESSAGE(pass->draws.size() == 3, "[in-parameters-apart] the copies of a are one draw; b's copy and the other mesh one each");
    CHECK_MESSAGE((Reds(*pass, pass->draws[0]) == std::vector<std::uint32_t>{1, 2} && Reds(*pass, pass->draws[1]) == std::vector<std::uint32_t>{3}),
                  "[in-parameters-apart] the parameters tell two materials of one shader and texture apart");
    CHECK_MESSAGE(pass->materials.size() == 2, "[p3-pass-materials-once] the pass holds each material its draws name once");
    CHECK_MESSAGE((pass->materials[pass->draws[0].material] == materials[a] && pass->materials[pass->draws[1].material] == materials[b] &&
                   pass->materials[pass->draws[2].material] == materials[b]),
                  "[p3-pass-materials-named] each draw names its own material in the pass");
    // A pass naming only the second material of the extract holds that one alone.
    std::vector<R::Extracted3dItem> onlyB{items[2]};
    const std::optional<R::Pass3D> other = R::Queue3d(Camera3d(), onlyB, materials, {});
    REQUIRE(other.has_value());
    CHECK_MESSAGE((other->materials.size() == 1 && other->materials[0] == materials[b] && other->draws[0].material == 0),
                  "[p3-pass-materials-own] a pass's materials are its draws', from 0");
}

TEST_CASE("pipeline3d: blended and overlay items join only their neighbours of the same key, far to near") {
    // big-map declaration section 16, I2, I4: the sorted groups keep their order.
    const auto blended = [](const std::uint64_t entity, const float z, const std::uint32_t mesh) {
        R::Extracted3dItem item = Copy(entity, z);
        item.mesh = R::MeshId{mesh};
        item.blend = R::BlendMode::Alpha;
        return item;
    };
    std::vector<R::Extracted3dItem> items{blended(1, 10.0F, 20), blended(2, 8.0F, 20), blended(3, 9.0F, 21), blended(4, 7.0F, 20),
                                          blended(5, 6.0F, 20)};
    // Overlays: the farthest is mesh 20 blended like 5, but not depth-tested; then two of mesh 30 that differ in blend.
    items.push_back(blended(6, 100.0F, 20));
    items.back().depthTest = false;
    items.push_back(blended(7, 5.0F, 30));
    items.back().depthTest = false;
    items.push_back(Copy(8, 4.0F));
    items.back().mesh = R::MeshId{30};
    items.back().depthTest = false;
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, {});
    REQUIRE(pass.has_value());
    std::vector<std::vector<std::uint32_t>> draws;
    for (const R::Draw3D& d : pass->draws) draws.push_back(Reds(*pass, d));
    REQUIRE(draws.size() >= 3);
    CHECK_MESSAGE((draws[0] == std::vector<std::uint32_t>{1} && draws[1] == std::vector<std::uint32_t>{3}),
                  "[in-blend-neighbours-only] the same mesh with another between is not joined");
    CHECK_MESSAGE(draws[2] == (std::vector<std::uint32_t>{2, 4, 5}), "[in-blend-neighbours-join] neighbours of one key join, far to near");
    CHECK_MESSAGE((draws.size() == 6 && draws[3] == std::vector<std::uint32_t>{6}),
                  "[in-depth-test-apart] a neighbour that is not depth-tested is a draw of its own");
    CHECK_MESSAGE((draws.size() == 6 && draws[4] == std::vector<std::uint32_t>{7} && draws[5] == std::vector<std::uint32_t>{8}),
                  "[in-blend-apart] neighbours of another blend are draws of their own");
}

TEST_CASE("pipeline3d: culled items and items of other layers are not instances; items of their own geometry never join") {
    // big-map declaration section 16, I3.
    std::vector<R::Extracted3dItem> items{Copy(1, 5.0F), Copy(2, 6.0F), Copy(3, 7.0F), Copy(4, 8.0F)};
    items[2].layers = 2;
    R::ExtractedCamera camera = Camera3d();
    camera.culled = {2};
    R::Extracted3dItem skinned = Copy(5, 9.0F);
    skinned.mesh = R::MeshId{};
    skinned.vertices.resize(3);
    skinned.indices = {0, 1, 2};
    items.push_back(skinned);
    skinned.entity = 6;
    skinned.world = At(0, 0, 10.0F);
    items.push_back(skinned);
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, items, kMaterials, {});
    REQUIRE(pass.has_value());
    REQUIRE(!pass->draws.empty());
    CHECK_MESSAGE(Reds(*pass, pass->draws[0]) == (std::vector<std::uint32_t>{1, 4}), "[in-culled-out] the culled and the other layer's are no instances");
    CHECK_MESSAGE((pass->draws.size() == 3 && pass->draws[1].instanceCount == 1 && pass->draws[2].instanceCount == 1 &&
                   pass->draws[2].vertexOffset == 3),
                  "[in-own-apart] items with vertices of their own are a draw each");
}

TEST_CASE("pipeline3d: a 2D camera or a camera without a size draws no 3D pass") {
    R::ExtractedCamera camera = Camera3d();
    camera.is3d = false;
    camera.is2d = true;
    CHECK_MESSAGE(!R::Queue3d(camera, {}, kMaterials, {}).has_value(), "[p3-2d-camera] a 2D camera");
    R::ExtractedCamera invalid = Camera3d();
    invalid.computed.valid = false;
    CHECK_MESSAGE(!R::Queue3d(invalid, {}, kMaterials, {}).has_value(), "[p3-invalid-camera]");
}

TEST_CASE("pipeline3d: only a camera whose nearClipPlane is in force cuts what lies before near, its prepass too") {
    const auto passOf = [](const std::optional<M::Plane>& nearPlane) {
        const C::TargetSize size{{100, 100}, 1.0F};
        C::PerspectiveProjection projection;
        projection.nearClipPlane = nearPlane;
        R::ExtractedCamera camera = Camera3d();
        camera.computed = C::Compute(C::Camera{}, C::Projection{projection}, &size);
        camera.view = C::ViewOf(camera.computed, T::GlobalTransform{});
        camera.prepass = true;
        camera.depth = R::TextureId{5};
        const std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, kMaterials, {});
        REQUIRE(pass.has_value());
        const std::optional<R::PassDepth> prepass = R::PrepassOf(camera, *pass);
        REQUIRE(prepass.has_value());
        CHECK_MESSAGE(prepass->clipDepth == pass->clipDepth, "[p3-clip-prepass] the prepass as its 3D pass");
        return pass->clipDepth;
    };
    const M::Vec3 ahead{0.0F, 0.0F, 5.0F};
    CHECK_MESSAGE(passOf(M::MakePlane(ahead, M::Vec3{0.6F, 0.0F, 0.8F})), "[p3-clip-slanted] a slanted plane");
    CHECK_MESSAGE(passOf(M::MakePlane(ahead, M::Vec3{0.0F, 0.0F, 1.0F})), "[p3-clip-square] a plane square to the view: a door looked at from straight before it");
    CHECK_MESSAGE(!passOf(std::nullopt), "[p3-clip-none] no plane");
    CHECK_MESSAGE(!passOf(M::MakePlane(M::Vec3{0.0F, 0.0F, -5.0F}, M::Vec3{0.0F, 0.0F, 1.0F})), "[p3-clip-past] a plane the eye is past: not used");
}

TEST_CASE("pipeline3d: CPU skinning follows the model's formula: weights x joint x inverse bind") {
    Md::ModelData model;
    model.nodes.resize(2);
    model.nodes[1].parent = 0;
    Md::Skin skin;
    skin.joints = {0, 1};
    skin.inverseBindMatrices = {At(0, 0, 0), At(0, -1, 0)};  // joint 1 sits at y 1 at bind time
    model.skins.push_back(skin);
    Md::Mesh mesh;
    mesh.skin = 0;
    mesh.positions = {{0, 0, 0}, {0, 1, 0}, {1, 1, 0}};
    mesh.normals = {{0, 0, -1}, {0, 0, -1}, {0, 0, -1}};
    mesh.indices = {0, 1, 2};
    mesh.vertexJoints = {{0, 0, 0, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}};
    mesh.vertexWeights = {{1, 0, 0, 0}, {1, 0, 0, 0}, {0.5F, 0.5F, 0, 0}};
    // Node 1 moved to x 2, y 1 this frame; node 0 stays.
    const std::vector<M::Matrix4> nodes{At(0, 0, 0), At(2, 1, 0)};
    const std::vector<R::Vertex3D> v = R::SkinVertices(model, mesh, nodes);
    REQUIRE(v.size() == 3);
    CHECK_MESSAGE((Near(v[0].position.x, 0) && Near(v[0].position.y, 0)), "[p3-skin-root] a vertex on the still joint stays");
    CHECK_MESSAGE((Near(v[1].position.x, 2) && Near(v[1].position.y, 1)), "[p3-skin-joint] a vertex on the moved joint follows it");
    CHECK_MESSAGE((Near(v[2].position.x, 2) && Near(v[2].position.y, 1)), "[p3-skin-blend] half and half: (1,1) and (3,1) give (2,1)");
    CHECK_MESSAGE(Near(v[2].normal.z, -1.0F), "[p3-skin-normal] normals follow the rotation part, normalized");
}

TEST_CASE("pipeline3d: a model mesh is retained once; a new life lets the old go; vertices keep uv and normal") {
    Md::Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.uvs = {{0, 0}, {1, 0}, {0, 1}};
    mesh.indices = {0, 1, 2};
    const std::vector<R::Vertex3D> v = R::MeshVertices(mesh);
    CHECK_MESSAGE((v.size() == 3 && v[1].uv.x == 1.0F && v[1].normal.x == 0.0F), "[p3-mesh-vertices] uv kept, no normals: zero");
    R::RenderMeshes meshes;
    R::RenderModelMeshes cache;
    std::uint32_t count = 0;
    const std::optional<R::MeshId> first = cache.Use(R::ModelMeshKey{"m.body", 1, 0}, mesh, nullptr, meshes, count);
    REQUIRE(first.has_value());
    CHECK(count == 3);
    CHECK_MESSAGE((cache.Use(R::ModelMeshKey{"m.body", 1, 0}, mesh, nullptr, meshes, count) == first && meshes.LiveCount() == 1),
                  "[p3-mesh-once] one retained mesh for one model mesh");
    const std::optional<R::MeshId> second = cache.Use(R::ModelMeshKey{"m.body", 2, 0}, mesh, nullptr, meshes, count);
    REQUIRE(second.has_value());
    CHECK_MESSAGE((!meshes.Live(*first) && meshes.LiveCount() == 1), "[p3-mesh-new-life] the old life's mesh goes");
    Md::Mesh empty;
    CHECK_MESSAGE(!cache.Use(R::ModelMeshKey{"m.empty", 1, 0}, empty, nullptr, meshes, count).has_value(), "[p3-mesh-empty] nothing to draw");
}

TEST_CASE("pipeline3d: a reloaded model (same life, a new revision) lets the old value's mesh go") {
    // render-pipeline declaration 20.3 point 6 (RD-9).
    Md::Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.indices = {0, 1, 2};
    R::RenderMeshes meshes;
    R::RenderModelMeshes cache;
    std::uint32_t count = 0;
    R::ModelMeshKey key;
    key.asset = "m.body";
    key.life = 1;
    key.revision = 1;
    const std::optional<R::MeshId> first = cache.Use(key, mesh, nullptr, meshes, count);
    REQUIRE(first.has_value());
    key.revision = 2;
    const std::optional<R::MeshId> second = cache.Use(key, mesh, nullptr, meshes, count);
    REQUIRE(second.has_value());
    CHECK_MESSAGE((*second != *first && !meshes.Live(*first) && meshes.LiveCount() == 1),
                  "[p3-mesh-new-revision] a new mesh for the new value; the old one goes");
}

TEST_CASE("pipeline3d: the bytes of new meshes in a frame are a soft limit; the next frame makes the rest") {
    Md::Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.indices = {0, 1, 2};
    const std::uint64_t bytes = 3 * sizeof(R::Vertex3D) + 3 * sizeof(std::uint32_t);
    R::RenderMeshes meshes;
    std::uint32_t count = 0;
    // A limit below one mesh: the first is still made (the one that passes it), the second waits.
    R::RenderModelMeshes limited(bytes - 1);
    CHECK_MESSAGE(limited.Use(R::ModelMeshKey{"m.a", 1, 0}, mesh, nullptr, meshes, count).has_value(), "[p3-bytes-soft] the one that passes the limit is made");
    CHECK(limited.BytesThisFrame() == bytes);
    CHECK_MESSAGE(!limited.Use(R::ModelMeshKey{"m.b", 1, 0}, mesh, nullptr, meshes, count).has_value(), "[p3-bytes-wait] past the limit, a new mesh waits");
    CHECK_MESSAGE(limited.Use(R::ModelMeshKey{"m.a", 1, 0}, mesh, nullptr, meshes, count).has_value(), "[p3-bytes-made-drawn] a made mesh is still drawn");
    limited.EndFrame(meshes);
    CHECK(limited.BytesThisFrame() == 0);
    CHECK_MESSAGE(limited.Use(R::ModelMeshKey{"m.b", 1, 0}, mesh, nullptr, meshes, count).has_value(), "[p3-bytes-next] the next frame makes it");
    // No limit: every mesh in one frame.
    R::RenderModelMeshes open;
    for (int i = 0; i < 4; ++i) {
        CHECK_MESSAGE(open.Use(R::ModelMeshKey{.asset = "m.c", .life = 1, .mesh = static_cast<std::uint32_t>(i)}, mesh, nullptr, meshes, count).has_value(), "[p3-bytes-none]");
    }
}

TEST_CASE("pipeline3d: a handed model's vertices are taken from its meshes without a skin; a skinned mesh keeps them") {
    Md::ModelData model;
    model.nodes.resize(2);
    Md::Mesh plain;
    plain.name = "plain";
    plain.node = 1;
    plain.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    plain.indices = {0, 1, 2};
    Md::Mesh skinned = plain;
    skinned.name = "skinned";
    skinned.skin = 0;
    model.meshes = {plain, skinned};
    R::HandedModel handed(std::make_shared<const Md::ModelData>(std::move(model)));
    CHECK_FALSE(handed.Taken());
    CHECK(handed.Model()->meshes[0].positions.size() == 3);
    handed.TakeVertices();
    const auto left = handed.Model();
    CHECK(handed.Taken());
    CHECK_MESSAGE((left->meshes[0].positions.empty() && left->meshes[0].indices.empty() && left->meshes[0].node == 1 &&
                   left->meshes[0].name == "plain"),
                  "[p3-handed-plain] a mesh without a skin keeps its place, not its vertices");
    CHECK_MESSAGE((left->meshes[1].positions.size() == 3 && left->meshes[1].indices.size() == 3), "[p3-handed-skinned] a skinned mesh keeps its vertices");
    CHECK(left->nodes.size() == 2);
}

TEST_CASE("compose: cameras in order, each clear first: the first on a target clears it, a later one its viewport") {
    R::ExtractedCameras cameras;
    R::ExtractedCamera world = Camera3d(std::nullopt, 0);
    world.clear = R::Color8{1, 2, 3, 255};
    R::ExtractedCamera hud = Camera3d(std::nullopt, 1);
    hud.is3d = false;
    hud.is2d = true;
    hud.clear = std::nullopt;
    R::ExtractedCamera split = Camera3d(std::nullopt, 2);
    split.clear = R::Color8{9, 9, 9, 255};
    split.computed.viewport = C::Viewport{{50, 0}, {50, 100}};
    R::ExtractedCamera other = Camera3d(R::TextureId{5}, 3);
    other.clear = R::Color8{7, 7, 7, 255};
    cameras.cameras = {world, hud, split, other};
    R::CameraPasses passes;
    passes.byCamera.resize(4);
    passes.byCamera[0][R::CameraPhase::Opaque].push_back(R::Pass3D{});
    passes.byCamera[1][R::CameraPhase::Transparent].push_back(R::Pass2D{});
    R::RenderCommands out;
    R::RenderShaders shaders;
    R::ComposePasses(cameras, passes, shaders, out);
    REQUIRE(out.passes.size() == 5);
    const auto* clear0 = std::get_if<R::Pass2D>(&out.passes[0]);
    CHECK_MESSAGE((clear0 != nullptr && clear0->clear == R::Color8{1, 2, 3, 255} && clear0->draws.empty()), "[cp-first-clear] the first camera clears the target");
    CHECK_MESSAGE(std::holds_alternative<R::Pass3D>(out.passes[1]), "[cp-order] then its 3D pass");
    const auto* hudPass = std::get_if<R::Pass2D>(&out.passes[2]);
    CHECK_MESSAGE((hudPass != nullptr && !hudPass->clear.has_value()), "[cp-none] a camera without a clear adds no clear");
    const auto* splitClear = std::get_if<R::Pass2D>(&out.passes[3]);
    CHECK_MESSAGE((splitClear != nullptr && !splitClear->clear.has_value() && splitClear->draws.size() == 1 &&
                   splitClear->draws[0].blend == R::BlendMode::Opaque && splitClear->viewport == R::PixelRect{50, 0, 50, 100} &&
                   splitClear->vertices[2].position.x == 50.0F && splitClear->vertices[0].color == R::Color8{9, 9, 9, 255}),
                  "[cp-later-viewport] a later camera clears its viewport with an opaque rectangle");
    const auto* otherClear = std::get_if<R::Pass2D>(&out.passes[4]);
    CHECK_MESSAGE((otherClear != nullptr && otherClear->clear == R::Color8{7, 7, 7, 255} && otherClear->target == R::TextureId{5}),
                  "[cp-per-target] the first camera on another target clears that target");
    CHECK_MESSAGE((passes.byCamera[0][R::CameraPhase::Opaque].empty() && passes.byCamera[1][R::CameraPhase::Transparent].empty()),
                  "[cp-emptied] the slots are emptied");
}

TEST_CASE("compose: a camera on a target an earlier camera's pass drew on clears only its viewport") {
    // The world camera draws on the main target and post-processes into the target 5 a later camera shows: the later
    // camera is not the first on target 5.
    R::ExtractedCameras cameras;
    R::ExtractedCamera world = Camera3d(std::nullopt, 0);
    world.clear = R::Color8{1, 2, 3, 255};
    R::ExtractedCamera monitor = Camera3d(R::TextureId{5}, 1);
    monitor.clear = R::Color8{4, 5, 6, 255};
    cameras.cameras = {world, monitor};
    R::CameraPasses passes;
    passes.byCamera.resize(2);
    R::PassFullscreen post;
    post.target = R::TextureId{5};
    passes.byCamera[0][R::CameraPhase::PostProcess].push_back(post);
    R::RenderCommands out;
    R::RenderShaders shaders;
    R::ComposePasses(cameras, passes, shaders, out);
    REQUIRE_MESSAGE(out.passes.size() == 3, "[cp-written-all] the world's clear, its post-processing, the monitor's clear");
    const auto* clear = std::get_if<R::Pass2D>(&out.passes[2]);
    CHECK_MESSAGE((clear != nullptr && !clear->clear.has_value() && clear->draws.size() == 1),
                  "[cp-written-not-first] the later camera clears its viewport, not the picture the earlier pass drew");
}

TEST_CASE("compose: the views that are no camera's first; each camera's clear, then its phases in order") {
    R::ExtractedCameras cameras;
    R::ExtractedCamera world = Camera3d(std::nullopt, 0);
    world.clear = R::Color8{1, 2, 3, 255};
    R::ExtractedCamera hud = Camera3d(std::nullopt, 1);
    hud.clear = std::nullopt;
    cameras.cameras = {world, hud};
    R::CameraPasses passes;
    passes.byCamera.resize(2);
    // Put in the reverse of the order they are drawn in, as Systems in any order would: the order is the phases'.
    const auto tagged = [](const std::uint32_t id) {
        R::PassFullscreen pass;
        pass.inputs = {R::TextureId{id}};
        return pass;
    };
    passes.byCamera[1][R::CameraPhase::Overlay].push_back(tagged(9));
    passes.byCamera[0][R::CameraPhase::Overlay].push_back(tagged(6));
    passes.byCamera[0][R::CameraPhase::PostProcess].push_back(tagged(5));
    passes.byCamera[0][R::CameraPhase::Transparent].push_back(tagged(4));
    passes.byCamera[0][R::CameraPhase::Opaque].push_back(tagged(3));
    passes.byCamera[0][R::CameraPhase::Opaque].push_back(tagged(7));
    passes.byCamera[0][R::CameraPhase::Prepass].push_back(tagged(2));
    R::PassDepth shadow;
    shadow.target = R::TextureId{8};
    passes.beforeCameras.push_back(shadow);
    R::RenderCommands out;
    R::RenderShaders shaders;
    R::ComposePasses(cameras, passes, shaders, out);
    std::vector<std::uint32_t> order;
    for (const R::RenderPass& pass : out.passes) {
        if (const auto* f = std::get_if<R::PassFullscreen>(&pass)) order.push_back(f->inputs[0].value);
        if (const auto* d = std::get_if<R::PassDepth>(&pass)) order.push_back(100 + d->target.value);
        if (const auto* c = std::get_if<R::Pass2D>(&pass)) order.push_back(c->clear ? 1 : 0);
    }
    REQUIRE_MESSAGE(out.passes.size() == 9, "[cp-phase-all] every pass, the view of no camera's among them");
    CHECK_MESSAGE(order[0] == 108, "[cp-non-camera-first] a view that is no camera's comes before every camera");
    CHECK_MESSAGE(order[1] == 1, "[cp-non-camera-own-target] the shadow map is its own target: the first camera on the main one clears it all");
    CHECK_MESSAGE((order[2] == 2 && order[3] == 3 && order[4] == 7 && order[5] == 4 && order[6] == 5 && order[7] == 6),
                  "[cp-phase-order] Prepass, Opaque (in its order), Transparent, PostProcess, Overlay");
    CHECK_MESSAGE(order[8] == 9, "[cp-phase-camera-order] then the next camera's");
    CHECK_MESSAGE((passes.beforeCameras.empty() && passes.byCamera[0][R::CameraPhase::Opaque].empty() &&
                   passes.byCamera[0][R::CameraPhase::Overlay].empty()),
                  "[cp-phase-emptied] every list is emptied");
}

TEST_CASE("pipeline3d: a mesh without a skin sits at its node; a skinned one at the entity alone") {
    Md::Mesh mesh;
    mesh.node = 1;
    const std::vector<M::Matrix4> nodes{At(0, 0, 0), At(0, 3, 0)};
    const M::Matrix4 placed = R::PlaceMesh(At(10, 0, 0), mesh, nodes);
    CHECK_MESSAGE((placed.values[12] == 10.0F && placed.values[13] == 3.0F), "[p3-place-node] the entity times the node");
    mesh.skin = 0;
    const M::Matrix4 skinned = R::PlaceMesh(At(10, 0, 0), mesh, nodes);
    CHECK_MESSAGE((skinned.values[12] == 10.0F && skinned.values[13] == 0.0F), "[p3-place-skinned] the entity alone");
}

TEST_CASE("pipeline3d: skinning multiplies the joint by the inverse bind in that order; an unbound vertex sits at its node") {
    Md::ModelData model;
    model.nodes.resize(2);
    Md::Skin skin;
    skin.joints = {0};
    // The joint turned a quarter round z this frame; at bind time it sat at x 1.
    skin.inverseBindMatrices = {At(-1, 0, 0)};
    model.skins.push_back(skin);
    Md::Mesh mesh;
    mesh.node = 1;
    mesh.skin = 0;
    mesh.positions = {{2, 0, 0}, {5, 0, 0}};
    mesh.indices = {0, 1, 0};
    mesh.vertexJoints = {{0, 0, 0, 0}, {0, 0, 0, 0}};
    mesh.vertexWeights = {{1, 0, 0, 0}, {0, 0, 0, 0}};
    T::Transform turned;
    turned.rotation = M::MakeQuaternionFromAxisAngle({0, 0, 1}, M::Pi / 2.0F);
    const std::vector<M::Matrix4> nodes{T::ToMatrix(turned), At(0, 3, 0)};
    const std::vector<R::Vertex3D> v = R::SkinVertices(model, mesh, nodes);
    REQUIRE(v.size() == 2);
    // joint x inverseBind: (2,0) - (1,0) = (1,0), then turned: (0,1). The other order would give (0,2) - (1,0) = (-1,2).
    CHECK_MESSAGE((Near(v[0].position.x, 0) && Near(v[0].position.y, 1)), "[p3-skin-order] " << v[0].position.x << ", " << v[0].position.y);
    CHECK_MESSAGE((Near(v[1].position.x, 5) && Near(v[1].position.y, 3)), "[p3-skin-unbound] a vertex of no influence at its node: "
                                                                            << v[1].position.x << ", " << v[1].position.y);
}

// ---- Hdr cameras (render-pipeline declaration section 16, revision 16.8, v8-arch-gyo2-render-a4).

TEST_CASE("pipeline3d: a Hdr camera's 3D pass draws on its picture, testing its target's shared depth") {
    R::ExtractedCamera camera = Camera3d(R::TextureId{5});
    camera.picture = R::CameraPicture{R::TextureId{20}, std::nullopt, std::nullopt};
    camera.hdr = true;
    camera.depth = R::TextureId{21};
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, kMaterials, {});
    REQUIRE(pass.has_value());
    CHECK_MESSAGE(pass->target == R::TextureId{20}, "[p3-hdr-scene-target] its picture, not its target");
    CHECK_MESSAGE(pass->depth == R::TextureId{21}, "[p3-hdr-depth] the depth of its target, shared by the 3D cameras there");
    camera.picture = std::nullopt;
    camera.hdr = false;
    CHECK_MESSAGE(R::Queue3d(camera, {}, kMaterials, {})->target == R::TextureId{5}, "[p3-scene-target] without Hdr, its target");
    CHECK_MESSAGE((R::PhaseTarget(camera, R::CameraPhase::Overlay) == R::TextureId{5}), "[p3-phase-target-plain] every phase on its target");
    camera.picture = R::CameraPicture{R::TextureId{20}, std::nullopt, std::nullopt};
    camera.hdr = true;
    CHECK_MESSAGE((R::PhaseTarget(camera, R::CameraPhase::PostProcess) == R::TextureId{20} &&
                   R::PhaseTarget(camera, R::CameraPhase::Transparent) == R::TextureId{20} &&
                   R::PhaseTarget(camera, R::CameraPhase::Overlay) == R::TextureId{5}),
                  "[p3-phase-target-hdr] up to PostProcess on the picture, Overlay on the target");
}

TEST_CASE("compose: a Hdr camera clears its picture, draws there, puts it on its target after PostProcess, then its Overlay") {
    R::RenderTextures textures;
    const R::TextureId picture = textures.CreateTarget(R::RenderTargetDesc{R::FollowTarget{}, R::RenderTargetFormat::Rgba16Float});
    R::ExtractedCameras cameras;
    R::ExtractedCamera world = Camera3d(std::nullopt, 0);
    world.clear = R::Color8{1, 2, 3, 255};
    world.picture = R::CameraPicture{picture, std::nullopt, std::nullopt};
    world.hdr = true;
    world.tonemapping = R::Tonemapping::Method::AcesFitted;
    world.computed.viewport = C::Viewport{{10, 0}, {80, 100}};
    cameras.cameras = {world};
    R::CameraPasses passes;
    passes.byCamera.resize(1);
    passes.byCamera[0][R::CameraPhase::Opaque].push_back(*R::Queue3d(world, {}, kMaterials, {}));
    R::PassFullscreen post;
    post.target = R::TextureId{30};
    passes.byCamera[0][R::CameraPhase::PostProcess].push_back(post);
    R::Pass2D overlay;
    passes.byCamera[0][R::CameraPhase::Overlay].push_back(overlay);
    R::RenderCommands out;
    R::RenderShaders shaders;
    R::ComposePasses(cameras, passes, shaders, out);
    REQUIRE_MESSAGE(out.passes.size() == 6, "[cp-hdr-all] the target's clear, the picture's clear, the scene, post, output, overlay");
    const auto* outputClear = std::get_if<R::Pass2D>(&out.passes[0]);
    CHECK_MESSAGE((outputClear != nullptr && !outputClear->target && outputClear->clear == R::Color8{1, 2, 3, 255}),
                  "[cp-hdr-output-cleared] the first camera on its target clears the target whole (the bars), as without Hdr");
    const auto* pictureClear = std::get_if<R::Pass2D>(&out.passes[1]);
    CHECK_MESSAGE((pictureClear != nullptr && pictureClear->target == picture && pictureClear->clear == R::Color8{1, 2, 3, 255} &&
                   pictureClear->draws.empty()),
                  "[cp-hdr-picture-cleared] its picture cleared whole to its colour");
    const auto* scene = std::get_if<R::Pass3D>(&out.passes[2]);
    CHECK_MESSAGE((scene != nullptr && scene->target == picture), "[cp-hdr-scene] its scene on the picture");
    const auto* posted = std::get_if<R::PassFullscreen>(&out.passes[3]);
    CHECK_MESSAGE((posted != nullptr && posted->target == R::TextureId{30}), "[cp-hdr-output-after-post] its PostProcess passes (its tonemapping among them) before the output pass");
    const auto* tonemap = std::get_if<R::PassFullscreen>(&out.passes[4]);
    REQUIRE_MESSAGE(tonemap != nullptr, "[cp-hdr-output-placed] the output pass right after its PostProcess passes");
    const R::PassFullscreen expected = R::OutputPass(shaders, picture, R::ColourSpace::Linear, std::nullopt, R::PixelRect{10, 0, 80, 100}, R::BlendMode::Opaque);
    CHECK_MESSAGE((tonemap->target == expected.target && tonemap->viewport == expected.viewport && tonemap->shader == expected.shader &&
                   tonemap->inputs == expected.inputs && tonemap->parameters == expected.parameters),
                  "[cp-hdr-output-pass] the current picture encoded onto its target, over its viewport");
    CHECK_MESSAGE(tonemap->blend == R::BlendMode::Opaque, "[cp-hdr-first-replaces] the first camera on its target replaces what is there");
    CHECK_MESSAGE(std::holds_alternative<R::Pass2D>(out.passes[5]), "[cp-hdr-output-before-overlay] its Overlay after the output pass");
    CHECK_MESSAGE(!R::FirstUnwrittenRead(out, textures).has_value(), "[cp-hdr-written-before-read] the picture is drawn before it is sampled (RP-3)");
}

TEST_CASE("compose: a later Hdr camera clears only its own picture and blends its output pass over what earlier cameras drew") {
    R::ExtractedCameras cameras;
    // A 2D background camera, then a Hdr camera on the left half with a colour, then one over the whole target with none.
    R::ExtractedCamera background = Camera3d(std::nullopt, 0);
    background.is3d = false;
    background.is2d = true;
    background.clear = R::Color8{7, 7, 7, 255};
    R::ExtractedCamera left = Camera3d(std::nullopt, 1);
    left.clear = R::Color8{9, 9, 9, 255};
    left.picture = R::CameraPicture{R::TextureId{20}, std::nullopt, std::nullopt};
    left.hdr = true;
    left.computed.viewport = C::Viewport{{0, 0}, {50, 100}};
    R::ExtractedCamera over = Camera3d(std::nullopt, 2);
    over.clear = std::nullopt;
    over.picture = R::CameraPicture{R::TextureId{21}, std::nullopt, std::nullopt};
    over.hdr = true;
    cameras.cameras = {background, left, over};
    R::CameraPasses passes;
    passes.byCamera.resize(3);
    R::RenderCommands out;
    R::RenderShaders shaders;
    R::ComposePasses(cameras, passes, shaders, out);
    REQUIRE_MESSAGE(out.passes.size() == 5, "[cp-hdr-later-all] the background's clear; each Hdr camera's picture clear and output pass");
    const auto* leftClear = std::get_if<R::Pass2D>(&out.passes[1]);
    CHECK_MESSAGE((leftClear != nullptr && leftClear->target == R::TextureId{20} && leftClear->clear == R::Color8{9, 9, 9, 255}),
                  "[cp-hdr-own-picture] a later Hdr camera with a colour clears its own picture, nothing of the target");
    const auto* leftTonemap = std::get_if<R::PassFullscreen>(&out.passes[2]);
    CHECK_MESSAGE((leftTonemap != nullptr && leftTonemap->blend == R::BlendMode::Premultiplied && leftTonemap->viewport == R::PixelRect{0, 0, 50, 100}),
                  "[cp-hdr-later-blends] a camera not the first on its target blends its output pass over its viewport");
    const auto* overClear = std::get_if<R::Pass2D>(&out.passes[3]);
    CHECK_MESSAGE((overClear != nullptr && overClear->target == R::TextureId{21} && overClear->clear == R::Color8{0, 0, 0, 0}),
                  "[cp-hdr-none-transparent] a camera without a colour clears its picture to transparent black: what is under it stays");
    const auto* overTonemap = std::get_if<R::PassFullscreen>(&out.passes[4]);
    CHECK_MESSAGE((overTonemap != nullptr && overTonemap->inputs[0] == R::TextureId{21} && overTonemap->blend == R::BlendMode::Premultiplied),
                  "[cp-hdr-each-own-picture] each Hdr camera puts its own picture on the target");
}

TEST_CASE("pipeline3d: the pass holds the camera's world and position for a vertex stage; two materials of another vertex stage are two draws") {
    // E declaration E.3.4, M4.
    std::vector<R::Extracted3dItem> items{Item(1, 3.0F), Item(2, 4.0F)};
    items[0].mesh = R::MeshId{10};
    items[1].mesh = R::MeshId{10};
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, {});
    REQUIRE(pass.has_value());
    const M::Matrix4 world = At(1, 0, -2);
    bool same = true;
    for (std::size_t i = 0; i < 16; ++i) same = same && Near(pass->worldFromView.values[i], world.values[i]);
    CHECK_MESSAGE(same, "[e0-world-from-view] the camera's GlobalTransform");
    CHECK_MESSAGE((Near(pass->lodPosition.x, 1.0F) && Near(pass->lodPosition.y, 0.0F) && Near(pass->lodPosition.z, -2.0F)),
                  "[e0-lod-position] the camera's position");
    CHECK_MESSAGE(pass->visibilityRanges.empty(), "[e0-ranges-empty] no visibility ranges (F2 fills them)");
    REQUIRE_MESSAGE(pass->draws.size() == 1, "one mesh, one material: one draw");
    // The same mesh with a material that differs from the first in its vertex stage alone.
    std::vector<R::ExtractedMaterial> materials = kMaterials;
    R::ExtractedMaterial billboard = kMaterials[0];
    R::SetShader(billboard, R::VertexKey(), R::ShaderId{9});
    const std::uint32_t other = R::AddMaterial(materials, billboard);
    items[1].material = other;
    const std::optional<R::Pass3D> two = R::Queue3d(Camera3d(), items, materials, {});
    REQUIRE(two.has_value());
    CHECK_MESSAGE((other == 2 && two->draws.size() == 2 && two->materials.size() == 2), "[e0-vertex-apart] another vertex stage: another material, another draw");
}

TEST_CASE("pipeline3d: the frame's visibility ranges go into the 3D and shadow passes; instances name theirs; crossfading ones are draws of their own (F2-T3)") {
    // F declaration 2.4 F2-T3, Design Invariants RD-4 and IN-1.
    R::VisibilityRange fadeOut;
    fadeOut.endMargin = {10.0F, 30.0F};
    R::VisibilityRange fadeIn;
    fadeIn.startMargin = {10.0F, 30.0F};
    fadeIn.endMargin = {50.0F, 60.0F};
    std::vector<M::Vec4> ranges;
    CHECK_MESSAGE((R::AddVisibilityRange(ranges, fadeOut) == 0 && R::AddVisibilityRange(ranges, fadeIn) == 1 && R::AddVisibilityRange(ranges, fadeOut) == 0 &&
                   ranges.size() == 2),
                  "[lf-table-once] a range already there is named, not added");
    // Four items of one mesh and material: 1 and 3 crossfade by fadeIn, 2 by fadeOut, 4 does not.
    std::vector<R::Extracted3dItem> items{Item(1, 3.0F), Item(2, 4.0F), Item(3, 5.0F), Item(4, 6.0F)};
    for (R::Extracted3dItem& item : items) item.mesh = R::MeshId{10};
    items[0].crossfade = items[1].crossfade = items[2].crossfade = true;
    items[0].visibilityRange = items[2].visibilityRange = 1;
    items[1].visibilityRange = 0;
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, {}, ranges);
    REQUIRE(pass.has_value());
    CHECK_MESSAGE((pass->visibilityRanges.size() == 2 && pass->visibilityRanges[0].z == 10.0F && pass->visibilityRanges[1].x == 10.0F),
                  "[lf-pass-table] the pass holds the frame's table");
    REQUIRE_MESSAGE(pass->draws.size() == 2, "[lf-key-crossfade] one mesh and material: the crossfading instances one draw, the other another");
    std::size_t fading = 0;
    for (const R::Draw3D& draw : pass->draws) {
        for (std::uint32_t i = draw.instanceOffset; i < draw.instanceOffset + draw.instanceCount; ++i) {
            const R::Instance3D& instance = pass->instances[i];
            const auto entity = static_cast<std::size_t>(std::lround(instance.world.values[14])) - 2;  // Item's z is entity + 2
            if (!draw.crossfade) {
                CHECK_MESSAGE(entity == 4, "[lf-key-crossfade] the draw that does not crossfade is item 4's");
                continue;
            }
            ++fading;
            CHECK_MESSAGE(instance.visibilityRange == items[entity - 1].visibilityRange, "[lf-instance-range] each instance names its item's range");
        }
    }
    CHECK_MESSAGE(fading == 3, "[lf-key-crossfade] three instances crossfade");

    // A shadow pass of the same items: the table, and the same draws apart.
    R::ShadowCascade cascade;
    const R::PassDepth shadow = R::ShadowPassFor(R::CastersFor(items, 1, M::Matrix4{}), kMaterials, cascade, R::TextureId{42}, 0, M::Vec3{}, ranges);
    CHECK_MESSAGE(shadow.visibilityRanges.size() == 2, "[lf-shadow-table] the shadow pass holds the table");
    REQUIRE_MESSAGE(shadow.draws.size() == 2, "[lf-shadow-key] its crossfading casters one draw, the other another");
    std::size_t shadowFading = 0;
    for (const R::DepthDraw& draw : shadow.draws) {
        if (!draw.crossfade) continue;
        for (std::uint32_t i = draw.instanceOffset; i < draw.instanceOffset + draw.instanceCount; ++i) {
            const auto entity = static_cast<std::size_t>(std::lround(shadow.instances[i].world.values[14])) - 2;
            CHECK_MESSAGE(shadow.instances[i].visibilityRange == items[entity - 1].visibilityRange, "[lf-shadow-range] each caster names its range");
            ++shadowFading;
        }
    }
    CHECK_MESSAGE(shadowFading == 3, "[lf-shadow-key] three casters crossfade");
}

namespace {

// A draw another Module queued (RD-26): a quad of its own at (0, 0, z), one instance per red, in that order.
R::Queued3dDraw Queued(const std::uint64_t entity, const float z, const R::BlendMode blend, const std::vector<std::uint8_t>& reds,
                       const bool depthTest = true) {
    R::Queued3dDraw draw;
    draw.entity = entity;
    draw.origin = {0.0F, 0.0F, z};
    draw.material = kMaterials[0];
    draw.blend = blend;
    draw.depthTest = depthTest;
    draw.depthWrite = blend == R::BlendMode::Opaque;
    draw.vertices.resize(4);
    draw.indices = {0, 3, 2, 0, 2, 1};
    for (const std::uint8_t red : reds) draw.instances.push_back(R::Instance3D{At(0, 0, z), R::Color8{red, 0, 0, 255}, 0});
    return draw;
}

// The first instance's red of each draw (an item's entity, a queued draw's first red), in the pass's order.
std::vector<std::uint32_t> FirstReds(const R::Pass3D& pass) {
    std::vector<std::uint32_t> out;
    for (const R::Draw3D& d : pass.draws) out.push_back(pass.instances[d.instanceOffset].color.r);
    return out;
}

} // namespace

TEST_CASE("pipeline3d: queued draws sort among the items by their group and distance, each a draw of its own") {
    // E declaration E.4.2 (RD-26): Queue3d is the one sorter of a camera's draws.
    const auto blended = [](const std::uint64_t entity, const float z) {
        R::Extracted3dItem item = Copy(entity, z);
        item.mesh = R::MeshId{20};
        item.blend = R::BlendMode::Alpha;
        return item;
    };
    std::vector<R::Extracted3dItem> items{Copy(1, 5.0F), blended(2, 10.0F), blended(3, 4.0F)};
    items.push_back(Copy(4, 1.0F));
    items.back().depthTest = false;
    std::vector<R::Queued3dDraw> queued{Queued(60, 7.0F, R::BlendMode::Alpha, {60, 61}), Queued(70, 3.0F, R::BlendMode::Opaque, {70}),
                                        Queued(80, 50.0F, R::BlendMode::Alpha, {80}, false)};
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, queued);
    REQUIRE(pass.has_value());
    const std::vector<std::uint32_t> firsts = FirstReds(*pass);
    CHECK_MESSAGE((firsts.size() >= 2 && firsts[0] == 70 && firsts[1] == 1), "[q3-opaque-group] an opaque queued draw sorts near to far among the opaque");
    CHECK_MESSAGE((firsts.size() >= 5 && firsts[2] == 2 && firsts[3] == 60 && firsts[4] == 3),
                  "[q3-blend-distance] a blended queued draw sorts far to near among the blended, by its origin");
    CHECK_MESSAGE((firsts.size() == 7 && firsts[5] == 80 && firsts[6] == 4), "[q3-overlay-group] a queued draw not depth-tested sorts among the overlays");
    // The blended queued draw: its own geometry and instances, in its order.
    REQUIRE(pass->draws.size() == 7);
    const R::Draw3D& own = pass->draws[3];
    CHECK_MESSAGE((own.mesh == R::MeshId{} && own.indexCount == 6 && own.instanceCount == 2 && Reds(*pass, own) == std::vector<std::uint32_t>{60, 61}),
                  "[q3-own-draw] a queued draw is one draw of its geometry and every instance of it, in its order");
    bool indices = own.indexOffset + 6 <= pass->indices.size();
    for (std::uint32_t i = 0; indices && i < 6; ++i) indices = pass->indices[own.indexOffset + i] == queued[0].indices[i];
    CHECK_MESSAGE((indices && own.vertexOffset + 4 <= pass->vertices.size()), "[q3-own-geometry] its vertices and indices go into the pass at its range");
    CHECK_MESSAGE((own.blend == R::BlendMode::Alpha && !own.depthWrite && pass->draws[5].depthTest == false),
                  "[q3-own-state] a queued draw keeps its blend, depth write and depth test");
}

TEST_CASE("pipeline3d: queued draws never join anything; their materials are put in by value") {
    // Two queued draws of one material and geometry side by side, and a blended item of the same material next to them.
    R::Extracted3dItem item = Copy(1, 9.0F);
    item.blend = R::BlendMode::Alpha;
    item.material = 1;
    std::vector<R::Extracted3dItem> items{item};
    std::vector<R::Queued3dDraw> queued{Queued(60, 8.0F, R::BlendMode::Alpha, {60}), Queued(61, 7.5F, R::BlendMode::Alpha, {61})};
    queued[0].material = kMaterials[1];
    queued[1].material = kMaterials[1];
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, queued);
    REQUIRE(pass.has_value());
    CHECK_MESSAGE(FirstReds(*pass) == (std::vector<std::uint32_t>{1, 60, 61}), "[q3-no-join] a queued draw neither joins nor takes in a neighbour");
    CHECK_MESSAGE((pass->materials.size() == 1 && pass->materials[0] == kMaterials[1] && pass->draws.size() == 3 && pass->draws[0].material == 0 &&
                   pass->draws[1].material == 0 && pass->draws[2].material == 0),
                  "[q3-material-value] a queued draw's material equal to an item's is the same one in the pass");
    // A material no item names is added after the items'.
    queued[1].material = Unlit(R::TextureId{9});
    const std::optional<R::Pass3D> other = R::Queue3d(Camera3d(), items, kMaterials, queued);
    REQUIRE(other.has_value());
    CHECK_MESSAGE((other->materials.size() == 2 && other->draws.size() == 3 && other->materials[other->draws[2].material] == queued[1].material &&
                   other->materials[other->draws[0].material] == kMaterials[1]),
                  "[q3-material-new] a material of its own is put in once, each draw naming its own");
}

TEST_CASE("pipeline3d: at one distance an item comes before a queued draw of its entity; a draw of nothing is left out") {
    std::vector<R::Extracted3dItem> items{Copy(5, 6.0F)};
    std::vector<R::Queued3dDraw> queued{Queued(5, 6.0F, R::BlendMode::Opaque, {90}), Queued(6, 2.0F, R::BlendMode::Opaque, {})};
    const std::optional<R::Pass3D> pass = R::Queue3d(Camera3d(), items, kMaterials, queued);
    REQUIRE(pass.has_value());
    CHECK_MESSAGE(FirstReds(*pass) == (std::vector<std::uint32_t>{5, 90}), "[q3-tie-item-first] ties of distance and entity: the item first");
    CHECK_MESSAGE(pass->draws.size() == 2, "[q3-empty-left-out] a queued draw without instances draws nothing");
}

// ---- A camera's picture with MSAA and FXAA (render-pipeline D declaration 2.4, D2-2). Tags "[aa-...]" are
// antialias_mutations.json's.

namespace {

// The name of a full-screen pass's shader ("" for another kind of pass or no name).
std::string ShaderOf(const R::RenderPass& pass, const R::RenderShaders& shaders) {
    const auto* f = std::get_if<R::PassFullscreen>(&pass);
    const std::string* name = f != nullptr ? shaders.NameOf(f->shader) : nullptr;
    return name != nullptr ? *name : std::string{};
}

} // namespace

TEST_CASE("pipeline3d: a multisampled camera draws its scene on its multisampled picture, PostProcess on its picture, Overlay on its target") {
    R::ExtractedCamera camera = Camera3d(R::TextureId{5});
    camera.picture = R::CameraPicture{R::TextureId{20}, std::nullopt, std::nullopt};
    camera.picture->multisampled = R::TextureId{22};
    camera.depth = R::TextureId{21};
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, kMaterials, {});
    REQUIRE(pass.has_value());
    CHECK_MESSAGE((pass->target == R::TextureId{22} && pass->depth == R::TextureId{21}), "[aa-scene-multisampled] its scene on its multisampled picture");
    CHECK_MESSAGE((R::PhaseTarget(camera, R::CameraPhase::Prepass) == R::TextureId{22} && R::PhaseTarget(camera, R::CameraPhase::Opaque) == R::TextureId{22} &&
                   R::PhaseTarget(camera, R::CameraPhase::Transparent) == R::TextureId{22}),
                  "[aa-phase-multisampled] Prepass to Transparent on the multisampled picture");
    CHECK_MESSAGE((R::PhaseTarget(camera, R::CameraPhase::PostProcess) == R::TextureId{20} && R::PhaseTarget(camera, R::CameraPhase::Overlay) == R::TextureId{5}),
                  "[aa-phase-resolved] PostProcess on the resolved picture, Overlay on the target");
}

TEST_CASE("compose: a multisampled camera clears its multisampled picture, resolves it after Transparent, then PostProcess, copy, Overlay") {
    R::RenderTextures textures;
    const R::TextureId picture = textures.CreateTarget(R::RenderTargetDesc{R::FollowTarget{}});
    const R::TextureId multisampled = textures.CreateTarget(R::RenderTargetDesc{.size = R::FollowTarget{}, .samples = 4});
    const R::TextureId depth = textures.CreateTarget(R::RenderTargetDesc{.size = R::FollowTarget{}, .format = R::RenderTargetFormat::Depth, .samples = 4});
    R::ExtractedCameras cameras;
    R::ExtractedCamera world = Camera3d(std::nullopt, 0);
    world.clear = R::Color8{1, 2, 3, 255};
    world.picture = R::CameraPicture{picture, std::nullopt, std::nullopt};
    world.picture->multisampled = multisampled;
    world.depth = depth;
    world.computed.viewport = C::Viewport{{10, 0}, {80, 100}};
    cameras.cameras = {world};
    R::CameraPasses passes;
    passes.byCamera.resize(1);
    passes.byCamera[0][R::CameraPhase::Opaque].push_back(*R::Queue3d(world, {}, kMaterials, {}));
    R::Pass2D blended;
    blended.target = R::PhaseTarget(world, R::CameraPhase::Transparent);
    passes.byCamera[0][R::CameraPhase::Transparent].push_back(blended);
    R::PassFullscreen post;
    post.target = picture;
    post.inputs = {};
    passes.byCamera[0][R::CameraPhase::PostProcess].push_back(post);
    R::Pass2D overlay;
    passes.byCamera[0][R::CameraPhase::Overlay].push_back(overlay);
    R::RenderCommands out;
    R::RenderShaders shaders;
    R::ComposePasses(cameras, passes, shaders, out);
    REQUIRE_MESSAGE(out.passes.size() == 8, "[aa-msaa-all] target clear, multisampled clear, scene, transparent, resolve, post, copy, overlay");
    const auto* cleared = std::get_if<R::Pass2D>(&out.passes[1]);
    CHECK_MESSAGE((cleared != nullptr && cleared->target == multisampled && cleared->clear == R::Color8{1, 2, 3, 255}),
                  "[aa-msaa-clear-multisampled] the multisampled picture cleared whole, not the resolved one");
    const auto* transparent = std::get_if<R::Pass2D>(&out.passes[3]);
    CHECK_MESSAGE((transparent != nullptr && transparent->target == multisampled), "[aa-msaa-transparent-before-resolve] Transparent before the resolve");
    const auto* resolve = std::get_if<R::PassResolve>(&out.passes[4]);
    CHECK_MESSAGE((resolve != nullptr && resolve->source == multisampled && resolve->target == picture),
                  "[aa-msaa-resolve-placed] the resolve after Transparent, before PostProcess");
    CHECK_MESSAGE((std::holds_alternative<R::PassFullscreen>(out.passes[5]) && std::get<R::PassFullscreen>(out.passes[5]).target == picture),
                  "[aa-msaa-post-after-resolve] PostProcess on the resolved picture");
    const auto* copy = std::get_if<R::PassFullscreen>(&out.passes[6]);
    REQUIRE_MESSAGE((copy != nullptr && ShaderOf(out.passes[6], shaders) == "copy.frag"), "[aa-msaa-copy] a camera with Msaa alone is copied onto its target");
    CHECK_MESSAGE((!copy->target && copy->inputs == std::vector<R::TextureId>{picture} && copy->viewport == R::PixelRect{10, 0, 80, 100} &&
                   copy->blend == R::BlendMode::Opaque && copy->parameters.empty()),
                  "[aa-msaa-copy-pass] its picture onto its target over its viewport, the first replacing");
    CHECK_MESSAGE(std::holds_alternative<R::Pass2D>(out.passes[7]), "[aa-msaa-overlay-last] its Overlay after its output pass");
    CHECK_MESSAGE(!R::FirstUnwrittenRead(out, textures).has_value(), "[aa-msaa-written] each picture drawn before it is read (RP-3)");
    CHECK_MESSAGE(!R::FirstMultisampledRead(out, textures).has_value(), "[aa-msaa-not-sampled] nothing samples the multisampled picture");
    CHECK_MESSAGE(!R::FirstMismatchedResolve(out, textures).has_value(), "[aa-msaa-resolve-fits] the resolve fits");
    CHECK_MESSAGE(!R::FirstDepthOfOtherSamples(out, textures).has_value(), "[aa-msaa-depth-samples] the scene's depth of its picture's samples");
}

TEST_CASE("compose: the output pass of each picture: linear light encoded, bytes copied, the current picture; a later camera's blends") {
    R::ExtractedCamera hdr = Camera3d(std::nullopt, 0);
    hdr.clear = R::Color8{1, 1, 1, 255};
    hdr.picture = R::CameraPicture{R::TextureId{20}, std::nullopt, std::nullopt};
    hdr.hdr = true;
    R::ExtractedCamera second = Camera3d(std::nullopt, 1);
    second.picture = R::CameraPicture{R::TextureId{21}, std::nullopt, R::TextureId{31}};
    second.secondCurrent = true;
    second.hdr = true;
    second.computed.viewport = C::Viewport{{0, 0}, {50, 100}};
    R::ExtractedCamera bytes = Camera3d(std::nullopt, 2);
    bytes.picture = R::CameraPicture{R::TextureId{22}, std::nullopt, std::nullopt};
    bytes.fxaa = R::Fxaa{};
    R::ExtractedCamera msaa = Camera3d(std::nullopt, 3);
    msaa.picture = R::CameraPicture{R::TextureId{23}, std::nullopt, std::nullopt};
    msaa.picture->multisampled = R::TextureId{33};
    R::ExtractedCamera plain = Camera3d(std::nullopt, 4);
    R::ExtractedCameras cameras;
    cameras.cameras = {hdr, second, bytes, msaa, plain};
    R::CameraPasses passes;
    passes.byCamera.resize(5);
    R::RenderCommands out;
    R::RenderShaders shaders;
    R::ComposePasses(cameras, passes, shaders, out);
    // hdr: target clear, picture clear, output; second: picture clear, output; bytes: picture clear, copy; msaa:
    // multisampled clear, resolve, copy; plain: nothing. No tonemapping or FXAA: those are PostProcess passes.
    REQUIRE_MESSAGE(out.passes.size() == 10, "[aa-output-all] each camera's clear and output pass; none for a camera without a picture");
    const auto* hdrOut = std::get_if<R::PassFullscreen>(&out.passes[2]);
    CHECK_MESSAGE((hdrOut != nullptr && ShaderOf(out.passes[2], shaders) == "output_linear.frag" && !hdrOut->target &&
                   hdrOut->inputs == std::vector<R::TextureId>{R::TextureId{20}} && hdrOut->blend == R::BlendMode::Opaque),
                  "[aa-output-hdr] a picture of linear light: the linear output pass onto its target, the first replacing");
    const auto* secondOut = std::get_if<R::PassFullscreen>(&out.passes[4]);
    CHECK_MESSAGE((secondOut != nullptr && ShaderOf(out.passes[4], shaders) == "output_linear.frag" &&
                   secondOut->inputs == std::vector<R::TextureId>{R::TextureId{31}} && secondOut->viewport == R::PixelRect{0, 0, 50, 100}),
                  "[aa-output-current] the output pass reads the current picture (the second after an odd number of writes), over its viewport");
    CHECK_MESSAGE(secondOut->blend == R::BlendMode::Premultiplied, "[aa-output-later-blends] a later camera's output pass blends");
    const auto* bytesOut = std::get_if<R::PassFullscreen>(&out.passes[6]);
    CHECK_MESSAGE((bytesOut != nullptr && ShaderOf(out.passes[6], shaders) == "copy.frag" && bytesOut->inputs == std::vector<R::TextureId>{R::TextureId{22}} &&
                   !bytesOut->target && bytesOut->blend == R::BlendMode::Premultiplied),
                  "[aa-output-bytes] a picture of bytes: the copy of it onto its target");
    CHECK_MESSAGE(std::holds_alternative<R::PassResolve>(out.passes[8]), "[aa-output-msaa-resolve] Msaa: its resolve");
    const auto* copyOut = std::get_if<R::PassFullscreen>(&out.passes[9]);
    CHECK_MESSAGE((copyOut != nullptr && ShaderOf(out.passes[9], shaders) == "copy.frag" && copyOut->inputs == std::vector<R::TextureId>{R::TextureId{23}} &&
                   copyOut->blend == R::BlendMode::Premultiplied),
                  "[aa-output-copy] Msaa alone: the copy of its picture");
}

TEST_CASE("compose: post-processing writes: each pass reads the current picture and writes the other; tonemapping, then FXAA") {
    R::RenderTextures textures;
    textures.SetMainSize(R::TargetSize{8, 8});
    R::CameraPictures pictures;
    R::SyncCameraPictures(std::vector<R::CameraPictureNeed>{{1, std::nullopt, true, 1}, {2, std::nullopt, false, 1}, {3, std::nullopt, true, 1}},
                          textures, pictures);
    R::RenderShaders shaders;
    R::ExtractedCamera hdrFxaa = Camera3d(std::nullopt, 0);
    hdrFxaa.entity = 1;
    hdrFxaa.picture = pictures.Of(1)->picture;
    hdrFxaa.hdr = true;
    hdrFxaa.tonemapping = R::Tonemapping::Method::AcesFitted;
    hdrFxaa.fxaa = R::Fxaa{R::Fxaa::Sensitivity::Low, R::Fxaa::Sensitivity::Ultra};
    const R::TextureId colour = hdrFxaa.picture->colour;
    const std::optional<R::PassFullscreen> tonemapping = R::CameraTonemappingPass(shaders, hdrFxaa, pictures, textures);
    REQUIRE_MESSAGE(tonemapping, "[pp-write-tonemapping] a Hdr camera with a curve has a tonemapping pass");
    REQUIRE(hdrFxaa.picture->second);
    const R::TextureId second = *hdrFxaa.picture->second;
    CHECK_MESSAGE((*shaders.NameOf(tonemapping->shader) == "tonemapping.frag" && tonemapping->inputs == std::vector<R::TextureId>{colour} &&
                   tonemapping->target == second && !tonemapping->viewport && tonemapping->blend == R::BlendMode::Opaque &&
                   R::CurrentPicture(hdrFxaa) == second && pictures.Of(1)->picture.second == second),
                  "[pp-write-tonemapping] tonemapping reads the picture and writes the whole second one, which becomes current");
    const R::PassFullscreen curve = R::TonemappingPass(shaders, colour, second, std::nullopt, hdrFxaa.tonemapping, hdrFxaa.grading, R::BlendMode::Opaque);
    CHECK_MESSAGE((hdrFxaa.tonemapping != R::Tonemapping::Method::None && tonemapping->parameters == curve.parameters),
                  "[pp-write-tonemapping-curve] by the camera's method and grading");
    const std::optional<R::PassFullscreen> fxaa = R::CameraFxaaPass(shaders, hdrFxaa, pictures, textures);
    REQUIRE(fxaa);
    const R::ShaderAbi::FxaaParameters low = R::ShaderAbi::ToFxaaParameters(static_cast<std::uint8_t>(R::Fxaa::Sensitivity::Low),
                                                                            static_cast<std::uint8_t>(R::Fxaa::Sensitivity::Ultra), true);
    CHECK_MESSAGE((*shaders.NameOf(fxaa->shader) == "fxaa.frag" && fxaa->inputs == std::vector<R::TextureId>{second} && fxaa->target == colour &&
                   !fxaa->viewport && R::CurrentPicture(hdrFxaa) == colour && fxaa->parameters.size() == sizeof(low) &&
                   std::memcmp(fxaa->parameters.data(), &low, sizeof(low)) == 0),
                  "[pp-write-fxaa] FXAA reads that and writes the first again, its luma of linear light, its thresholds each its own");
    R::ExtractedCamera bytes = Camera3d(std::nullopt, 1);
    bytes.entity = 2;
    bytes.picture = pictures.Of(2)->picture;
    bytes.fxaa = R::Fxaa{};
    CHECK_MESSAGE(!R::CameraTonemappingPass(shaders, bytes, pictures, textures), "[pp-write-no-hdr] no tonemapping without Hdr");
    const std::optional<R::PassFullscreen> bytesFxaa = R::CameraFxaaPass(shaders, bytes, pictures, textures);
    REQUIRE(bytesFxaa);
    R::ShaderAbi::FxaaParameters lanes{};
    std::memcpy(&lanes, bytesFxaa->parameters.data(), sizeof(lanes));
    CHECK_MESSAGE((bytesFxaa->inputs == std::vector<R::TextureId>{bytes.picture->colour} && lanes.lanes[2] == 0.0F),
                  "[pp-write-fxaa-bytes] FXAA of a picture of bytes takes its luma as it is");
    R::ExtractedCamera none = Camera3d(std::nullopt, 2);
    none.entity = 3;
    none.picture = pictures.Of(3)->picture;
    none.hdr = true;
    none.tonemapping = R::Tonemapping::Method::None;
    CHECK_MESSAGE((!R::CameraTonemappingPass(shaders, none, pictures, textures) && R::CurrentPicture(none) == none.picture->colour && !none.picture->second),
                  "[pp-write-none] Tonemapping None: no tonemapping pass (Bevy's), the picture stays current, no second picture made");
    R::ExtractedCamera plain = Camera3d(std::nullopt, 3);
    plain.fxaa = R::Fxaa{};
    CHECK_MESSAGE(!R::CameraFxaaPass(shaders, plain, pictures, textures), "[pp-write-no-picture] a camera without a picture takes no write");
}

TEST_CASE("pipeline3d: a TAA camera's Queue3d draws jittered and gives the frame before beside its pass, in its order; another camera's not") {
    R::ExtractedCamera camera = Camera3d();
    R::CameraTaa taa;
    taa.jitteredClipFromWorld = At(0.5F, 0.0F, 0.0F);
    camera.taa = taa;
    // A TAA camera has motion (ExtractCameraMotion gives it its history beside its TAA).
    camera.history = R::CameraHistory{};
    // a, b: one retained mesh (one draw of two instances), a moved; c, d: skinned, c's vertices moved; e: a queued draw.
    R::Extracted3dItem a = Item(1, 2.0F);
    a.mesh = R::MeshId{7};
    a.indexCount = 3;
    a.color = R::Color8{1, 0, 0, 255};
    a.previousWorld = At(-1.0F, 0.0F, 2.0F);
    R::Extracted3dItem b = a;
    b.entity = 2;
    b.world = At(0.0F, 0.0F, 3.0F);
    b.color = R::Color8{2, 0, 0, 255};
    b.previousWorld.reset();
    R::Extracted3dItem c = Item(3, 4.0F);
    c.mesh = R::MeshId{};
    c.vertices = std::vector<R::Vertex3D>(3);
    c.vertices[1].position = {1.0F, 0.0F, 0.0F};
    c.previousVertices = std::vector<R::Vertex3D>(3);
    c.previousVertices[1].position = {0.5F, 0.0F, 0.0F};
    c.indices = {0, 1, 2};
    c.color = R::Color8{3, 0, 0, 255};
    R::Extracted3dItem d = c;
    d.entity = 4;
    d.world = At(0.0F, 0.0F, 5.0F);
    d.previousVertices.clear();
    d.color = R::Color8{4, 0, 0, 255};
    R::Queued3dDraw e;
    e.entity = 5;
    e.mesh = R::MeshId{8};
    e.indexCount = 3;
    e.origin = {0.0F, 0.0F, 6.0F};
    e.instances = {R::Instance3D{At(0.0F, 0.0F, 6.0F), R::Color8{5, 0, 0, 255}, 0, 0}};
    const std::vector<R::Extracted3dItem> items{a, b, c, d};
    const std::vector<R::Queued3dDraw> queued{e};
    R::PreviousGeometry previous;
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, items, kMaterials, queued, {}, &previous);
    REQUIRE(pass.has_value());
    CHECK_MESSAGE(pass->clipFromWorld.values == taa.jitteredClipFromWorld.values, "[taa-queue-jittered] the 3D pass draws jittered (ClipFromWorld3d)");
    REQUIRE_MESSAGE((previous.instances.size() == pass->instances.size() && previous.vertices.size() == pass->vertices.size()),
                    "[taa-queue-previous-aligned] one previous instance per instance, one previous vertex per vertex");
    for (std::size_t i = 0; i < pass->instances.size(); ++i) {
        const R::Instance3D& now = pass->instances[i];
        const R::Instance3D& before = previous.instances[i];
        CHECK_MESSAGE(before.color == now.color, "[taa-queue-previous-order] in the instance's place");
        const std::uint8_t which = now.color.r;
        const M::Matrix4 expected = which == 1 ? At(-1.0F, 0.0F, 2.0F) : now.world;
        CHECK_MESSAGE(before.world.values == expected.values, "[taa-queue-previous-world] its previousWorld, else its world: item " << int{which});
    }
    // c's vertices then d's, each draw's at its vertex offset.
    bool sawC = false;
    for (const R::Draw3D& draw : pass->draws) {
        if (draw.mesh != R::MeshId{} || draw.instanceCount != 1) continue;
        const std::uint8_t which = pass->instances[draw.instanceOffset].color.r;
        const float expected = which == 3 ? 0.5F : 1.0F;
        CHECK_MESSAGE(previous.vertices[draw.vertexOffset + 1].position.x == expected, "[taa-queue-previous-vertices] its previousVertices, else its vertices");
        sawC = sawC || which == 3;
    }
    CHECK(sawC);

    R::PreviousGeometry none;
    const std::optional<R::Pass3D> plain = R::Queue3d(Camera3d(), items, kMaterials, queued, {}, &none);
    REQUIRE(plain.has_value());
    CHECK_MESSAGE((none.instances.empty() && none.vertices.empty() && plain->clipFromWorld.values == Camera3d().view.clipFromWorld.values),
                  "[taa-queue-none] no TAA: unjittered, no frame before");
}

TEST_CASE("pipeline3d: a TAA camera's prepass writes its motion by its unjittered views and the frame before; another's prepass none") {
    R::ExtractedCamera camera = Camera3d();
    camera.prepass = true;
    camera.depth = R::TextureId{9};
    R::CameraTaa taa;
    taa.jitteredClipFromWorld = At(0.5F, 0.0F, 0.0F);
    R::CameraHistory history;
    history.reset = false;
    history.previousClipFromWorld = At(0.0F, 0.25F, 0.0F);
    camera.history = history;
    camera.taa = taa;
    camera.motion = R::TextureId{10};
    R::Extracted3dItem a = Item(1, 2.0F);
    a.mesh = R::MeshId{7};
    a.indexCount = 3;
    a.previousWorld = At(-1.0F, 0.0F, 2.0F);
    const std::vector<R::Extracted3dItem> items{a};
    R::PreviousGeometry previous;
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, items, kMaterials, {}, {}, &previous);
    REQUIRE(pass.has_value());
    const std::optional<R::PassDepth> prepass = R::PrepassOf(camera, *pass, previous);
    REQUIRE(prepass.has_value());
    CHECK_MESSAGE((prepass->motion == camera.motion && prepass->motionClipFromWorld.values == camera.view.clipFromWorld.values &&
                   prepass->previousClipFromWorld.values == history.previousClipFromWorld.values),
                  "[taa-prepass-motion] its motion target, this frame's view and the frame before's, both unjittered");
    CHECK_MESSAGE((prepass->clipFromWorld.values == taa.jitteredClipFromWorld.values && prepass->previousInstances.size() == 1 &&
                   prepass->previousInstances[0].world.values == At(-1.0F, 0.0F, 2.0F).values),
                  "[taa-prepass-previous] its depth jittered as the scene's; the frame before's instance");
    R::ExtractedCamera other = camera;
    other.taa.reset();
    other.history.reset();
    other.motion.reset();
    const std::optional<R::PassDepth> plain = R::PrepassOf(other, *pass);
    REQUIRE(plain.has_value());
    CHECK_MESSAGE((!plain->motion && plain->previousInstances.empty()), "[taa-prepass-none] no TAA: no motion (C4's prepass as it was)");
}
