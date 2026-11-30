// Lights (render-pipeline declaration 19.3 points 1 to 3; Design Invariant RD-17): extracting them and choosing a
// view's (Lights.hpp), and the camera's exposure (Drawables.hpp).
#include "engine/render/Lights.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <vector>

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

ExtractedLight ExtractLight(const std::uint64_t entity, const Math::Matrix4& world, const DirectionalLight& light, const std::uint32_t layers) {
    ExtractedLight out;
    out.entity = entity;
    out.layers = layers;
    out.kind = LightKind::Directional;
    out.direction = ForwardOf(world);
    out.colour = LinearOf(light.color) * light.illuminance;
    return out;
}

ExtractedLight ExtractLight(const std::uint64_t entity, const Math::Matrix4& world, const PointLight& light, const std::uint32_t layers) {
    ExtractedLight out = Punctual(entity, world, light.color, light.intensity, light.range, layers);
    out.kind = LightKind::Point;
    return out;
}

ExtractedLight ExtractLight(const std::uint64_t entity, const Math::Matrix4& world, const SpotLight& light, const std::uint32_t layers) {
    ExtractedLight out = Punctual(entity, world, light.color, light.intensity, light.range, layers);
    out.kind = LightKind::Spot;
    // The cone's falloff from the cosine to its axis (Bevy's spot_scale and spot_offset, light.rs:1335-1336).
    const float cosOuter = std::cos(light.outerAngle);
    out.spotScale = 1.0F / std::max(std::cos(light.innerAngle) - cosOuter, 1.0e-4F);
    out.spotOffset = -cosOuter * out.spotScale;
    return out;
}

Math::Vec3 AmbientOf(const Color8 color, const float brightness) noexcept { return LinearOf(color) * brightness; }

ViewLighting ViewLightingOf(const ExtractedCamera& camera) {
    ViewLighting out;
    if (const std::optional<Math::Matrix4> worldFromView = Math::Inverse(camera.view.viewFromWorld)) out.cameraPosition = PositionOf(*worldFromView);
    out.exposure = camera.exposure;
    out.tonemapping = static_cast<std::uint8_t>(camera.tonemapping);
    return out;
}

ViewLighting LightsFor(const ExtractedCamera& camera, const ExtractedLights& lights, std::uint64_t& dropped) {
    ViewLighting out = ViewLightingOf(camera);
    out.ambient = lights.globalAmbient;
    for (const CameraAmbient& own : lights.cameras) {
        if (own.camera == camera.entity) out.ambient = own.ambient;
    }
    const Math::Frustum frustum = Math::MakeFrustum(camera.view.clipFromWorld);
    const auto inFrustum = [&](const ExtractedLight& light) {
        return std::all_of(frustum.planes.begin(), frustum.planes.end(),
                           [&](const Math::Plane& plane) { return Math::SignedDistance(plane, light.position) >= -light.range; });
    };
    std::vector<const ExtractedLight*> directional;
    std::vector<const ExtractedLight*> points;
    for (const ExtractedLight& light : lights.lights) {
        if ((light.layers & camera.layers) == 0) continue;
        if (light.kind == LightKind::Directional) {
            directional.push_back(&light);
        } else if (light.range > 0.0F && inFrustum(light)) {
            points.push_back(&light);
        }
    }
    std::stable_sort(directional.begin(), directional.end(), [](const ExtractedLight* a, const ExtractedLight* b) { return a->entity < b->entity; });
    std::stable_sort(points.begin(), points.end(), [](const ExtractedLight* a, const ExtractedLight* b) {
        if (a->kind != b->kind) return a->kind == LightKind::Point;
        return a->entity < b->entity;
    });
    if (directional.size() > ShaderAbi::kMaxDirectionalLights) {
        dropped += directional.size() - ShaderAbi::kMaxDirectionalLights;
        directional.resize(ShaderAbi::kMaxDirectionalLights);
    }
    if (points.size() > ShaderAbi::kMaxPointLights) {
        dropped += points.size() - ShaderAbi::kMaxPointLights;
        points.resize(ShaderAbi::kMaxPointLights);
    }
    for (const ExtractedLight* light : directional) out.directional.push_back(ViewDirectionalLight{light->direction * -1.0F, light->colour});
    for (const ExtractedLight* light : points) {
        ViewPointLight p;
        p.position = light->position;
        p.inverseSquareRange = 1.0F / (light->range * light->range);
        p.colour = light->colour;
        p.spotDirection = light->direction;
        p.spotScale = light->spotScale;
        p.spotOffset = light->spotOffset;
        out.points.push_back(p);
    }
    return out;
}

} // namespace GYO::Engine::Render
