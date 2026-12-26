// Lights, the exposure and StandardMaterial as data (render-pipeline declaration section 19; Design Invariants RD-17,
// RD-18, RD-4): the components' defaults, what a light is extracted as, a view's lights (LightsFor), StandardMaterialOf,
// the vertex and lighting ABI, and the normals and tangents of the 3D pipeline (MeshVertices, TransformNormal,
// TransformTangent, SkinVertices). No World, no backend. Tags "[lt-...]", "[sm-...]" and "[p3-...]" are the mutants'
// expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <numbers>
#include <optional>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/transform/Transform.hpp"

namespace C = GYO::Engine::Camera;
namespace Md = GYO::Engine::Model;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

bool Near(const float a, const float b, const float epsilon = 1e-4F) { return std::fabs(a - b) <= epsilon * std::fmax(1.0F, std::fabs(b)); }
bool Near(const M::Vec3 a, const M::Vec3 b, const float epsilon = 1e-4F) { return Near(a.x, b.x, epsilon) && Near(a.y, b.y, epsilon) && Near(a.z, b.z, epsilon); }

M::Matrix4 At(const float x, const float y, const float z) { return M::MakeTranslation({x, y, z}); }

// A 3D camera at (1, 0, -2) looking along +Z on a 100 x 100 target (as Pipeline3dTests').
R::ExtractedCamera Camera3d(const std::uint64_t entity = 9) {
    const C::TargetSize size{{100, 100}, 1.0F};
    R::ExtractedCamera camera;
    camera.entity = entity;
    camera.computed = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
    camera.view = C::ViewOf(camera.computed, T::GlobalTransform{At(1, 0, -2)});
    camera.is3d = true;
    return camera;
}

R::ExtractedLight Point(const std::uint64_t entity, const M::Vec3 position, const float range = 1.0F, const std::uint32_t layers = 1) {
    R::PointLight light;
    light.range = range;
    return R::ExtractLight(entity, At(position.x, position.y, position.z), light, layers);
}

R::ExtractedLight Spot(const std::uint64_t entity, const M::Vec3 position) {
    return R::ExtractLight(entity, At(position.x, position.y, position.z), R::SpotLight{}, 1);
}

R::ExtractedLight Directional(const std::uint64_t entity, const std::uint32_t layers = 1) {
    return R::ExtractLight(entity, M::Matrix4{}, R::DirectionalLight{}, layers);
}

Abi::StandardMaterialParameters ParametersOf(const R::Material3d& material) {
    Abi::StandardMaterialParameters p{};
    const auto& bytes = std::get<std::vector<std::uint8_t>>(material.parameters);
    REQUIRE(bytes.size() == sizeof(p));
    std::memcpy(&p, bytes.data(), sizeof(p));
    return p;
}

} // namespace

TEST_CASE("render: the lights'; the ambient light's and the exposure's defaults are Bevy's") {
    CHECK_MESSAGE(R::DirectionalLight{}.illuminance == 10000.0F, "[lt-defaults] a directional light: AMBIENT_DAYLIGHT, 10 000 lux");
    CHECK_MESSAGE((R::PointLight{}.intensity == 1000000.0F && R::PointLight{}.range == 20.0F), "[lt-defaults] a point light: 1 000 000 lm, 20 m");
    CHECK_MESSAGE((R::SpotLight{}.innerAngle == 0.0F && Near(R::SpotLight{}.outerAngle, std::numbers::pi_v<float> / 4.0F)),
                  "[lt-defaults] a spot light: full on its axis, none past a quarter of pi");
    CHECK_MESSAGE((R::GlobalAmbientLight{}.brightness == 80.0F && R::AmbientLight{}.brightness == 80.0F), "[lt-defaults] ambient: 80 cd/m^2");
    CHECK_MESSAGE(R::Exposure{}.ev100 == 9.7F, "[lt-exposure-default] Bevy's EV100_BLENDER");
    // exp2(-9.7) / 1.2, worked out in double precision.
    CHECK_MESSAGE(Near(R::Exposure{}.Scale(), static_cast<float>(std::exp2(-9.7) / 1.2)), "[lt-exposure-scale] exp2(-ev100) / 1.2");
    CHECK_MESSAGE(Near(R::Exposure{8.0F}.Scale(), static_cast<float>(std::exp2(-8.0) / 1.2)), "[lt-exposure-scale] another ev100");
    CHECK_MESSAGE(R::ExtractedCamera{}.exposure == R::Exposure{}.Scale(), "[lt-exposure-camera] a camera without Exposure takes the default's");
}

