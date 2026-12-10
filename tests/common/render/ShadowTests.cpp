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
    REQUIRE(light.shadow.has_value());
    return R::CascadesFor(camera, R::LightFromWorld(light), light.shadow->cascades, mapSize);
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
    shadow.depthBias = 0.02F;
    shadow.normalBias = 2.0F;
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
        const R::CascadeShadowConfig& config = sun.shadow->cascades;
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
    singular.computed.clipFromView.values.fill(0.0F);
    const R::CameraShadows none = R::PlanShadows(singular, lights);
    CHECK_MESSAGE((none.lights.empty() && none.cascadesDropped == 8), "[sh-plan-dropped] the two shadowed lights' four cascades each counted");

    std::uint64_t dropped = 0;
    R::ViewLighting lighting = R::LightsFor(camera, lights, dropped);
    R::ApplyShadows(lighting, plan, R::TextureId{42});
    REQUIRE(lighting.directional.size() == 3);
    CHECK_MESSAGE((lighting.shadows == R::TextureId{42} && lighting.directional[2].shadow && lighting.directional[2].shadow->firstLayer == 4 &&
                   lighting.directional[2].shadow->cascades.size() == 4 && !lighting.directional[1].shadow),
                  "[sh-apply] the array; each light its layers and cascades, the one without none");
    REQUIRE(lighting.directional[0].shadow.has_value());
    CHECK_MESSAGE((Near(lighting.directional[0].shadow->normalBias, 1.8F * std::numbers::sqrt2_v<float>) && lighting.directional[0].shadow->depthBias == 0.02F),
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
