// The forward decal as data (render-effects declaration E.6.3 D1; Design Invariants RD-29, RD-4): render's decal quad,
// the material ForwardDecalMaterialOf makes, the view's prepass depth a 3D pass reads and the copy a depth-only pass
// writes (RP-3), the view's viewFromClip. No World, no backend. Tags "[rd-decal-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/transform/Transform.hpp"

namespace C = GYO::Engine::Camera;
namespace M = GYO::Engine::Math;
namespace Md = GYO::Engine::Model;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

M::Vec3 Sub(const M::Vec3 a, const M::Vec3 b) { return M::Vec3{a.x - b.x, a.y - b.y, a.z - b.z}; }

// The name of a material's variant of this key ("" for none).
std::string VariantOf(const R::Material3d& material, const R::ShaderVariantKey key) {
    for (const R::NamedShaderVariant& v : std::get<R::MaterialShader>(material.shader).variants) {
        if (v.key == key) return v.name;
    }
    return {};
}

std::vector<std::uint8_t> Bytes(const R::Material3d& material) { return std::get<std::vector<std::uint8_t>>(material.parameters); }

} // namespace

TEST_CASE("render: ForwardDecalModel is a 1 by 1 quad on the XZ plane facing +Y, its tangents along u, one for the process") {
    const std::shared_ptr<const Md::ModelData> model = R::ForwardDecalModel();
    REQUIRE((model != nullptr && model->nodes.size() == 1 && model->meshes.size() == 1));
    CHECK_MESSAGE(R::ForwardDecalModel().get() == model.get(), "[rd-decal-model-shared] the same model each time");
    const Md::Mesh& mesh = model->meshes.front();
    REQUIRE((mesh.positions.size() == 4 && mesh.normals.size() == 4 && mesh.uvs.size() == 4 && mesh.tangents.size() == 4 && mesh.indices.size() == 6));
    bool onPlane = true;
    for (std::size_t v = 0; v < 4; ++v) {
        const M::Vec3 p = mesh.positions[v];
        onPlane = onPlane && p.y == 0.0F && std::abs(std::abs(p.x) - 0.5F) < 1e-6F && std::abs(std::abs(p.z) - 0.5F) < 1e-6F;
        // uv (0, 0) at (-0.5, -0.5), u along +X, v along +Z.
        onPlane = onPlane && std::abs(mesh.uvs[v].x - (p.x + 0.5F)) < 1e-6F && std::abs(mesh.uvs[v].y - (p.z + 0.5F)) < 1e-6F;
        onPlane = onPlane && mesh.normals[v].x == 0.0F && mesh.normals[v].y == 1.0F && mesh.normals[v].z == 0.0F;
    }
    CHECK_MESSAGE(onPlane, "[rd-decal-model-shape] its corners at +-0.5 on XZ, normal +Y, uv from the corner (-0.5, -0.5)");
    bool front = true;
    for (std::size_t t = 0; t < 6; t += 3) {
        const M::Vec3 a = mesh.positions[mesh.indices[t]];
        const M::Vec3 n = M::Cross(Sub(mesh.positions[mesh.indices[t + 1]], a), Sub(mesh.positions[mesh.indices[t + 2]], a));
        // Left-handed: a triangle whose right-hand-rule cross points away from the viewer faces it.
        front = front && n.y < 0.0F;
    }
    CHECK_MESSAGE(front, "[rd-decal-model-front] both triangles face +Y in the engine's left-handed space (drawn with Back culled)");
    bool tangents = true;
    for (const std::array<float, 4>& t : mesh.tangents) {
        // u grows along +X; v falls along -Z, where w * cross(+Y, T) points (Tangents.hpp): w +1.
        tangents = tangents && std::abs(t[0] - 1.0F) < 1e-5F && std::abs(t[1]) < 1e-5F && std::abs(t[2]) < 1e-5F && t[3] == 1.0F;
    }
    CHECK_MESSAGE(tangents, "[rd-decal-model-tangents] tangent +X, its sign +1: the bitangent -Z, where v falls (GenerateTangents)");
}

