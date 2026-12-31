// Ported from Bevy (bevy_light/src/cascade.rs; bevy_render/src/view/mod.rs; bevy_pbr/src/render/light.rs; 6a911653f),
// modified. MIT License: licenses/Bevy-LICENSE-MIT.txt.
// Lights (render-pipeline declaration 19.3 points 1 to 3; Design Invariant RD-17): extracting them and choosing a
// view's (Lights.hpp), and the camera's exposure (Drawables.hpp).
#include "engine/render/Lights.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/math/geometry/Frustum.hpp"
#include "engine/math/geometry/Plane.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

// A Color8's red, green and blue as linear light (alpha not read).
Math::Vec3 LinearOf(const Color8 color) noexcept {
    return {Math::DecodeSrgb(static_cast<float>(color.r) / 255.0F), Math::DecodeSrgb(static_cast<float>(color.g) / 255.0F),
            Math::DecodeSrgb(static_cast<float>(color.b) / 255.0F)};
}

Math::Vec3 PositionOf(const Math::Matrix4& world) noexcept { return {world.values[12], world.values[13], world.values[14]}; }

// The entity's forward (+Z) in the world, unit length (+Z when the transform has none).
Math::Vec3 ForwardOf(const Math::Matrix4& world) noexcept {
    const Math::Vec3 forward{world.values[8], world.values[9], world.values[10]};
    const Math::Vec3 unit = Math::NormalizeOrZero(forward);
    return Math::Dot(unit, unit) > 0.0F ? unit : Math::Vec3{0.0F, 0.0F, 1.0F};
}

ExtractedLight Punctual(const std::uint64_t entity, const Math::Matrix4& world, const Color8 color, const float lumens, const float range,
                        const std::uint32_t layers) {
    ExtractedLight out;
    out.entity = entity;
    out.layers = layers;
    out.position = PositionOf(world);
    out.direction = ForwardOf(world);
    // Lumens to candela, over the whole sphere (as Bevy's, for spot lights too).
    out.colour = LinearOf(color) * (lumens / (4.0F * std::numbers::pi_v<float>));
    out.range = range;
    return out;
}

} // namespace

float Exposure::Scale() const noexcept { return std::exp2(-ev100) / 1.2F; }

std::vector<float> CascadeBoundsOf(const CascadeShadowConfigBuilder& builder) {
    GYO_ASSERT(builder.numCascades > 0 && "a cascade shadow config of no cascades");
    GYO_ASSERT(builder.minimumDistance < builder.firstCascadeFarBound && "a first cascade bound not past the minimum distance");
    GYO_ASSERT(builder.maximumDistance > builder.minimumDistance && "a maximum distance not past the minimum distance");
    if (builder.numCascades == 1) return {builder.maximumDistance};
    // calc_cascade_bounds (cascade.rs:41-56): first * (maximum / first)^(i / (n - 1)).
    const float base = builder.maximumDistance / builder.firstCascadeFarBound;
    const float last = static_cast<float>(builder.numCascades - 1);
    std::vector<float> bounds;
    for (std::uint32_t i = 0; i < builder.numCascades; ++i) {
        bounds.push_back(builder.firstCascadeFarBound * std::pow(base, static_cast<float>(i) / last));
    }
    return bounds;
}

CascadeShadowConfig CascadeShadowConfigOf(const CascadeShadowConfigBuilder& builder) {
    return CascadeShadowConfig(CascadeBoundsOf(builder), builder.overlapProportion, builder.minimumDistance);
}

CascadeShadowConfig::CascadeShadowConfig() : CascadeShadowConfig(CascadeShadowConfigOf(CascadeShadowConfigBuilder{})) {}

CascadeShadowConfig::CascadeShadowConfig(std::vector<float> cascadeBounds, const float overlap, const float minimum)
    : bounds_(std::move(cascadeBounds)), overlapProportion_(overlap), minimumDistance_(minimum) {
    GYO_ASSERT(!bounds_.empty() && "a cascade shadow config of no cascades");
    GYO_ASSERT(minimumDistance_ >= 0.0F && "a cascade shadow config's minimum distance below 0");
    GYO_ASSERT(overlapProportion_ >= 0.0F && overlapProportion_ < 1.0F && "an overlap proportion outside [0, 1)");
    float before = minimumDistance_;
    for (const float bound : bounds_) {
        GYO_ASSERT(bound > before && "a cascade bound not past the minimum distance and the bound before it");
        before = bound;
    }
}

