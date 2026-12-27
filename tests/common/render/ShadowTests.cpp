// The directional lights' shadows as data (C declaration section 2; Design Invariants RD-21, RD-4, RD-2): the
// components' defaults, CascadeShadowConfigOf, the shadow ABI and the view's textures, the array targets, the cascades
// (CascadesFor), what casts into a cascade, the shadow passes and the layers of a camera's lights. No World, no
// backend. Tags "[sh-...]", "[rd-abi-...]" and "[rt-array-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <variant>
#include <vector>

#include "AssertTestSupport.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/Shadows.hpp"
#include "engine/transform/Transform.hpp"

namespace C = GYO::Engine::Camera;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

bool Near(const float a, const float b, const float epsilon = 1e-3F) { return std::fabs(a - b) <= epsilon * std::fmax(1.0F, std::fabs(b)); }

// A 3D camera at position looking along +Z on a 100 x 100 target; perspective, or orthographic.
R::ExtractedCamera Camera3d(const M::Vec3 position, const bool orthographic = false, const std::uint64_t entity = 9) {
    const C::TargetSize size{{100, 100}, 1.0F};
    R::ExtractedCamera camera;
    camera.entity = entity;
    C::Projection projection{C::PerspectiveProjection{}};
    if (orthographic) {
        C::OrthographicProjection ortho;
        ortho.nearClip = 0.0F;
        ortho.farClip = 200.0F;
        projection = C::Projection{ortho};
    }
    camera.computed = C::Compute(C::Camera{}, projection, &size);
    camera.view = C::ViewOf(camera.computed, T::GlobalTransform{M::MakeTranslation(position)});
    camera.is3d = true;
    return camera;
}

// A directional light shining straight down (its +Z along world -Y, its right world +X), its shadow on.
R::ExtractedLight Sun(const std::uint64_t entity = 4, const bool shadows = true) {
    R::DirectionalLight light;
    light.shadowMapsEnabled = shadows;
    return R::ExtractLight(entity, M::MakeRotationX(std::numbers::pi_v<float> / 2.0F), light, 1);
}

// A directional light's cascades for a camera (its space and its shadow's config).
std::vector<R::ShadowCascade> CascadesOf(const R::ExtractedCamera& camera, const R::ExtractedLight& light,
                                         const std::uint32_t mapSize = R::DirectionalLightShadowMap{}.size) {
    const auto* shadow = std::get_if<R::ExtractedDirectionalShadow>(&light.shadow);
    REQUIRE(shadow != nullptr);
    return R::CascadesFor(camera, R::LightFromWorld(light), shadow->cascades, mapSize);
}

// The view-space corners of a camera's frustum slice from near to far (as CascadesFor takes them), in world space.
std::array<M::Vec3, 8> SliceCorners(const R::ExtractedCamera& camera, const float nearBound, const float farBound) {
    const M::Matrix4 viewFromClip = *M::Inverse(camera.computed.clipFromView);
    const M::Matrix4 worldFromView = *M::Inverse(camera.view.viewFromWorld);
    std::array<M::Vec3, 8> out{};
    std::size_t k = 0;
    for (const float z : {nearBound, farBound}) {
        const M::Vec4 clip = M::Multiply(camera.computed.clipFromView, M::Vec4{0.0F, 0.0F, z, 1.0F});
        for (const auto& [x, y] : std::array<std::array<float, 2>, 4>{{{1, -1}, {1, 1}, {-1, 1}, {-1, -1}}}) {
            const M::Vec4 p = M::Multiply(viewFromClip, M::Vec4{x, y, clip.z / clip.w, 1.0F});
            out[k++] = M::TransformPoint(worldFromView, M::Vec3{p.x / p.w, p.y / p.w, p.z / p.w});
        }
    }
    return out;
}

bool Inside(const M::Aabb& box, const M::Vec3 p, const float slack = 1e-2F) {
    return p.x >= box.minimum.x - slack && p.x <= box.maximum.x + slack && p.y >= box.minimum.y - slack && p.y <= box.maximum.y + slack &&
           p.z >= box.minimum.z - slack && p.z <= box.maximum.z + slack;
}

R::Extracted3dItem Item(const std::uint64_t entity, const M::Vec3 at, const std::uint32_t mesh = 7) {
    R::Extracted3dItem item;
    item.entity = entity;
    item.world = M::MakeTranslation(at);
    item.mesh = R::MeshId{mesh};
    item.indexCount = 3;
    item.worldBounds = M::Aabb{at - M::Vec3{0.5F, 0.5F, 0.5F}, at + M::Vec3{0.5F, 0.5F, 0.5F}};
    return item;
}

} // namespace

TEST_CASE("render: the shadows' defaults are Bevy's") {
    const R::DirectionalLight light;
    CHECK_MESSAGE((!light.shadowMapsEnabled && light.shadowDepthBias == 0.02F && light.shadowNormalBias == 1.8F),
                  "[sh-defaults] no shadow; depth bias 0.02, normal bias 1.8 (directional_light.rs:150-168)");
    CHECK_MESSAGE(R::DirectionalLightShadowMap{}.size == 2048, "[sh-defaults-map] 2048 texels");
    CHECK_MESSAGE(R::ShadowFilteringMethod{}.method == R::ShadowFilteringMethod::Method::Gaussian, "[sh-defaults-filter] Gaussian");
    CHECK_MESSAGE((R::ShadowMapSizeOf(2048) == 2048 && R::ShadowMapSizeOf(1000) == 1024 && R::ShadowMapSizeOf(0) == 1),
                  "[sh-map-size] up to the next power of two");
}

TEST_CASE("render: CascadeShadowConfigOf cuts Bevy's exponential bounds; its builder's errors are Programmer Errors") {
    const R::CascadeShadowConfig config = R::CascadeShadowConfigOf(R::CascadeShadowConfigBuilder{});
    const std::vector<float>& bounds = config.Bounds();
    REQUIRE_MESSAGE(bounds.size() == 4, "[sh-config-count] four cascades by default");
    CHECK_MESSAGE((Near(bounds[0], 10.0F) && Near(bounds[1], 24.66F) && Near(bounds[2], 60.82F) && Near(bounds[3], 150.0F)),
                  "[sh-config-bounds] 10 * 15^(i / 3)");
    CHECK_MESSAGE((config.OverlapProportion() == 0.2F && config.MinimumDistance() == 0.1F), "[sh-config-overlap] overlap 0.2 from 0.1");
    const R::CascadeShadowConfig byDefault;
    CHECK_MESSAGE((byDefault.Bounds() == bounds && byDefault.OverlapProportion() == config.OverlapProportion() &&
                   byDefault.MinimumDistance() == config.MinimumDistance()),
                  "[sh-config-default] CascadeShadowConfig{} is the default builder's (Bevy's Default)");
    R::CascadeShadowConfigBuilder one;
    one.numCascades = 1;
    const R::CascadeShadowConfig single = R::CascadeShadowConfigOf(one);
    CHECK_MESSAGE((single.Bounds().size() == 1 && single.Bounds()[0] == 150.0F), "[sh-config-one] one cascade ends at the maximum distance");
    R::CascadeShadowConfigBuilder bad;
    bad.numCascades = 0;
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfigOf(bad)));
    bad = {};
    bad.firstCascadeFarBound = 0.05F;
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfigOf(bad)));
    bad = {};
    bad.maximumDistance = 0.1F;
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfigOf(bad)));
    bad = {};
    bad.overlapProportion = 1.0F;
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfigOf(bad)));
    // The config's own: made one way, its errors Programmer Errors (the shader picks a cascade by growing bounds).
    const R::CascadeShadowConfig fromZero({5.0F, 20.0F}, 0.0F, 0.0F);
    CHECK_MESSAGE((fromZero.Bounds() == std::vector<float>{5.0F, 20.0F} && fromZero.MinimumDistance() == 0.0F), "[sh-config-made] its bounds from 0");
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfig({}, 0.2F, 0.1F)));
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfig({10.0F, 5.0F}, 0.2F, 0.1F)));
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfig({10.0F, 10.0F}, 0.2F, 0.1F)));
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfig({10.0F}, 0.2F, 10.0F)));
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfig({10.0F}, 0.2F, -1.0F)));
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfig({10.0F}, 1.0F, 0.1F)));
    GYO_CHECK_ASSERTS(static_cast<void>(R::CascadeShadowConfig({10.0F}, -0.1F, 0.1F)));
}