TEST_CASE("render: a light is extracted along its entity's forward; its colour linear times its strength") {
    // Its local axes in the world as the matrix's columns: x to -Z, y to +Y, forward +Z to +X; at (3, 4, 5).
    M::Matrix4 turned;
    turned.values = {0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 3, 4, 5, 1};
    R::DirectionalLight sun;
    sun.color = R::Color8{255, 128, 0, 255};
    sun.illuminance = 2.0F;
    const R::ExtractedLight d = R::ExtractLight(7, turned, sun, 4);
    CHECK_MESSAGE((d.kind == R::LightKind::Directional && d.entity == 7 && d.layers == 4), "[lt-extract] the kind, the entity, the layers");
    CHECK_MESSAGE(Near(d.direction, {1.0F, 0.0F, 0.0F}), "[lt-forward] it shines along its entity's forward");
    CHECK_MESSAGE(Near(d.colour, {2.0F, 2.0F * M::DecodeSrgb(128.0F / 255.0F), 0.0F}), "[lt-colour-decoded] its colour decoded, times its illuminance");
    R::PointLight lamp;
    lamp.intensity = 800.0F;
    lamp.range = 6.0F;
    const R::ExtractedLight p = R::ExtractLight(8, turned, lamp, 1);
    CHECK_MESSAGE((p.kind == R::LightKind::Point && Near(p.position, {3.0F, 4.0F, 5.0F}) && p.range == 6.0F), "[lt-extract-point] where it is, its range");
    CHECK_MESSAGE(Near(p.colour.x, 800.0F / (4.0F * std::numbers::pi_v<float>)), "[lt-candela] lumens to candela: over 4 pi");
    CHECK_MESSAGE((p.spotScale == 0.0F && p.spotOffset == 1.0F), "[lt-point-no-cone] a point light has no cone");
    R::SpotLight cone;
    cone.innerAngle = 0.2F;
    cone.outerAngle = 0.5F;
    const R::ExtractedLight s = R::ExtractLight(9, turned, cone, 1);
    const float scale = 1.0F / (std::cos(0.2F) - std::cos(0.5F));
    CHECK_MESSAGE((s.kind == R::LightKind::Spot && Near(s.spotScale, scale) && Near(s.spotOffset, -std::cos(0.5F) * scale)),
                  "[lt-spot-cone] Bevy's spot_scale and spot_offset: full at the inner angle, none at the outer one");
    CHECK_MESSAGE(Near(s.colour.x, 1000000.0F / (4.0F * std::numbers::pi_v<float>)), "[lt-candela] a spot light's over 4 pi too (Bevy's)");
    CHECK_MESSAGE(Near(R::AmbientOf(R::Color8{255, 255, 255, 255}, 80.0F), {80.0F, 80.0F, 80.0F}), "[lt-ambient] colour times brightness");
}