std::uint32_t ShadowMapSizeOf(const std::uint32_t size) noexcept {
    std::uint32_t out = 1;
    while (out < size && out < (1U << 31)) out <<= 1;
    return out;
}

ExtractedLight ExtractLight(const std::uint64_t entity, const Math::Matrix4& world, const DirectionalLight& light, const std::uint32_t layers,
                            const CascadeShadowConfig* config) {
    ExtractedLight out;
    out.entity = entity;
    out.layers = layers;
    out.kind = LightKind::Directional;
    out.direction = ForwardOf(world);
    out.colour = LinearOf(light.color) * light.illuminance;
    // The light's right made orthogonal to its direction, then its up from both (left-handed: up = forward x right).
    const Math::Vec3 right{world.values[0], world.values[1], world.values[2]};
    Math::Vec3 r = Math::NormalizeOrZero(right - out.direction * Math::Dot(right, out.direction));
    if (Math::Dot(r, r) == 0.0F) {
        // No right of its own (or one along the direction): any axis across the direction.
        const Math::Vec3 across = std::abs(out.direction.y) < 0.99F ? Math::Vec3{0.0F, 1.0F, 0.0F} : Math::Vec3{1.0F, 0.0F, 0.0F};
        r = Math::NormalizeOrZero(Math::Cross(across, out.direction));
    }
    out.right = r;
    out.up = Math::Cross(out.direction, r);
    if (light.shadowMapsEnabled) {
        out.shadow = ExtractedDirectionalShadow{ShadowBiases{light.shadowDepthBias, light.shadowNormalBias},
                                                config != nullptr ? *config : CascadeShadowConfig{}};
    }
    return out;
}

ExtractedLight ExtractLight(const std::uint64_t entity, const Math::Matrix4& world, const PointLight& light, const std::uint32_t layers) {
    ExtractedLight out = Punctual(entity, world, light.color, light.intensity, light.range, layers);
    out.kind = LightKind::Point;
    if (light.shadowMapsEnabled) out.shadow = ExtractedPunctualShadow{ShadowBiases{light.shadowDepthBias, light.shadowNormalBias}, light.shadowMapNearZ};
    return out;
}

ExtractedLight ExtractLight(const std::uint64_t entity, const Math::Matrix4& world, const SpotLight& light, const std::uint32_t layers) {
    ExtractedLight out = Punctual(entity, world, light.color, light.intensity, light.range, layers);
    out.kind = LightKind::Spot;
    // The outer angle below pi / 2, for its light and its shadow alike (Bevy's, light.rs:674-686); the cone's falloff
    // from the cosine to its axis (spot_scale and spot_offset, :1335-1336; an inner angle past the outer one is the
    // floor's, as Bevy's inner angle clamped to it).
    const float outer = std::min(light.outerAngle, std::numbers::pi_v<float> / 2.0F - 1.0e-4F);
    const float cosOuter = std::cos(outer);
    out.spotScale = 1.0F / std::max(std::cos(light.innerAngle) - cosOuter, 1.0e-4F);
    out.spotOffset = -cosOuter * out.spotScale;
    out.spotOuterAngle = outer;
    if (light.shadowMapsEnabled) out.shadow = ExtractedPunctualShadow{ShadowBiases{light.shadowDepthBias, light.shadowNormalBias}, light.shadowMapNearZ};
    return out;
}

Math::Vec3 AmbientOf(const Color8 color, const float brightness) noexcept { return LinearOf(color) * brightness; }