TEST_CASE("render: the shadows' ABI: the instance's flags; a light's cascades; the view's textures a shader reads") {
    CHECK_MESSAGE((sizeof(R::Instance3D) == 76 && Abi::kMesh3DFlagsOffset == 68 && Abi::kMesh3DFlagsLocation == 9 && Abi::kMesh3DColorOffset == 64 &&
                   Abi::kMesh3DVisibilityRangeOffset == 72 && Abi::kMesh3DVisibilityRangeLocation == 10),
                  "[rd-abi-instance] world, colour, flags, visibility range (F2): 76 bytes, the earlier offsets kept, flags at location 9, the range at 10");
    R::ViewLighting view;
    view.shadowFiltering = GYO_SHADOW_FILTER_HARDWARE_2X2;
    view.viewDepth = {0.0F, 0.0F, 1.0F, 5.0F};
    R::ViewDirectionalLight d;
    d.towardLight = {0.0F, 1.0F, 0.0F};
    R::ViewDirectionalShadow shadow;
    shadow.cascades = {R::ViewCascade{M::MakeTranslation({1.0F, 2.0F, 3.0F}), 0.5F, 10.0F}, R::ViewCascade{M::Matrix4{}, 1.0F, 20.0F}};
    shadow.firstLayer = 4;
    shadow.biases = R::ViewShadowBiases{0.02F, 2.0F};
    shadow.overlapProportion = 0.2F;
    d.shadow = shadow;
    view.directional.push_back(d);
    view.directional.push_back(R::ViewDirectionalLight{{0.0F, 0.0F, 1.0F}, {1.0F, 1.0F, 1.0F}, std::nullopt});
    const Abi::GpuView g = Abi::ToGpu(view);
    CHECK_MESSAGE((g.counts[3] == GYO_SHADOW_FILTER_HARDWARE_2X2 && g.viewDepth[2] == 1.0F && g.viewDepth[3] == 5.0F),
                  "[rd-abi-shadow-view] the filtering method and the view depth row");
    CHECK_MESSAGE((g.directional[0].shadow[0] == 4 && g.directional[0].shadow[1] == 2 && g.directional[0].shadowBiases[0] == 0.02F &&
                   g.directional[0].shadowBiases[1] == 2.0F && g.directional[0].shadowBiases[2] == 0.2F),
                  "[rd-abi-shadow-light] first layer, cascades, biases");
    CHECK_MESSAGE((g.directional[0].cascades[0].clipFromWorld[13] == 2.0F && g.directional[0].cascades[0].texelSizeFarBound[0] == 0.5F &&
                   g.directional[0].cascades[1].texelSizeFarBound[1] == 20.0F),
                  "[rd-abi-shadow-cascade] each cascade's matrix (its columns), texel and far bound");
    CHECK_MESSAGE(g.directional[1].shadow[1] == 0, "[rd-abi-shadow-none] no shadow: no cascades");

    R::ShaderResourceCounts lit{};
    lit.uniformBuffers = 1;
    lit.storageBuffers = 2;
    lit.samplers = 4;
    CHECK_MESSAGE(Abi::MaterialMisfit(lit, 4, 64, false) == nullptr, "[rd-abi-view-none] its textures alone");
    lit.viewTextures = Abi::ViewTextureBit(Abi::kViewShadowsTexture);
    lit.samplers = 5;
    CHECK_MESSAGE(Abi::MaterialMisfit(lit, 4, 64, false) == nullptr, "[rd-abi-view-shadows] its textures and the shadows it reads");
    lit.viewTextures = Abi::kAllViewTextures;
    lit.samplers = 10;
    CHECK_MESSAGE(Abi::MaterialMisfit(lit, 4, 64, false) == nullptr, "[rd-abi-view-all] its textures and all the view's");
    lit.samplers = 9;
    CHECK_MESSAGE(Abi::MaterialMisfit(lit, 4, 64, false) != nullptr, "[rd-abi-view-count] a sampler fewer than its textures and the view's it reads");
    lit.viewTextures = Abi::ViewTextureBit(Abi::kViewTextures);
    lit.samplers = 5;
    CHECK_MESSAGE(Abi::MaterialMisfit(lit, 4, 64, false) != nullptr, "[rd-abi-view-unknown] a view texture past the ABI's");
    lit.viewTextures = Abi::ViewTextureBit(Abi::kViewAmbientOcclusionTexture);
    lit.storageBuffers = 0;
    CHECK_MESSAGE(Abi::MaterialMisfit(lit, 4, 64, false) == nullptr, "[rd-abi-view-without-lights] the occlusion alone, unlit");
    R::ShaderResourceCounts fullscreen{};
    fullscreen.samplers = 1;
    fullscreen.viewTextures = Abi::ViewTextureBit(Abi::kViewShadowsTexture);
    CHECK_MESSAGE(Abi::FullscreenMisfit(fullscreen, 1, 0) != nullptr, "[rd-abi-fullscreen-view] a full-screen pass reads no view texture");
}

TEST_CASE("render: an array target is a Depth target of 1 to kMaxTargetLayers layers") {
    R::RenderTextures textures;
    R::RenderTargetDesc desc;
    desc.size = R::TargetSize{8, 8};
    desc.format = R::RenderTargetFormat::Depth;
    desc.shape = R::TargetShape::Array;
    desc.layers = R::kMaxTargetLayers;
    const R::TextureId made = textures.CreateTarget(desc);
    CHECK_MESSAGE((textures.FindTarget(made) != nullptr && textures.FindTarget(made)->layers == R::kMaxTargetLayers), "[rt-array-made] an array of 256 layers");
    desc.layers = 0;
    GYO_CHECK_ASSERTS(static_cast<void>(textures.CreateTarget(desc)));
    desc.layers = R::kMaxTargetLayers + 1;
    GYO_CHECK_ASSERTS(static_cast<void>(textures.CreateTarget(desc)));
    desc.layers = 2;
    desc.format = R::RenderTargetFormat::Rgba8Unorm;
    GYO_CHECK_ASSERTS(static_cast<void>(textures.CreateTarget(desc)));
    desc.shape = R::TargetShape::Plane;
    GYO_CHECK_ASSERTS(static_cast<void>(textures.CreateTarget(desc)));
}

TEST_CASE("pipeline3d: a cascade's view in the world: the light's axes at its box's centre and near face") {
    const R::ExtractedLight sun = Sun();
    const M::Matrix4 lightFromWorld = R::LightFromWorld(sun);
    for (const R::ShadowCascade& cascade : CascadesOf(Camera3d({1.0F, 2.0F, -3.0F}), sun)) {
        const M::Vec3 origin = M::TransformPoint(lightFromWorld, M::TransformPoint(cascade.worldFromCascade, M::Vec3{}));
        const M::Vec3 centre = (cascade.box.minimum + cascade.box.maximum) * 0.5F;
        const M::Vec3 forward = M::TransformVector(lightFromWorld, M::TransformVector(cascade.worldFromCascade, M::Vec3{0.0F, 0.0F, 1.0F}));
        CHECK_MESSAGE((std::abs(origin.x - centre.x) < 1e-3F && std::abs(origin.y - centre.y) < 1e-3F && std::abs(origin.z - cascade.box.minimum.z) < 1e-3F),
                      "[sh-cascade-world] its origin the box's centre on its near face (Bevy's world_from_cascade)");
        CHECK_MESSAGE((std::abs(forward.x) < 1e-5F && std::abs(forward.y) < 1e-5F && std::abs(forward.z - 1.0F) < 1e-5F),
                      "[sh-cascade-world] its axes the light's");
    }
}