TEST_CASE("pipeline3d: a view's lights are those of its layers; the point and spot ones whose range reaches its frustum") {
    const R::ExtractedCamera camera = Camera3d();
    R::ExtractedLights lights;
    lights.lights.push_back(Point(1, {1.0F, 0.0F, 10.0F}));
    lights.lights.push_back(Point(2, {1.0F, 0.0F, 11.0F}, 1.0F, 2));
    // Behind the camera, its range far from the near plane.
    lights.lights.push_back(Point(3, {1.0F, 0.0F, -20.0F}, 5.0F));
    // Behind the camera, its range reaching in front of it.
    lights.lights.push_back(Point(4, {1.0F, 0.0F, -4.0F}, 3.0F));
    // In front of the camera with no range: it reaches nothing.
    lights.lights.push_back(Point(7, {1.0F, 0.0F, 12.0F}, 0.0F));
    lights.lights.push_back(Directional(5));
    lights.lights.push_back(Directional(6, 2));
    std::uint64_t dropped = 0;
    const R::ViewLighting view = R::LightsFor(camera, lights, dropped, {});
    const auto has = [&](const float z) {
        return std::count_if(view.points.begin(), view.points.end(), [&](const R::ViewPointLight& p) { return Near(p.position.z, z); });
    };
    CHECK_MESSAGE(has(10.0F) == 1, "[lt-layers-kept] the light of its layer");
    CHECK_MESSAGE(has(11.0F) == 0, "[lt-layers] not the other layer's");
    CHECK_MESSAGE(has(-4.0F) == 1, "[lt-frustum-reach] a light behind it whose range reaches into its frustum");
    CHECK_MESSAGE(has(-20.0F) == 0, "[lt-frustum-out] a light whose range is wholly outside its frustum");
    CHECK_MESSAGE(has(12.0F) == 0, "[lt-no-range] a light of no range");
    CHECK_MESSAGE(view.directional.size() == 1, "[lt-layers-directional] the directional light of its layer");
    CHECK_MESSAGE(dropped == 0, "[lt-dropped-none] nothing left out within the limits");
    REQUIRE(has(10.0F) == 1);
    const auto kept = std::find_if(view.points.begin(), view.points.end(), [](const R::ViewPointLight& p) { return Near(p.position.z, 10.0F); });
    CHECK_MESSAGE((Near(kept->inverseSquareRange, 1.0F) && view.directional.size() == 1 && Near(view.directional[0].towardLight, {0.0F, 0.0F, -1.0F})),
                  "[lt-view-values] 1 / range^2; towards the light, against its forward");
}

TEST_CASE("pipeline3d: Queue3d's pass starts with its camera's part of the lighting and no lights") {
    R::ExtractedCamera camera = Camera3d();
    camera.exposure = 0.5F;
    camera.tonemapping = R::Tonemapping::Method::Reinhard;
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, {}, {});
    REQUIRE(pass.has_value());
    CHECK_MESSAGE((Near(pass->lighting.cameraPosition, {1.0F, 0.0F, -2.0F}) && pass->lighting.exposure == 0.5F &&
                   pass->lighting.tonemapping == GYO_TONEMAP_REINHARD && pass->lighting.points.empty() && pass->lighting.directional.empty()),
                  "[lt-queue-camera] the camera's position, exposure and curve; no light");
}