ViewColorGrading ViewColorGradingOf(const ColorGrading& grading) {
    // bevy_render/src/view/mod.rs:72-101 (RGB_TO_LMS, LMS_TO_RGB as glam's columns; D65's xy and LMS) and :829-858.
    constexpr double kRgbToLms[3][3] = {{0.311692, 0.0905138, 0.00764433}, {0.652085, 0.901341, 0.0486554}, {0.0362225, 0.00814478, 0.943700}};
    constexpr double kLmsToRgb[3][3] = {{4.06305, -0.40791, -0.0118812}, {-2.93241, 1.40437, -0.0486532}, {-0.130646, 0.00353630, 1.0605344}};
    constexpr double kD65Lms[3] = {0.975538, 1.01648, 1.08475};
    const double x = 0.31272 - static_cast<double>(grading.global.temperature);
    const double y = 0.32903 + static_cast<double>(grading.global.tint);
    const double whiteLms[3] = {0.701634 + (-0.051461 + 0.452749 * x) / y, 1.15856 + (0.045854 - 0.296122 * x) / y,
                                -0.904175 + (0.953127 - 0.955206 * x) / y};
    ViewColorGrading out;
    // balance = LMS_TO_RGB * diag(D65 / white) * RGB_TO_LMS; row i, column j: sum over k of
    // LMS_TO_RGB[k][i] * (D65[k] / white[k]) * RGB_TO_LMS[j][k] (matrix[column][row]).
    for (int i = 0; i < 3; ++i) {
        float row[3]{};
        for (int j = 0; j < 3; ++j) {
            double sum = 0.0;
            for (int k = 0; k < 3; ++k) sum += kLmsToRgb[k][i] * (kD65Lms[k] / whiteLms[k]) * kRgbToLms[j][k];
            row[j] = static_cast<float>(sum);
        }
        out.balance[i] = Math::Vec3{row[0], row[1], row[2]};
    }
    const ColorGrading::Section& s = grading.shadows;
    const ColorGrading::Section& m = grading.midtones;
    const ColorGrading::Section& h = grading.highlights;
    out.saturation = Math::Vec3{s.saturation, m.saturation, h.saturation};
    out.contrast = Math::Vec3{s.contrast, m.contrast, h.contrast};
    out.gamma = Math::Vec3{s.gamma, m.gamma, h.gamma};
    out.gain = Math::Vec3{s.gain, m.gain, h.gain};
    out.lift = Math::Vec3{s.lift, m.lift, h.lift};
    out.midtonesRange = grading.global.midtonesRange;
    out.exposure = grading.global.exposure;
    out.hue = grading.global.hue;
    out.postSaturation = grading.global.postSaturation;
    const ColorGrading::Section identity{};
    out.parts = static_cast<std::uint8_t>((grading.global.hue != 0.0F ? kColorGradingHueRotate : 0) |
                                          (grading.global.temperature != 0.0F || grading.global.tint != 0.0F ? kColorGradingWhiteBalance : 0) |
                                          (s != identity || m != identity || h != identity ? kColorGradingSectional : 0));
    return out;
}

ViewFog ViewFogOf(const DistanceFog& fog) {
    ViewFog out;
    const Math::Vec3 colour = LinearOf(fog.color);
    out.colour = Math::Vec4{colour.x, colour.y, colour.z, static_cast<float>(fog.color.a) / 255.0F};
    const Math::Vec3 towardLight = LinearOf(fog.directionalLightColor);
    out.directionalLightColour = Math::Vec4{towardLight.x, towardLight.y, towardLight.z, static_cast<float>(fog.directionalLightColor.a) / 255.0F};
    out.directionalLightExponent = fog.directionalLightExponent;
    struct Falloff {
        ViewFog& out;
        void operator()(const DistanceFog::Linear& f) const {
            out.falloff = kFogLinear;
            out.be = Math::Vec3{f.start, f.end, 0.0F};
        }
        void operator()(const DistanceFog::Exponential& f) const {
            out.falloff = kFogExponential;
            out.be = Math::Vec3{f.density, 0.0F, 0.0F};
        }
        void operator()(const DistanceFog::ExponentialSquared& f) const {
            out.falloff = kFogExponentialSquared;
            out.be = Math::Vec3{f.density, 0.0F, 0.0F};
        }
        void operator()(const DistanceFog::Atmospheric& f) const {
            out.falloff = kFogAtmospheric;
            out.be = f.extinction;
            out.bi = f.inscattering;
        }
    };
    std::visit(Falloff{out}, fog.falloff);
    return out;
}

ViewLighting ViewLightingOf(const ExtractedCamera& camera) {
    ViewLighting out;
    if (const std::optional<Math::Matrix4> worldFromView = Math::Inverse(camera.view.viewFromWorld)) out.cameraPosition = PositionOf(*worldFromView);
    out.exposure = camera.exposure;
    out.tonemapping = static_cast<std::uint8_t>(camera.tonemapping);
    out.fog = camera.fog;
    out.grading = camera.grading;
    out.environment = camera.environment;
    // viewFromWorld's third row (column-major: values[c * 4 + 2]).
    const Math::Matrix4& v = camera.view.viewFromWorld;
    out.viewDepth = Math::Vec4{v.values[2], v.values[6], v.values[10], v.values[14]};
    if (const std::optional<Math::Matrix4> viewFromClip = Math::Inverse(camera.computed.clipFromView)) out.viewFromClip = *viewFromClip;
    return out;
}