TEST_CASE("pipeline3d: each cascade's box holds its slice of the camera's frustum; its texel a whole diameter's part") {
    for (const bool orthographic : {false, true}) {
        const R::ExtractedCamera camera = Camera3d({1.0F, 2.0F, -3.0F}, orthographic);
        const R::ExtractedLight sun = Sun();
        const std::vector<R::ShadowCascade> cascades = CascadesOf(camera, sun);
        const M::Matrix4 lightFromWorld = R::LightFromWorld(sun);
        REQUIRE_MESSAGE(cascades.size() == 4, "[sh-cascade-count] one cascade per bound");
        const R::CascadeShadowConfig& config = std::get<R::ExtractedDirectionalShadow>(sun.shadow).cascades;
        const std::vector<float>& configBounds = config.Bounds();
        bool contains = true;
        bool bounds = true;
        bool whole = true;
        bool nearFace = true;
        for (std::size_t i = 0; i < cascades.size(); ++i) {
            const float nearBound = i == 0 ? config.MinimumDistance() : (1.0F - config.OverlapProportion()) * configBounds[i - 1];
            float nearest = 1e9F;
            for (const M::Vec3 corner : SliceCorners(camera, nearBound, configBounds[i])) {
                const M::Vec3 light = M::TransformPoint(lightFromWorld, corner);
                contains = contains && Inside(cascades[i].box, light);
                nearest = std::fmin(nearest, light.z);
            }
            nearFace = nearFace && Near(cascades[i].box.minimum.z, nearest);
            bounds = bounds && cascades[i].view.farBound == configBounds[i];
            const float diameter = cascades[i].view.texelSize * 2048.0F;
            whole = whole && Near(diameter, std::round(diameter), 1e-5F) && Near(cascades[i].box.maximum.x - cascades[i].box.minimum.x, diameter);
        }
        CHECK_MESSAGE(contains, "[sh-cascade-contains] the slice from its near bound ((1 - overlap) of the bound before) to its far bound");
        CHECK_MESSAGE(bounds, "[sh-cascade-far] its far bound is its config's");
        CHECK_MESSAGE(whole, "[sh-cascade-diameter] a whole-number diameter; the texel its 2048th");
        CHECK_MESSAGE(nearFace, "[sh-cascade-near-face] depth 0 at the corner nearest the light");
    }
    // A sun shining along the camera's view: a box's near face is where its slice starts (0.1, then (1 - 0.2) times
    // the bound before: 8, 19.73, 48.66), the camera standing at z -3.
    R::DirectionalLight ahead;
    ahead.shadowMapsEnabled = true;
    const std::vector<R::ShadowCascade> along = CascadesOf(Camera3d({0.0F, 0.0F, -3.0F}), R::ExtractLight(6, M::Matrix4{}, ahead, 1));
    REQUIRE(along.size() == 4);
    CHECK_MESSAGE((Near(along[0].box.minimum.z, -2.9F) && Near(along[1].box.minimum.z, 5.0F) && Near(along[2].box.minimum.z, 16.73F) &&
                   Near(along[3].box.minimum.z, 45.66F)),
                  "[sh-cascade-near-bound] each cascade starts (1 - overlap) of the bound before it");

    // From distance 0 (a builder's minimum distance may be 0): the first slice starts at the camera's own point.
    R::CascadeShadowConfigBuilder fromCamera;
    fromCamera.minimumDistance = 0.0F;
    const R::CascadeShadowConfig zero = R::CascadeShadowConfigOf(fromCamera);
    const R::ExtractedCamera at = Camera3d({1.0F, 2.0F, -3.0F});
    R::DirectionalLight down;
    down.shadowMapsEnabled = true;
    const R::ExtractedLight zeroSun = R::ExtractLight(4, M::MakeRotationX(std::numbers::pi_v<float> / 2.0F), down, 1, &zero);
    const std::vector<R::ShadowCascade> fromZero = CascadesOf(at, zeroSun);
    REQUIRE_MESSAGE(fromZero.size() == 4, "[sh-cascade-minimum-zero] from distance 0 a perspective camera's four cascades are cut");
    CHECK_MESSAGE(Inside(fromZero[0].box, M::TransformPoint(R::LightFromWorld(zeroSun), M::Vec3{1.0F, 2.0F, -3.0F})),
                  "[sh-cascade-minimum-zero-camera] the first holds the camera's own point");
}

TEST_CASE("pipeline3d: a camera's nearClipPlane does not change its cascades") {
    const C::TargetSize size{{100, 100}, 1.0F};
    const M::Vec3 position{3.0F, 2.0F, -4.0F};
    const R::ExtractedCamera plain = Camera3d(position);
    R::ExtractedCamera cut = plain;
    C::PerspectiveProjection projection;
    projection.nearClipPlane = M::MakePlane(M::Vec3{0.0F, 0.0F, 6.0F}, M::Vec3{0.6F, 0.0F, 0.8F});
    cut.computed = C::Compute(C::Camera{}, C::Projection{projection}, &size);
    cut.view = C::ViewOf(cut.computed, T::GlobalTransform{M::MakeTranslation(position)});
    REQUIRE((cut.view.valid && cut.view.clipFromWorld.values != plain.view.clipFromWorld.values));
    const std::vector<R::ShadowCascade> expected = CascadesOf(plain, Sun());
    const std::vector<R::ShadowCascade> found = CascadesOf(cut, Sun());
    REQUIRE((!expected.empty() && found.size() == expected.size()));
    bool same = true;
    for (std::size_t i = 0; i < found.size(); ++i) same = same && found[i].view.clipFromWorld.values == expected[i].view.clipFromWorld.values;
    CHECK_MESSAGE(same, "[sh-cascade-near-plane] each cascade as without the plane");
}

TEST_CASE("pipeline3d: a cascade's box stands on whole texels: moved by one texel with the camera; its clip depth 0 at the near face") {
    const R::ExtractedLight sun = Sun();
    // Off the origin by a part of a texel, so the frustum's own centre is not on a whole texel.
    const R::ShadowCascade a = CascadesOf(Camera3d({0.37F, 0.0F, 0.0F}), sun).front();
    const float texel = a.view.texelSize;
    CHECK_MESSAGE(Near(a.box.minimum.x / texel, std::round(a.box.minimum.x / texel), 1e-4F), "[sh-texel-snap] its corner a whole number of texels");
    const R::ShadowCascade b = CascadesOf(Camera3d({0.37F + texel * 3.0F, 0.0F, 0.0F}), sun).front();
    CHECK_MESSAGE(Near(b.box.minimum.x - a.box.minimum.x, texel * 3.0F, 1e-3F), "[sh-texel-step] three texels with the camera, no less, no more");
    // The near face's centre in the world: depth 0, the box's middle at clip 0.
    const M::Vec3 lightCentre{(a.box.minimum.x + a.box.maximum.x) * 0.5F, (a.box.minimum.y + a.box.maximum.y) * 0.5F, a.box.minimum.z};
    const M::Matrix4 worldFromLight = *M::Inverse(R::LightFromWorld(sun));
    const M::Vec3 world = M::TransformPoint(worldFromLight, lightCentre);
    const M::Vec4 clip = M::Multiply(a.view.clipFromWorld, M::Vec4{world.x, world.y, world.z, 1.0F});
    CHECK_MESSAGE((Near(clip.x, 0.0F) && Near(clip.y, 0.0F) && std::fabs(clip.z) < 1e-4F && clip.w == 1.0F), "[sh-clip-near] depth 0 near the light");
    const M::Vec3 farWorld = M::TransformPoint(worldFromLight, M::Vec3{lightCentre.x, lightCentre.y, a.box.maximum.z});
    CHECK_MESSAGE(Near(M::Multiply(a.view.clipFromWorld, M::Vec4{farWorld.x, farWorld.y, farWorld.z, 1.0F}).z, 1.0F), "[sh-clip-far] 1 at the far face");
    R::DirectionalLight slanted;
    slanted.shadowMapsEnabled = true;
    const R::ExtractedLight other = R::ExtractLight(5, M::MakeRotationY(0.5F), slanted, 1);
    const R::ShadowCascade c = CascadesOf(Camera3d({0.0F, 0.0F, 0.0F}), other).front();
    CHECK_MESSAGE((!Near(R::LightFromWorld(other).values[2], R::LightFromWorld(sun).values[2]) && !Near(c.box.minimum.x, a.box.minimum.x)),
                  "[sh-light-turns] the light's space and the box turn with the light");
}