TEST_CASE("pipeline3d: a view's lights in order; point lights before spot lights; each by entity; the ones past the limits counted") {
    const R::ExtractedCamera camera = Camera3d();
    R::ExtractedLights lights;
    lights.lights.push_back(Spot(1, {1.0F, 0.0F, 5.0F}));
    lights.lights.push_back(Point(30, {1.0F, 0.0F, 5.0F}));
    lights.lights.push_back(Point(20, {1.0F, 0.0F, 6.0F}));
    std::uint64_t dropped = 0;
    R::ViewLighting view = R::LightsFor(camera, lights, dropped, {});
    REQUIRE(view.points.size() == 3);
    CHECK_MESSAGE((Near(view.points[0].position.z, 6.0F) && Near(view.points[1].position.z, 5.0F) && view.points[2].spotScale > 0.0F),
                  "[lt-order] the point lights by entity (20, 30), then the spot light");
    lights.lights.clear();
    for (std::uint64_t e = 0; e < Abi::kMaxPointLights + 3; ++e) lights.lights.push_back(Point(1000 - e, {1.0F, 0.0F, 5.0F + 0.01F * e}));
    for (std::uint64_t e = 0; e < Abi::kMaxDirectionalLights + 2; ++e) lights.lights.push_back(Directional(5000 + e));
    dropped = 0;
    view = R::LightsFor(camera, lights, dropped, {});
    CHECK_MESSAGE(view.points.size() == Abi::kMaxPointLights, "[lt-limit-points] at most kMaxPointLights point and spot lights");
    CHECK_MESSAGE(view.directional.size() == Abi::kMaxDirectionalLights, "[lt-limit-directional] at most kMaxDirectionalLights directional lights");
    CHECK_MESSAGE(dropped == 5, "[lt-dropped] the lights left out are counted (3 + 2)");
    // The smallest entities are kept: entity 1000 - e is at z 5 + 0.01 e, so the last kept is the 256th smallest.
    CHECK_MESSAGE(Near(view.points.front().position.z, 5.0F + 0.01F * (Abi::kMaxPointLights + 2)), "[lt-limit-stable] kept by entity, smallest first");
}

TEST_CASE("pipeline3d: a view's lighting has its camera's position; exposure and curve; and its own ambient light over the global one") {
    R::ExtractedCamera camera = Camera3d(9);
    camera.exposure = 0.25F;
    camera.tonemapping = R::Tonemapping::Method::AcesFitted;
    R::ExtractedLights lights;
    lights.globalAmbient = {1.0F, 2.0F, 3.0F};
    std::uint64_t dropped = 0;
    R::ViewLighting view = R::LightsFor(camera, lights, dropped, {});
    CHECK_MESSAGE(Near(view.cameraPosition, {1.0F, 0.0F, -2.0F}), "[lt-camera-position] where the camera is");
    CHECK_MESSAGE((view.exposure == 0.25F && view.tonemapping == GYO_TONEMAP_ACES_FITTED), "[lt-camera-exposure-curve] its exposure and its curve");
    CHECK_MESSAGE(Near(view.ambient, {1.0F, 2.0F, 3.0F}), "[lt-ambient-global] the global ambient light");
    lights.cameras.push_back(R::CameraAmbient{8, {7.0F, 7.0F, 7.0F}});
    lights.cameras.push_back(R::CameraAmbient{9, {4.0F, 5.0F, 6.0F}});
    view = R::LightsFor(camera, lights, dropped, {});
    CHECK_MESSAGE(Near(view.ambient, {4.0F, 5.0F, 6.0F}), "[lt-ambient-own] its own AmbientLight, not another camera's");
}