std::vector<const ExtractedLight*> DirectionalLightsFor(const ExtractedCamera& camera, const ExtractedLights& lights) {
    std::vector<const ExtractedLight*> directional;
    for (const ExtractedLight& light : lights.lights) {
        if ((light.layers & camera.layers) != 0 && light.kind == LightKind::Directional) directional.push_back(&light);
    }
    std::stable_sort(directional.begin(), directional.end(), [](const ExtractedLight* a, const ExtractedLight* b) { return a->entity < b->entity; });
    if (directional.size() > ShaderAbi::kMaxDirectionalLights) directional.resize(ShaderAbi::kMaxDirectionalLights);
    return directional;
}

std::vector<const ExtractedLight*> PointLightsFor(const ExtractedCamera& camera, const ExtractedLights& lights, std::uint64_t& dropped) {
    const Math::Frustum frustum = Math::MakeFrustum(camera.view.clipFromWorld);
    const auto inFrustum = [&](const ExtractedLight& light) {
        return std::all_of(frustum.planes.begin(), frustum.planes.end(),
                           [&](const Math::Plane& plane) { return Math::SignedDistance(plane, light.position) >= -light.range; });
    };
    std::vector<const ExtractedLight*> points;
    for (const ExtractedLight& light : lights.lights) {
        if ((light.layers & camera.layers) != 0 && light.kind != LightKind::Directional && light.range > 0.0F && inFrustum(light)) {
            points.push_back(&light);
        }
    }
    std::stable_sort(points.begin(), points.end(), [](const ExtractedLight* a, const ExtractedLight* b) {
        if (a->kind != b->kind) return a->kind == LightKind::Point;
        return a->entity < b->entity;
    });
    if (points.size() > ShaderAbi::kMaxPointLights) {
        dropped += points.size() - ShaderAbi::kMaxPointLights;
        points.resize(ShaderAbi::kMaxPointLights);
    }
    return points;
}

ViewLighting LightsFor(const ExtractedCamera& camera, const ExtractedLights& lights, std::uint64_t& dropped,
                       const std::span<const PunctualShadow> shadows) {
    ViewLighting out = ViewLightingOf(camera);
    out.ambient = lights.globalAmbient;
    for (const CameraAmbient& own : lights.cameras) {
        if (own.camera == camera.entity) out.ambient = own.ambient;
    }
    for (const CameraShadowFiltering& own : lights.filtering) {
        if (own.camera == camera.entity) out.shadowFiltering = static_cast<std::uint8_t>(own.method);
    }
    const auto directionalSeen = static_cast<std::uint64_t>(std::count_if(lights.lights.begin(), lights.lights.end(), [&](const ExtractedLight& light) {
        return (light.layers & camera.layers) != 0 && light.kind == LightKind::Directional;
    }));
    const std::vector<const ExtractedLight*> directional = DirectionalLightsFor(camera, lights);
    dropped += directionalSeen - directional.size();
    const std::vector<const ExtractedLight*> points = PointLightsFor(camera, lights, dropped);
    for (const ExtractedLight* light : directional) {
        ViewDirectionalLight d;
        d.towardLight = light->direction * -1.0F;
        d.colour = light->colour;
        out.directional.push_back(std::move(d));
    }
    for (const ExtractedLight* light : points) {
        ViewPointLight p;
        p.position = light->position;
        p.inverseSquareRange = 1.0F / (light->range * light->range);
        p.colour = light->colour;
        p.spotDirection = light->direction;
        p.spotScale = light->spotScale;
        p.spotOffset = light->spotOffset;
        const auto shadow = std::lower_bound(shadows.begin(), shadows.end(), light->entity,
                                             [](const PunctualShadow& s, const std::uint64_t entity) { return s.entity < entity; });
        if (shadow != shadows.end() && shadow->entity == light->entity) {
            std::visit([&](const auto& own) { p.shadow = own; }, shadow->shadow);
        }
        out.points.push_back(std::move(p));
    }
    return out;
}

} // namespace GYO::Engine::Render