TEST_CASE("pipeline3d: what casts into a cascade: casters of the light's layers; opaque; meeting the box without its near face") {
    const R::ExtractedCamera camera = Camera3d({0.0F, 0.0F, 0.0F});
    const R::ShadowCascade cascade = CascadesOf(camera, Sun()).front();
    const M::Matrix4 lightFromWorld = R::LightFromWorld(Sun());
    // Whether the item casts into the first cascade: a caster of the light (CastersFor) that reaches it.
    const auto casts = [&](const R::Extracted3dItem& item, const std::uint32_t layers) {
        const R::Extracted3dItem one[] = {item};
        const std::vector<R::ShadowCaster> casters = R::CastersFor(one, layers, lightFromWorld);
        return !casters.empty() && R::Reaches(casters.front(), cascade);
    };
    // In light space the light looks down world -Y: light z is -world y. The first cascade covers the camera's first
    // ten metres along +Z.
    const R::Extracted3dItem ground = Item(1, {0.0F, -1.0F, 5.0F});
    CHECK_MESSAGE(casts(ground, 1), "[sh-casts] a mesh in the box");
    R::Extracted3dItem notCaster = ground;
    notCaster.castsShadows = false;
    CHECK_MESSAGE(!casts(notCaster, 1), "[sh-casts-not-caster] NotShadowCaster");
    R::Extracted3dItem blended = ground;
    blended.blend = R::BlendMode::Alpha;
    CHECK_MESSAGE(!casts(blended, 1), "[sh-casts-blended] a blended mesh casts nothing");
    CHECK_MESSAGE(!casts(ground, 2), "[sh-casts-layers] a light of another layer");
    CHECK_MESSAGE(!casts(Item(2, {500.0F, -1.0F, 5.0F}), 1), "[sh-casts-outside] beside the box");
    CHECK_MESSAGE(casts(Item(3, {0.0F, 400.0F, 5.0F}), 1), "[sh-casts-above] between the light and the box");
    CHECK_MESSAGE(casts(Item(5, {0.0F, -1.0F, -0.5F}), 1), "[sh-casts-behind] behind the camera, in the box: no camera culling");
    R::Extracted3dItem unbounded = Item(4, {500.0F, -1.0F, 5.0F});
    unbounded.worldBounds.reset();
    CHECK_MESSAGE(casts(unbounded, 1), "[sh-casts-unbounded] no Aabb: every cascade");
}

TEST_CASE("pipeline3d: a cascade's pass: its layer; cleared; the cascade's view; casters of one mesh one draw") {
    const R::ShadowCascade cascade = CascadesOf(Camera3d({0.0F, 0.0F, 0.0F}), Sun()).front();
    R::Extracted3dItem notCaster = Item(3, {0.0F, -1.0F, 2.0F});
    notCaster.castsShadows = false;
    const std::vector<R::Extracted3dItem> items{Item(1, {0.0F, -1.0F, 5.0F}), Item(2, {1.0F, -1.0F, 5.0F}), notCaster, Item(4, {0.0F, -1.0F, 3.0F}, 8)};
    const std::vector<R::ExtractedMaterial> materials(1);
    const R::PassDepth pass = R::ShadowPassFor(R::CastersFor(items, 1, R::LightFromWorld(Sun())), materials, cascade, R::TextureId{42}, 3, M::Vec3{});
    CHECK_MESSAGE((pass.target == R::TextureId{42} && pass.layer == 3 && pass.clearDepth && pass.clipFromWorld.values[0] == cascade.view.clipFromWorld.values[0]),
                  "[sh-pass] on its layer, cleared, the cascade's clip from world");
    CHECK_MESSAGE(!pass.clipDepth, "[sh-pass-clamps] a caster between the light and the box is not cut away");
    REQUIRE_MESSAGE(pass.draws.size() == 2, "[sh-pass-draws] one draw per mesh");
    CHECK_MESSAGE((pass.draws[0].instanceCount == 2 && pass.draws[1].instanceCount == 1 && pass.instances.size() == 3),
                  "[sh-pass-instances] the two of mesh 7 instances of one draw; the not caster left out");
}

TEST_CASE("pipeline3d: a camera's shadowed lights take layers in turn; the view gets them; the array follows the need") {
    R::ExtractedLights lights;
    lights.lights = {Sun(4), Sun(5, false), Sun(6)};
    const R::ExtractedCamera camera = Camera3d({0.0F, 0.0F, 0.0F});
    const R::CameraShadows plan = R::PlanShadows(camera, lights);
    REQUIRE_MESSAGE(plan.lights.size() == 2, "[sh-plan-lights] the two lights with shadows");
    CHECK_MESSAGE((plan.lights[0].directional == 0 && plan.lights[0].firstLayer == 0 && plan.lights[1].directional == 2 && plan.lights[1].firstLayer == 4 &&
                   plan.layersNeeded == 8),
                  "[sh-plan-layers] by the view's directional order, four layers each, from 0");
    R::ExtractedCamera flat = camera;
    flat.is3d = false;
    CHECK_MESSAGE(R::PlanShadows(flat, lights).lights.empty(), "[sh-plan-3d] a camera that is not 3D has none");
    CHECK_MESSAGE(plan.cascadesDropped == 0, "[sh-plan-none-dropped] every cascade cut");
    // A projection with no inverse: no cascade is cut; the ones its lights ask for are counted.
    R::ExtractedCamera singular = camera;
    singular.computed.ordinaryClipFromView.values.fill(0.0F);
    const R::CameraShadows none = R::PlanShadows(singular, lights);
    CHECK_MESSAGE((none.lights.empty() && none.cascadesDropped == 8), "[sh-plan-dropped] the two shadowed lights' four cascades each counted");

    std::uint64_t dropped = 0;
    R::ViewLighting lighting = R::LightsFor(camera, lights, dropped, {});
    R::ApplyShadows(lighting, plan, R::TextureId{42});
    REQUIRE(lighting.directional.size() == 3);
    CHECK_MESSAGE((lighting.shadows == R::TextureId{42} && lighting.directional[2].shadow && lighting.directional[2].shadow->firstLayer == 4 &&
                   lighting.directional[2].shadow->cascades.size() == 4 && !lighting.directional[1].shadow),
                  "[sh-apply] the array; each light its layers and cascades, the one without none");
    REQUIRE(lighting.directional[0].shadow.has_value());
    CHECK_MESSAGE((Near(lighting.directional[0].shadow->biases.normal, 1.8F * std::numbers::sqrt2_v<float>) && lighting.directional[0].shadow->biases.depth == 0.02F),
                  "[sh-apply-bias] the normal bias times sqrt 2 (light.rs:867)");

    CHECK_MESSAGE((R::ShadowLayersNeeded(std::vector<R::CameraShadows>{plan, R::CameraShadows{{}, 12}, R::CameraShadows{{}, 3}}) == 12 &&
                   R::ShadowLayersNeeded({}) == 0),
                  "[sh-layers-needed] the most any camera takes; none without cameras");
    const R::RenderTargetDesc desc = R::ShadowArrayDesc(1024, 8);
    CHECK_MESSAGE((desc.shape == R::TargetShape::Array && desc.layers == 8 && desc.format == R::RenderTargetFormat::Depth &&
                   std::get<R::TargetSize>(desc.size) == R::TargetSize{1024, 1024}),
                  "[sh-array-desc] a Depth array of the layers needed, the map's size");
}