TEST_CASE("render: StandardMaterial's defaults are Bevy's; StandardMaterialOf makes its lit material") {
    const R::StandardMaterial defaults;
    CHECK_MESSAGE((defaults.perceptualRoughness == 0.5F && defaults.metallic == 0.0F && defaults.reflectance == 0.5F && !defaults.unlit &&
                   defaults.cull == R::CullMode::Back && defaults.baseColor[0] == 1.0F && defaults.emissiveExposureWeight == 0.0F),
                  "[sm-defaults] roughness 0.5, metallic 0, reflectance 0.5, culled back faces, white, lit");
    R::StandardMaterial material;
    material.baseColor = {0.1F, 0.2F, 0.3F, 0.4F};
    material.emissive = {2.0F, 3.0F, 4.0F};
    material.emissiveExposureWeight = 0.5F;
    material.perceptualRoughness = 0.6F;
    material.metallic = 0.7F;
    material.reflectance = 0.8F;
    const auto image = std::make_shared<const GYO::Engine::Image::ImageData>(1, 1, GYO::Engine::Image::ColorSpace::Srgb, std::vector<std::uint8_t>(4, 9));
    material.normalMapTexture = image;
    material.flipNormalMapY = true;
    material.cull = R::CullMode::None;
    material.blend = R::BlendMode::Alpha;
    const R::Material3d made = R::StandardMaterialOf(material);
    CHECK_MESSAGE((std::get<R::MaterialShader>(made.shader).variants == std::vector<R::NamedShaderVariant>{{R::FragmentKey(R::ColourSpace::Encoded), "standard.frag"}, {R::FragmentKey(R::ColourSpace::Encoded, true), "standard_dither.frag"}, {R::FragmentKey(R::ColourSpace::Linear), "standard_linear.frag"}, {R::FragmentKey(R::ColourSpace::Linear, true), "standard_linear_dither.frag"}}), "[sm-shaders] the lit pair, each with its dithered variant (F2)");
    REQUIRE(made.textures.size() == 4);
    CHECK_MESSAGE((made.textures[0].format == R::TextureFormat::Rgba8UnormSrgb && made.textures[1].format == R::TextureFormat::Rgba8UnormSrgb),
                  "[sm-formats-colour] the base colour and emissive pictures sampled decoded");
    CHECK_MESSAGE((made.textures[2].format == R::TextureFormat::Rgba8Unorm && made.textures[3].format == R::TextureFormat::Rgba8Unorm),
                  "[sm-formats-data] the ORM picture and the normal map as stored");
    CHECK_MESSAGE((std::holds_alternative<std::monostate>(made.textures[0].image) &&
                   std::get<std::shared_ptr<const GYO::Engine::Image::ImageData>>(made.textures[3].image) == image),
                  "[sm-textures] base, emissive, ORM, normal map in that order (none: white)");
    const Abi::StandardMaterialParameters p = ParametersOf(made);
    CHECK_MESSAGE((p.baseColor[0] == 0.1F && p.baseColor[3] == 0.4F), "[sm-base-colour] the base colour's lane");
    CHECK_MESSAGE((p.emissive[0] == 2.0F && p.emissive[2] == 4.0F && p.emissive[3] == 0.5F), "[sm-emissive] the emissive light and its weight");
    CHECK_MESSAGE((p.surface[0] == 0.6F && p.surface[1] == 0.7F && p.surface[2] == 0.8F), "[sm-surface] roughness, metallic, reflectance");
    CHECK_MESSAGE((p.flags[0] == 1.0F && p.flags[1] == 1.0F && p.flags[2] == 1.0F), "[sm-flags] a normal map, flipped; no culling: both faces lit");
    CHECK_MESSAGE((made.blend == R::BlendMode::Alpha && made.cull == R::CullMode::None), "[sm-state] its blend and cull");
    const Abi::StandardMaterialParameters none = ParametersOf(R::StandardMaterialOf(R::StandardMaterial{}));
    CHECK_MESSAGE((none.flags[0] == 0.0F && none.flags[1] == 0.0F && none.flags[2] == 0.0F), "[sm-flags-none] no normal map: the white texture is not a normal");
}

TEST_CASE("render: StandardMaterialOf with unlit: the unlit pair; the base colour picture alone; the same parameters") {
    R::StandardMaterial material;
    material.unlit = true;
    material.baseColor = {0.5F, 1.0F, 0.25F, 1.0F};
    const R::Material3d made = R::StandardMaterialOf(material);
    CHECK_MESSAGE((std::get<R::MaterialShader>(made.shader).variants == std::vector<R::NamedShaderVariant>{{R::FragmentKey(R::ColourSpace::Encoded), "standard_unlit.frag"}, {R::FragmentKey(R::ColourSpace::Encoded, true), "standard_unlit_dither.frag"}, {R::FragmentKey(R::ColourSpace::Linear), "standard_unlit_linear.frag"}, {R::FragmentKey(R::ColourSpace::Linear, true), "standard_unlit_linear_dither.frag"}}), "[sm-unlit] the unlit pair, each with its dithered variant (F2)");
    CHECK_MESSAGE((made.textures.size() == 1 && made.textures[0].format == R::TextureFormat::Rgba8UnormSrgb), "[sm-unlit-texture] its base colour picture");
    CHECK_MESSAGE(ParametersOf(made).baseColor[2] == 0.25F, "[sm-unlit-parameters] its base colour");
    CHECK_MESSAGE(R::UnlitMaterial({}).textures[0].format == R::TextureFormat::Rgba8Unorm, "[mt-format-default] B1's unlit material samples as stored");
    CHECK_MESSAGE(R::MaterialTexture{}.format == R::TextureFormat::Rgba8Unorm, "[mt-format-default] a texture's format: as stored by default");
}