TEST_CASE("render: ForwardDecalMaterialOf is StandardMaterialOf's with the decal shaders, the fade lane, no depth test or write") {
    R::StandardMaterial standard;
    standard.baseColor = {0.2F, 0.4F, 0.6F, 0.8F};
    standard.blend = R::BlendMode::Alpha;
    standard.cull = R::CullMode::None;
    const R::Material3d plain = R::StandardMaterialOf(standard);
    const R::Material3d decal = R::ForwardDecalMaterialOf(standard);
    CHECK_MESSAGE((VariantOf(decal, R::FragmentKey(R::ColourSpace::Encoded)) == "standard_decal.frag" &&
                   VariantOf(decal, R::FragmentKey(R::ColourSpace::Linear)) == "standard_decal_linear.frag" &&
                   std::get<R::MaterialShader>(decal.shader).variants.size() == 2),
                  "[rd-decal-material-shaders] the lit decal pair, no dithered variant");
    standard.unlit = true;
    const R::Material3d unlit = R::ForwardDecalMaterialOf(standard);
    CHECK_MESSAGE((VariantOf(unlit, R::FragmentKey(R::ColourSpace::Encoded)) == "standard_unlit_decal.frag" &&
                   VariantOf(unlit, R::FragmentKey(R::ColourSpace::Linear)) == "standard_unlit_decal_linear.frag" && unlit.textures.size() == 1),
                  "[rd-decal-material-unlit] the unlit decal pair, the base colour texture alone");
    bool sameTextures = decal.textures.size() == plain.textures.size();
    for (std::size_t i = 0; sameTextures && i < decal.textures.size(); ++i) {
        sameTextures = decal.textures[i].format == plain.textures[i].format && decal.textures[i].filter == plain.textures[i].filter;
    }
    CHECK_MESSAGE((sameTextures && decal.blend == R::BlendMode::Alpha && decal.cull == R::CullMode::None),
                  "[rd-decal-material-standard] StandardMaterialOf's textures, the material's blend and cull");
    CHECK_MESSAGE((!decal.depthTest && decal.depthWrite == std::optional<bool>{false}), "[rd-decal-material-depth] no depth test (Bevy's Always), no depth write");
    const std::vector<std::uint8_t> bytes = Bytes(decal);
    REQUIRE(bytes.size() == sizeof(Abi::ForwardDecalParameters));
    CHECK_MESSAGE(std::memcmp(bytes.data(), Bytes(plain).data(), sizeof(Abi::StandardMaterialParameters)) == 0,
                  "[rd-decal-material-parameters] StandardMaterial's parameters first");
    const auto lane = [](const R::Material3d& m) {
        Abi::ForwardDecalParameters p{};
        std::memcpy(&p, Bytes(m).data(), sizeof(p));
        return p.decal[0];
    };
    CHECK_MESSAGE(lane(decal) == doctest::Approx(0.125F), "[rd-decal-material-fade] the default fade 8: its inverse");
    CHECK_MESSAGE(lane(R::ForwardDecalMaterialOf(R::StandardMaterial{}, 2.0F)) == doctest::Approx(0.5F), "[rd-decal-material-fade] fade 2: 0.5");
    CHECK_MESSAGE(lane(R::ForwardDecalMaterialOf(R::StandardMaterial{}, 0.0F)) == doctest::Approx(1000.0F), "[rd-decal-material-fade-min] fade 0: 1 / 0.001");
}

TEST_CASE("render: a 3D pass reads its view's prepass depth; a depth-only pass writes its depth copy (RP-3)") {
    R::Pass3D pass;
    CHECK(R::ReadsOf(pass).empty());
    pass.lighting.prepassDepth = R::TextureId{7};
    CHECK_MESSAGE(R::ReadsOf(pass) == std::vector<R::TextureId>{R::TextureId{7}}, "[rd-decal-reads] the prepass depth is read");
    R::PassDepth prepass;
    prepass.target = R::TextureId{3};
    prepass.depthCopy = R::TextureId{8};
    const R::PassWrites writes = R::WritesOf(prepass);
    CHECK_MESSAGE((writes.depthTarget == R::TextureId{3} && writes.others == std::vector<R::TextureId>{R::TextureId{8}}), "[rd-decal-writes] the copy is written");
}

TEST_CASE("render: the view's viewFromClip is its projection's inverse, packed after the colour grading") {
    const C::TargetSize size{{40, 24}, 1.0F};
    R::ExtractedCamera camera;
    camera.computed = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
    camera.view = C::ViewOf(camera.computed, T::GlobalTransform{});
    const R::ViewLighting view = R::ViewLightingOf(camera);
    const M::Matrix4 identity = M::Multiply(view.viewFromClip, camera.computed.clipFromView);
    bool inverse = true;
    for (std::size_t i = 0; i < 16; ++i) inverse = inverse && std::abs(identity.values[i] - ((i % 5 == 0) ? 1.0F : 0.0F)) < 1e-4F;
    CHECK_MESSAGE(inverse, "[rd-decal-view-from-clip] viewFromClip times clipFromView is the identity");
    const Abi::GpuView gpu = Abi::ToGpu(view);
    CHECK_MESSAGE(std::memcmp(gpu.viewFromClip, view.viewFromClip.values.data(), sizeof(gpu.viewFromClip)) == 0, "[rd-abi-view-from-clip] packed as stored");
    CHECK_MESSAGE(offsetof(Abi::GpuView, viewFromClip) == offsetof(Abi::GpuView, environmentRotation) + sizeof(Abi::GpuView::environmentRotation),
                  "[rd-abi-view-from-clip-last] after the environment's rotation, the last field before it: the fields before it keep their offsets");
}