TEST_CASE("render: RenderTargetCache gives a frame a target of its description and the same one the next frames; lets it go "
          "kCachedTargetFrames frames after the last that took it") {
    R::RenderTextures textures;
    R::RenderTargetCache cache;
    const R::RenderTargetDesc eight = R::ShadowArrayDesc(1024, 8);
    const R::TextureId first = cache.Take(textures, eight);
    const R::RenderTargetDesc* made = textures.FindTarget(first);
    CHECK_MESSAGE((made != nullptr && *made == eight), "[tc-take-new] a new target of the description");
    const R::TextureId second = cache.Take(textures, eight);
    CHECK_MESSAGE((second != first && textures.FindTarget(second) != nullptr), "[tc-take-taken] taken this frame: another one");
    cache.EndFrame(textures);
    CHECK_MESSAGE((cache.Take(textures, eight) == first && cache.Count() == 2), "[tc-take-reused] the next frame: the first one again, nothing made");
    const R::TextureId twelve = cache.Take(textures, R::ShadowArrayDesc(1024, 12));
    CHECK_MESSAGE((twelve != first && twelve != second && textures.FindTarget(twelve)->layers == 12), "[tc-take-other] another description: another target");
    cache.EndFrame(textures);
    // second was last taken in frame 0, first in frame 1: second goes at the end of frame 2, first at the end of frame 3.
    CHECK_MESSAGE((textures.FindTarget(second) != nullptr && textures.FindTarget(first) != nullptr), "[tc-kept] kept the frames after");
    static_cast<void>(cache.Take(textures, R::ShadowArrayDesc(1024, 12)));
    cache.EndFrame(textures);
    CHECK_MESSAGE((textures.FindTarget(second) == nullptr && textures.FindTarget(first) != nullptr && cache.Count() == 2),
                  "[tc-released] not taken for kCachedTargetFrames frames: let go, the others kept");
    static_cast<void>(cache.Take(textures, R::ShadowArrayDesc(1024, 12)));
    cache.EndFrame(textures);
    CHECK_MESSAGE((textures.FindTarget(first) == nullptr && textures.FindTarget(twelve) != nullptr && cache.Count() == 1),
                  "[tc-released-fewer] the frames take more layers: the old array goes, its memory back");
    for (std::uint32_t frame = 0; frame < R::kCachedTargetFrames; ++frame) cache.EndFrame(textures);
    CHECK_MESSAGE((textures.FindTarget(twelve) == nullptr && cache.Count() == 0), "[tc-released-unused] none taken: all let go");
}

TEST_CASE("pipeline3d: a mesh that receives no shadow is flagged on its instance; a pass reads its shadow array") {
    R::Extracted3dItem item = Item(1, {0.0F, 0.0F, 5.0F});
    item.receivesShadows = false;
    const std::vector<R::Extracted3dItem> items{item, Item(2, {1.0F, 0.0F, 5.0F})};
    const std::vector<R::ExtractedMaterial> materials{R::ExtractedMaterial{}};
    std::optional<R::Pass3D> pass = R::Queue3d(Camera3d({0.0F, 0.0F, 0.0F}), items, materials, {});
    REQUIRE(pass.has_value());
    REQUIRE(pass->instances.size() == 2);
    CHECK_MESSAGE((pass->instances[0].flags == R::kInstanceNotShadowReceiver && pass->instances[1].flags == 0),
                  "[sh-flags] NotShadowReceiver's instance flagged, the other not");
    pass->lighting.shadows = R::TextureId{42};
    const std::vector<R::TextureId> reads = R::ReadsOf(R::RenderPass{*pass});
    CHECK_MESSAGE((!reads.empty() && reads.back() == R::TextureId{42}), "[sh-reads] the shadow array is read (RP-3)");
}

// ---- The point and spot lights' shadows (C declaration section 3; Design Invariants RD-21, RD-4) ----

namespace {

// A world position in a shadow view's normalized device coordinates (x right, y up, z depth 0 to 1); w its clip w.
struct Ndc {
    M::Vec3 at{};
    float w = 0.0F;
};
Ndc NdcOf(const M::Matrix4& clipFromWorld, const M::Vec3 p) {
    const M::Vec4 clip = M::Multiply(clipFromWorld, M::Vec4{p.x, p.y, p.z, 1.0F});
    return Ndc{{clip.x / clip.w, clip.y / clip.w, clip.z / clip.w}, clip.w};
}

R::ExtractedLight PointAt(const std::uint64_t entity, const M::Vec3 at, const bool shadows = true, const float range = 10.0F) {
    R::PointLight light;
    light.shadowMapsEnabled = shadows;
    light.range = range;
    return R::ExtractLight(entity, M::MakeTranslation(at), light, 1);
}

// A spot light at a position shining along +Z (its entity's forward), its cone pi / 4 from its axis.
R::ExtractedLight SpotAt(const std::uint64_t entity, const M::Vec3 at, const bool shadows = true) {
    R::SpotLight light;
    light.shadowMapsEnabled = shadows;
    light.range = 10.0F;
    return R::ExtractLight(entity, M::MakeTranslation(at), light, 1);
}

} // namespace

TEST_CASE("render: the point and spot lights' shadows' defaults are Bevy's; extracted as their kind's") {
    const R::PointLight point;
    CHECK_MESSAGE((!point.shadowMapsEnabled && point.shadowDepthBias == 0.08F && point.shadowNormalBias == 0.6F && point.shadowMapNearZ == 0.1F),
                  "[ps-defaults-point] no shadow; depth bias 0.08, normal bias 0.6, near 0.1 (point_light.rs:150-154)");
    const R::SpotLight spot;
    CHECK_MESSAGE((!spot.shadowMapsEnabled && spot.shadowDepthBias == 0.02F && spot.shadowNormalBias == 1.8F && spot.shadowMapNearZ == 0.1F),
                  "[ps-defaults-spot] no shadow; depth bias 0.02, normal bias 1.8, near 0.1 (spot_light.rs:140-144)");
    CHECK_MESSAGE(R::PointLightShadowMap{}.size == 1024, "[ps-defaults-map] 1024 texels a face");
    const R::ExtractedLight shadowed = PointAt(3, {0.0F, 0.0F, 0.0F});
    const auto* own = std::get_if<R::ExtractedPunctualShadow>(&shadowed.shadow);
    CHECK_MESSAGE((own != nullptr && own->biases.depth == 0.08F && own->biases.normal == 0.6F && own->nearZ == 0.1F),
                  "[ps-extract-point] a shadowed point light's biases and near plane");
    CHECK_MESSAGE(std::holds_alternative<std::monostate>(PointAt(3, {}, false).shadow), "[ps-extract-off] no shadow when not enabled");
    const R::ExtractedLight cone = SpotAt(4, {});
    const auto* spotShadow = std::get_if<R::ExtractedPunctualShadow>(&cone.shadow);
    CHECK_MESSAGE((spotShadow != nullptr && spotShadow->biases.normal == 1.8F && Near(cone.spotOuterAngle, std::numbers::pi_v<float> / 4.0F)),
                  "[ps-extract-spot] a shadowed spot light's biases and its cone's outer angle");
}