TEST_CASE("render: the 3D vertex and lighting ABI") {
    CHECK_MESSAGE((sizeof(R::Vertex3D) == 48 && Abi::kMesh3DTangentOffset == 32 && Abi::kMesh3DNormalOffset == 12 && Abi::kMesh3DUvOffset == 24),
                  "[rd-abi-vertex3d] position, normal, uv, tangent: 48 bytes, the earlier offsets kept");
    CHECK_MESSAGE((Abi::kMesh3DNormalLocation == 7 && Abi::kMesh3DTangentLocation == 8), "[rd-abi-vertex-locations] after the instance's inputs");
    R::ViewLighting view;
    view.cameraPosition = {1.0F, 2.0F, 3.0F};
    view.exposure = 0.5F;
    view.ambient = {4.0F, 5.0F, 6.0F};
    view.tonemapping = GYO_TONEMAP_REINHARD;
    view.directional.push_back(R::ViewDirectionalLight{{0.0F, 1.0F, 0.0F}, {7.0F, 8.0F, 9.0F}, std::nullopt});
    view.points.resize(3);
    const Abi::GpuView g = Abi::ToGpu(view);
    CHECK_MESSAGE((g.cameraPositionExposure[2] == 3.0F && g.cameraPositionExposure[3] == 0.5F && g.ambient[1] == 5.0F), "[rd-abi-lighting-view] camera, exposure, ambient");
    CHECK_MESSAGE((g.counts[0] == 1 && g.counts[1] == 3 && g.counts[2] == GYO_TONEMAP_REINHARD), "[rd-abi-lighting-counts] the counts and the curve");
    CHECK_MESSAGE((g.directional[0].towardLight[1] == 1.0F && g.directional[0].colour[2] == 9.0F), "[rd-abi-lighting-directional] the directional light's lanes");
    R::ViewPointLight point;
    point.position = {1.0F, 2.0F, 3.0F};
    point.inverseSquareRange = 0.25F;
    point.colour = {5.0F, 6.0F, 7.0F};
    point.spotDirection = {0.0F, 0.0F, 1.0F};
    point.spotScale = 3.0F;
    point.spotOffset = -2.0F;
    const Abi::GpuPointLight gp = Abi::ToGpu(point);
    CHECK_MESSAGE((gp.positionInverseSquareRange[3] == 0.25F && gp.colour[1] == 6.0F && gp.spotDirectionScale[2] == 1.0F &&
                   gp.spotDirectionScale[3] == 3.0F && gp.spotOffset[0] == -2.0F),
                  "[rd-abi-lighting-point] the point light's lanes");
}