TEST_CASE("pipeline3d: a point light's cube faces look along +X, -X, +Y, -Y, +Z, -Z with a cube's axes; depth by distance") {
    const M::Vec3 light{1.0F, 2.0F, 3.0F};
    const std::array<R::ShadowView, 6> faces = R::CubeFaceViews(light, 0.1F, 10.0F);
    // Each face's forward, right and up (Vulkan's and Direct3D's cube table; GYO's world is left-handed as a cube's space).
    const M::Vec3 forward[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    const M::Vec3 right[6] = {{0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}};
    const M::Vec3 up[6] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};
    const M::Vec2 depthOf = R::DepthOfDistance(0.1F, 10.0F);
    bool centred = true;
    bool axes = true;
    bool behind = true;
    bool depth = true;
    bool frusta = true;
    for (std::size_t f = 0; f < 6; ++f) {
        const M::Vec3 ahead = light + forward[f] * 5.0F;
        const Ndc centre = NdcOf(faces[f].clipFromWorld, ahead);
        centred = centred && std::fabs(centre.at.x) < 1e-4F && std::fabs(centre.at.y) < 1e-4F && centre.w > 0.0F;
        const Ndc toRight = NdcOf(faces[f].clipFromWorld, ahead + right[f] * 2.0F);
        const Ndc toUp = NdcOf(faces[f].clipFromWorld, ahead + up[f] * 2.0F);
        axes = axes && Near(toRight.at.x, 0.4F) && std::fabs(toRight.at.y) < 1e-4F && Near(toUp.at.y, 0.4F) && std::fabs(toUp.at.x) < 1e-4F;
        behind = behind && NdcOf(faces[f].clipFromWorld, light - forward[f] * 5.0F).w < 0.0F;
        // At distance m along the axis (anywhere on the face), its depth is depthOf.x + depthOf.y / m.
        for (const float m : {0.5F, 2.0F, 9.0F}) {
            const Ndc at = NdcOf(faces[f].clipFromWorld, light + forward[f] * m + right[f] * (m * 0.5F));
            depth = depth && Near(at.at.z, depthOf.x + depthOf.y / m, 1e-4F);
        }
        const M::Aabb inside{ahead - M::Vec3{0.1F, 0.1F, 0.1F}, ahead + M::Vec3{0.1F, 0.1F, 0.1F}};
        const M::Vec3 back = light - forward[f] * 5.0F;
        const M::Aabb outside{back - M::Vec3{0.1F, 0.1F, 0.1F}, back + M::Vec3{0.1F, 0.1F, 0.1F}};
        frusta = frusta && M::Intersects(faces[f].frustum, inside) && !M::Intersects(faces[f].frustum, outside);
        const M::Vec3 origin = M::TransformPoint(faces[f].worldFromView, M::Vec3{});
        frusta = frusta && Near(origin.x, light.x) && Near(origin.y, light.y) && Near(origin.z, light.z);
    }
    CHECK_MESSAGE(centred, "[ps-cube-forward] each face's axis at its centre, in front");
    CHECK_MESSAGE(axes, "[ps-cube-axes] each face's right and up as a cube samples it (+Z not swapped: a left-handed world)");
    CHECK_MESSAGE(behind, "[ps-cube-behind] behind a face: behind its view");
    CHECK_MESSAGE(depth, "[ps-cube-depth] a face's depth from the distance along its axis: x + y / m");
    CHECK_MESSAGE(frusta, "[ps-cube-frustum] each face's frustum and its view at the light");
    CHECK_MESSAGE((Near(depthOf.x + depthOf.y / 0.1F, 0.0F, 1e-4F) && Near(depthOf.x + depthOf.y / 10.0F, 1.0F, 1e-4F)),
                  "[ps-cube-depth-range] depth 0 at the near plane, 1 at the range");
    GYO_CHECK_ASSERTS(static_cast<void>(R::CubeFaceViews(light, 0.0F, 10.0F)));
    GYO_CHECK_ASSERTS(static_cast<void>(R::CubeFaceViews(light, 10.0F, 10.0F)));
}

TEST_CASE("pipeline3d: a spot light's view: along its direction, spanning its cone") {
    const M::Vec3 light{0.0F, 1.0F, 0.0F};
    const float outer = std::numbers::pi_v<float> / 6.0F;
    const R::ShadowView view = R::SpotShadowView(light, {0.0F, 0.0F, 1.0F}, outer, 0.1F, 10.0F);
    const Ndc centre = NdcOf(view.clipFromWorld, light + M::Vec3{0.0F, 0.0F, 5.0F});
    CHECK_MESSAGE((std::fabs(centre.at.x) < 1e-4F && std::fabs(centre.at.y) < 1e-4F && centre.at.z > 0.0F && centre.at.z < 1.0F),
                  "[ps-spot-forward] its axis at the centre, between the planes");
    const float t = std::tan(outer);
    const Ndc edgeIn = NdcOf(view.clipFromWorld, light + M::Vec3{0.0F, 5.0F * t * 0.98F, 5.0F});
    const Ndc edgeOut = NdcOf(view.clipFromWorld, light + M::Vec3{0.0F, 5.0F * t * 1.02F, 5.0F});
    CHECK_MESSAGE((std::fabs(edgeIn.at.y) < 1.0F && std::fabs(edgeOut.at.y) > 1.0F), "[ps-spot-cone] its cone's edge at the view's edge");
    const R::ShadowView down = R::SpotShadowView(light, {0.0F, -1.0F, 0.0F}, outer, 0.1F, 10.0F);
    const Ndc below = NdcOf(down.clipFromWorld, light + M::Vec3{0.0F, -5.0F, 0.0F});
    CHECK_MESSAGE((M::IsFinite(down.clipFromWorld) && std::fabs(below.at.x) < 1e-4F && std::fabs(below.at.y) < 1e-4F),
                  "[ps-spot-vertical] straight down: still a view (its across axis not along it)");
    const R::ShadowView wide = R::SpotShadowView(light, {0.0F, 0.0F, 1.0F}, std::numbers::pi_v<float>, 0.1F, 10.0F);
    CHECK_MESSAGE(M::IsFinite(wide.clipFromWorld), "[ps-spot-clamp] a cone of pi or more: clamped below pi / 2 (light.rs:680-686)");
}

TEST_CASE("pipeline3d: the frame's point lights take cubes and its spot lights the array after the cascades, by entity; the rest dropped") {
    R::ExtractedLights lights;
    lights.pointShadowMapSize = 512;
    lights.shadowMapSize = 2048;
    R::ExtractedLight tooNear = PointAt(11, {0.0F, 0.0F, 0.0F}, true, 0.05F);
    lights.lights = {PointAt(9, {1.0F, 0.0F, 0.0F}), PointAt(3, {2.0F, 0.0F, 0.0F}), PointAt(5, {3.0F, 0.0F, 0.0F}, false), SpotAt(7, {0.0F, 1.0F, 0.0F}),
                     Sun(4), tooNear};
    const R::ExtractedCamera seeing[] = {Camera3d({0.0F, 0.0F, -5.0F})};
    const R::PunctualShadowPlan plan = R::PlanPunctualShadows(seeing, lights, 8);
    REQUIRE_MESSAGE(plan.lights.size() == 3, "[ps-plan-lights] the shadowed point and spot lights with a near plane below their range");
    CHECK_MESSAGE((plan.lights[0].entity == 3 && plan.lights[1].entity == 9 && plan.lights[2].entity == 7 && plan.cubes == 2 && plan.spotLayers == 1 &&
                   plan.dropped == 0),
                  "[ps-plan-order] point lights by entity, then spot lights by entity");
    CHECK_MESSAGE((plan.lights[0].views.size() == 6 && plan.lights[0].layers == std::vector<std::uint32_t>{0, 1, 2, 3, 4, 5} &&
                   plan.lights[1].layers == std::vector<std::uint32_t>{6, 7, 8, 9, 10, 11}),
                  "[ps-plan-cube-layers] cube i's faces on layers 6i to 6i + 5");
    CHECK_MESSAGE((plan.lights[2].views.size() == 1 && plan.lights[2].layers == std::vector<std::uint32_t>{8} && plan.lights[2].kind == R::LightKind::Spot),
                  "[ps-plan-spot-layer] a spot light's one view on the array's layer after the cascades");
    CHECK_MESSAGE((plan.lights[0].position.x == 2.0F && plan.lights[0].range == 10.0F && plan.lights[0].renderLayers == 1),
                  "[ps-plan-cull] each light's position, range and layers (what its casters are culled by)");
    const std::array<R::ShadowView, 6> faces = R::CubeFaceViews({2.0F, 0.0F, 0.0F}, 0.1F, 10.0F);
    bool views = true;
    for (std::size_t f = 0; f < 6; ++f) views = views && plan.lights[0].views[f].clipFromWorld.values == faces[f].clipFromWorld.values;
    const R::ShadowView spotView = R::SpotShadowView({0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, std::numbers::pi_v<float> / 4.0F, 0.1F, 10.0F);
    CHECK_MESSAGE((views && plan.lights[2].views[0].clipFromWorld.values == spotView.clipFromWorld.values),
                  "[ps-plan-views] the faces from its near plane to its range; the spot light's view of its cone, to its range");
    REQUIRE(plan.shadows.size() == 3);
    CHECK_MESSAGE((plan.shadows[0].entity == 3 && plan.shadows[1].entity == 7 && plan.shadows[2].entity == 9), "[ps-plan-shadows-sorted] by entity");
    const auto* cube = std::get_if<R::ViewCubeShadow>(&plan.shadows[2].shadow);
    REQUIRE(cube != nullptr);
    const M::Vec2 depthOf = R::DepthOfDistance(0.1F, 10.0F);
    CHECK_MESSAGE((cube->cube == 1 && cube->biases.depth == 0.08F && Near(cube->biases.normal, 0.6F * 2.0F / 512.0F * std::numbers::sqrt2_v<float>) &&
                   cube->depthOfDistance.x == depthOf.x && cube->depthOfDistance.y == depthOf.y),
                  "[ps-plan-cube-bias] its cube; normal bias in texels of a face of the point map one metre away, times sqrt 2 (light.rs:569-571)");
    const auto* spot = std::get_if<R::ViewSpotShadow>(&plan.shadows[1].shadow);
    REQUIRE(spot != nullptr);
    CHECK_MESSAGE((spot->layer == 8 && spot->biases.depth == 0.02F &&
                   Near(spot->biases.normal, 1.8F * 2.0F * std::tan(std::numbers::pi_v<float> / 4.0F) / 2048.0F * std::numbers::sqrt2_v<float>) &&
                   spot->clipFromWorld.values == plan.lights[2].views[0].clipFromWorld.values),
                  "[ps-plan-spot-bias] its layer; normal bias in texels of the array one metre away, times sqrt 2 (light.rs:708-710); its view's clip");

    R::ExtractedLights many;
    for (std::uint64_t e = 0; e < R::kMaxPointLightShadows + 1; ++e) many.lights.push_back(PointAt(100 - e, {0.0F, 0.0F, 0.0F}));
    many.lights.push_back(SpotAt(200, {}));
    many.lights.push_back(SpotAt(201, {}));
    const R::PunctualShadowPlan full = R::PlanPunctualShadows(seeing, many, R::kMaxTargetLayers - 1);
    CHECK_MESSAGE((R::kMaxPointLightShadows == 42 && full.cubes == 42 && full.spotLayers == 1 && full.dropped == 2 &&
                   full.lights.front().entity == 100 - R::kMaxPointLightShadows && full.lights.back().entity == 200),
                  "[ps-plan-room] 42 cubes, the array's layers left: the rest (the greatest entities) dropped and counted");
    CHECK_MESSAGE(R::PlanPunctualShadows(seeing, many, R::kMaxTargetLayers).spotLayers == 0, "[ps-plan-room-full] no layer left: no spot light's shadow");
    const R::RenderTargetDesc desc = R::PointShadowsDesc(512, 2);
    CHECK_MESSAGE((desc.shape == R::TargetShape::CubeArray && desc.layers == 12 && desc.format == R::RenderTargetFormat::Depth &&
                   std::get<R::TargetSize>(desc.size) == R::TargetSize{512, 512}),
                  "[ps-cubes-desc] a Depth cube array of six layers a cube, the point map's size");
}

TEST_CASE("pipeline3d: the frame draws shadows only for the point and spot lights a camera holds; one camera picks their level of detail") {
    R::ExtractedLights lights;
    R::ExtractedLight otherLayer = PointAt(4, {0.0F, 0.0F, 5.0F});
    otherLayer.layers = 2;
    lights.lights = {PointAt(3, {0.0F, 0.0F, -40.0F}), otherLayer, PointAt(5, {0.0F, 0.0F, 5.0F}), SpotAt(6, {0.0F, 0.0F, -40.0F})};
    const R::ExtractedCamera seeing[] = {Camera3d({0.0F, 0.0F, -5.0F})};
    const R::PunctualShadowPlan plan = R::PlanPunctualShadows(seeing, lights, 0);
    REQUIRE(plan.lights.size() == 1);
    CHECK_MESSAGE((plan.lights[0].entity == 5 && plan.cubes == 1 && plan.spotLayers == 0 && plan.dropped == 0),
                  "[ps-plan-seen] the lights a camera holds: behind every camera or on no camera's layer, no shadow and not counted");
    R::ExtractedCamera flat = Camera3d({0.0F, 0.0F, -5.0F});
    flat.is3d = false;
    const R::ExtractedCamera notValid[] = {flat};
    CHECK_MESSAGE(R::PlanPunctualShadows(notValid, lights, 0).lights.empty(), "[ps-plan-no-camera] no valid 3D camera: no shadow");

    const auto at = [](const M::Vec3 a, const M::Vec3 b) { return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z); };
    R::ExtractedCamera offscreen = Camera3d({0.0F, 0.0F, -5.0F}, false, 1);
    offscreen.target = R::TextureId{77};
    const R::ExtractedCamera three[] = {offscreen, Camera3d({1.0F, 0.0F, -5.0F}, false, 8), Camera3d({2.0F, 0.0F, -5.0F}, false, 7)};
    CHECK_MESSAGE(at(R::PlanPunctualShadows(three, lights, 0).lodPosition, {2.0F, 0.0F, -5.0F}),
                  "[ps-plan-lod-main] the level of detail by the camera on the main target with the least entity (bevy_light/src/lib.rs:751-800)");
    R::ExtractedCamera offscreen2 = Camera3d({3.0F, 0.0F, -5.0F}, false, 2);
    offscreen2.target = R::TextureId{78};
    const R::ExtractedCamera noMain[] = {offscreen2, offscreen};
    CHECK_MESSAGE(at(R::PlanPunctualShadows(noMain, lights, 0).lodPosition, {0.0F, 0.0F, -5.0F}), "[ps-plan-lod-any] none on the main target: the least entity");
}

TEST_CASE("render: a spot light's outer angle is clamped below pi / 2 for its light and its shadow; its shadow view turns smoothly") {
    R::SpotLight wide;
    wide.outerAngle = 3.0F;
    const R::ExtractedLight light = R::ExtractLight(1, M::Matrix4{}, wide, 1);
    const float outer = std::numbers::pi_v<float> / 2.0F - 1.0e-4F;
    CHECK_MESSAGE((light.spotOuterAngle == outer && Near(light.spotOffset, -std::cos(outer) * light.spotScale)),
                  "[ps-spot-clamp-light] the cone it lights is the one its shadow covers (light.rs:674-686)");
    const auto towards = [](const float y) { return M::Vec3{0.0F, y, std::sqrt(1.0F - y * y)}; };
    const R::ShadowView below = R::SpotShadowView({}, towards(0.9895F), 0.5F, 0.1F, 10.0F);
    const R::ShadowView above = R::SpotShadowView({}, towards(0.9905F), 0.5F, 0.1F, 10.0F);
    float apart = 0.0F;
    for (std::size_t i = 0; i < 16; ++i) apart = std::fmax(apart, std::fabs(below.clipFromWorld.values[i] - above.clipFromWorld.values[i]));
    CHECK_MESSAGE(apart < 0.05F, "[ps-spot-basis-smooth] a direction turned a little: its view turned a little (Bevy's orthonormalize, spot_light.rs:193-199)");
}