TEST_CASE("pipeline3d: a mesh's vertices keep its tangents; a normal turns by the inverse-transpose; a tangent's sign with a mirror") {
    Md::Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.normals = {{0, 0, -1}, {0, 0, -1}, {0, 0, -1}};
    mesh.uvs = {{0, 1}, {1, 1}, {0, 0}};
    mesh.tangents = {{1, 0, 0, -1}, {1, 0, 0, -1}, {0, 1, 0, 1}};
    const std::vector<R::Vertex3D> v = R::MeshVertices(mesh);
    CHECK_MESSAGE((v[0].tangent.x == 1.0F && v[0].tangent.w == -1.0F && v[2].tangent.y == 1.0F && v[2].tangent.w == 1.0F),
                  "[p3-mesh-tangents] the tangents as the mesh has them");
    mesh.tangents.clear();
    const std::vector<R::Vertex3D> bare = R::MeshVertices(mesh);
    CHECK_MESSAGE((bare[0].tangent.x == 0.0F && bare[0].tangent.w == 0.0F), "[p3-mesh-tangents-none] none: zero");
    // Stretched twice along y: a normal leaning up leans less, (0, 0.5, -1) (the rotation part would give (0, 2, -1)).
    const M::Matrix4 stretched = M::MakeScale({1.0F, 2.0F, 1.0F});
    const M::Vec3 leaning = M::Normalize(M::Vec3{0.0F, 1.0F, -1.0F});
    CHECK_MESSAGE(Near(R::TransformNormal(stretched, leaning), M::Normalize(M::Vec3{0.0F, 0.5F, -1.0F})), "[p3-normal-inverse-transpose] by the inverse-transpose");
    // Mirrored in x: the normal stays the surface's (the cofactor turned round), the tangent's sign turns.
    const M::Matrix4 mirrored = M::MakeScale({-1.0F, 1.0F, 1.0F});
    CHECK_MESSAGE(Near(R::TransformNormal(mirrored, {0.0F, 0.0F, -1.0F}), {0.0F, 0.0F, -1.0F}), "[p3-normal-mirror] a mirror leaves a normal along z");
    const M::Vec4 t = R::TransformTangent(mirrored, {1.0F, 0.0F, 0.0F, -1.0F});
    CHECK_MESSAGE((Near(t.x, -1.0F) && t.w == 1.0F), "[p3-tangent-mirror] the tangent mirrored, its sign turned");
    const M::Vec4 kept = R::TransformTangent(stretched, {1.0F, 0.0F, 0.0F, -1.0F});
    CHECK_MESSAGE((Near(kept.x, 1.0F) && kept.w == -1.0F), "[p3-tangent-kept] no mirror: the sign as it was");
}

TEST_CASE("pipeline3d: a skinned vertex's normal by its skin matrix's inverse-transpose; its tangent by the matrix") {
    Md::ModelData model;
    model.nodes.resize(1);
    Md::Skin skin;
    skin.joints = {0};
    skin.inverseBindMatrices = {M::Matrix4{}};
    model.skins.push_back(skin);
    Md::Mesh mesh;
    mesh.skin = 0;
    mesh.positions = {{0, 1, 0}};
    mesh.normals = {M::Normalize(M::Vec3{0.0F, 1.0F, -1.0F})};
    mesh.uvs = {{0, 0}};
    mesh.tangents = {{1, 0, 0, -1}};
    mesh.indices = {0, 0, 0};
    mesh.vertexJoints = {{0, 0, 0, 0}};
    mesh.vertexWeights = {{1, 0, 0, 0}};
    const std::vector<M::Matrix4> nodes{M::MakeScale({-1.0F, 2.0F, 1.0F})};
    const std::vector<R::Vertex3D> v = R::SkinVertices(model, mesh, nodes);
    REQUIRE(v.size() == 1);
    CHECK_MESSAGE(Near(v[0].position, {0.0F, 2.0F, 0.0F}), "[p3-skin-position] the position by the skin matrix");
    CHECK_MESSAGE(Near(v[0].normal, R::TransformNormal(nodes[0], mesh.normals[0])), "[p3-skin-normal-scale] the normal by the inverse-transpose");
    CHECK_MESSAGE((Near(v[0].tangent.x, -1.0F) && v[0].tangent.w == 1.0F), "[p3-skin-tangent] the tangent turned, its sign with the mirror");
}