TEST_CASE("pipeline3d: a view's point and spot lights hold their shadows; the view samples the textures they need") {
    R::ExtractedLights lights;
    lights.lights = {PointAt(3, {0.0F, 0.0F, 5.0F}), PointAt(5, {1.0F, 0.0F, 5.0F}, false), SpotAt(7, {0.0F, 1.0F, 5.0F})};
    const R::ExtractedCamera camera = Camera3d({0.0F, 0.0F, 0.0F});
    const R::ExtractedCamera cameras[] = {camera};
    const R::PunctualShadowPlan plan = R::PlanPunctualShadows(cameras, lights, 0);
    std::uint64_t dropped = 0;
    R::ViewLighting lighting = R::LightsFor(camera, lights, dropped, plan.shadows);
    REQUIRE(lighting.points.size() == 3);
    // LightsFor's order: point lights by entity (3, 5), then the spot light.
    const auto* cube = std::get_if<R::ViewCubeShadow>(&lighting.points[0].shadow);
    const auto* spot = std::get_if<R::ViewSpotShadow>(&lighting.points[2].shadow);
    CHECK_MESSAGE((cube != nullptr && cube->cube == 0 && std::holds_alternative<std::monostate>(lighting.points[1].shadow) && spot != nullptr &&
                   spot->layer == 0),
                  "[ps-lights-for] the shadowed lights their shadows by entity, the other none");
    CHECK_MESSAGE(std::holds_alternative<std::monostate>(R::LightsFor(camera, lights, dropped, {}).points[0].shadow), "[ps-lights-for-none] no plan: no shadow");
    R::ApplyPunctualShadowMaps(lighting, R::TextureId{40}, R::TextureId{41});
    CHECK_MESSAGE((lighting.shadows == R::TextureId{40} && lighting.pointShadows == R::TextureId{41}), "[ps-apply] the array and the point shadows");
    R::ViewLighting none = R::LightsFor(camera, lights, dropped, {});
    R::ApplyPunctualShadowMaps(none, R::TextureId{40}, R::TextureId{41});
    CHECK_MESSAGE((!none.shadows && !none.pointShadows), "[ps-apply-none] no shadowed light: neither");
    R::ViewLighting needsCubes = R::LightsFor(camera, lights, dropped, plan.shadows);
    GYO_CHECK_ASSERTS(R::ApplyPunctualShadowMaps(needsCubes, R::TextureId{40}, std::nullopt));
    R::ViewLighting needsArray = R::LightsFor(camera, lights, dropped, plan.shadows);
    GYO_CHECK_ASSERTS(R::ApplyPunctualShadowMaps(needsArray, std::nullopt, R::TextureId{41}));
}

TEST_CASE("pipeline3d: what casts into a point light's face: in its range and its face's frustum; its pass on its layer") {
    const M::Vec3 light{0.0F, 0.0F, 0.0F};
    const std::array<R::ShadowView, 6> faces = R::CubeFaceViews(light, 0.1F, 10.0F);
    const auto casts = [&](const R::Extracted3dItem& item, const std::size_t face) {
        const R::Extracted3dItem one[] = {item};
        const std::vector<R::ShadowCaster> casters = R::CastersFor(one, 1, M::Matrix4{});
        return !casters.empty() && R::Reaches(casters.front(), M::Sphere{light, 10.0F}, faces[face]);
    };
    const R::Extracted3dItem ahead = Item(1, {5.0F, 0.0F, 0.0F});
    CHECK_MESSAGE((casts(ahead, 0) && !casts(ahead, 1)), "[ps-casts-face] in face +X's frustum, not -X's");
    // In face +X's frustum (its far plane at the range), its nearest point past the range: only the range's sphere culls it.
    CHECK_MESSAGE(!casts(Item(2, {9.0F, 7.0F, 0.0F}), 0), "[ps-casts-range] past its range's sphere, in the face's frustum");
    R::Extracted3dItem unbounded = Item(3, {20.0F, 0.0F, 0.0F});
    unbounded.worldBounds.reset();
    CHECK_MESSAGE((casts(unbounded, 0) && casts(unbounded, 1)), "[ps-casts-unbounded] no Aabb: every view");
    const std::vector<R::Extracted3dItem> items{ahead, Item(2, {-5.0F, 0.0F, 0.0F})};
    const std::vector<R::ExtractedMaterial> materials(1);
    const R::PassDepth pass = R::ShadowPassFor(R::CastersFor(items, 1, M::Matrix4{}), materials, faces[0], M::Sphere{light, 10.0F}, R::TextureId{43}, 6, M::Vec3{1.0F, 2.0F, 3.0F});
    CHECK_MESSAGE((pass.target == R::TextureId{43} && pass.layer == 6 && pass.clearDepth && pass.clipFromWorld.values == faces[0].clipFromWorld.values &&
                   pass.lodPosition.x == 1.0F && pass.lodPosition.y == 2.0F && pass.lodPosition.z == 3.0F &&
                   pass.draws.size() == 1 && pass.instances.size() == 1),
                  "[ps-pass] on its layer, cleared, the face's clip, the level of detail's position given; the caster in the face drawn, the one behind not");
}

TEST_CASE("render: the point and spot lights' shadow ABI; a cube array target; a pass reads its point shadows") {
    CHECK_MESSAGE(sizeof(Abi::GpuPointLight) == 160, "[ps-abi-size] the light, its shadow, biases and clip from world: 160 bytes");
    R::ViewPointLight point;
    CHECK_MESSAGE(Abi::ToGpu(point).shadow[0] == -1, "[ps-abi-none] no shadow: -1");
    point.shadow = R::ViewCubeShadow{3, R::ViewShadowBiases{0.08F, 0.25F}, M::Vec2{1.5F, -0.2F}};
    const Abi::GpuPointLight cube = Abi::ToGpu(point);
    CHECK_MESSAGE((cube.shadow[0] == 3 && cube.shadow[1] == Abi::kPointShadowCube && cube.shadowBiases[0] == 0.08F && cube.shadowBiases[1] == 0.25F &&
                   cube.shadowBiases[2] == 1.5F && cube.shadowBiases[3] == -0.2F),
                  "[ps-abi-cube] its cube, kind, biases and depth of distance");
    R::ViewPointLight spotLight;
    spotLight.shadow = R::ViewSpotShadow{9, R::ViewShadowBiases{0.02F, 0.5F}, M::MakeTranslation({1.0F, 2.0F, 3.0F})};
    const Abi::GpuPointLight spot = Abi::ToGpu(spotLight);
    CHECK_MESSAGE((spot.shadow[0] == 9 && spot.shadow[1] == Abi::kPointShadowSpot && spot.shadowBiases[1] == 0.5F && spot.clipFromWorld[13] == 2.0F),
                  "[ps-abi-spot] its layer, kind, biases and clip from world (columns)");

    R::RenderTextures textures;
    R::RenderTargetDesc desc = R::PointShadowsDesc(8, 2);
    CHECK_MESSAGE(textures.FindTarget(textures.CreateTarget(desc)) != nullptr, "[rt-cube-array-made] a cube array of two cubes");
    desc.layers = 7;
    GYO_CHECK_ASSERTS(static_cast<void>(textures.CreateTarget(desc)));
    R::Extracted3dItem item = Item(1, {0.0F, 0.0F, 5.0F});
    std::optional<R::Pass3D> pass = R::Queue3d(Camera3d({0.0F, 0.0F, 0.0F}), std::vector<R::Extracted3dItem>{item},
                                               std::vector<R::ExtractedMaterial>{R::ExtractedMaterial{}}, {});
    REQUIRE(pass.has_value());
    pass->lighting.pointShadows = R::TextureId{44};
    const std::vector<R::TextureId> reads = R::ReadsOf(R::RenderPass{*pass});
    CHECK_MESSAGE((!reads.empty() && reads.back() == R::TextureId{44}), "[ps-reads] the point shadows are read (RP-3)");
}
