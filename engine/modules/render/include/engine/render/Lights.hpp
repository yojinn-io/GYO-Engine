#pragma once

// Lights (render-pipeline declaration 19.3 points 1 to 3; Design Invariant RD-17), after Bevy's bevy_light: what an
// author puts in the source World to light the lit materials (StandardMaterial.hpp), in Bevy's units, and what the
// render World extracts of them. world_render registers the components; mesh_render extracts them (ExtractLights)
// and gives each 3D camera's pass the lights it sees (LightsFor). None of these is decided state: the hashes write
// nothing (as Mesh3d's).
//
// A light shines along its entity's forward (its GlobalTransform's +Z, math.md; Bevy's is -Z, its forward); a point
// or spot light stands at the entity's position. A camera is lit only by the lights its RenderLayers share a bit with
// (none: layer 0, as a drawable's). Colours are Color8 (sRGB-encoded bytes; alpha not read), the strength is the
// intensity's.

#include <cstdint>
#include <numbers>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::Render {

struct ExtractedCamera;

// Light from far away, the same direction everywhere (the sun; Bevy's DirectionalLight,
// bevy_light/src/directional_light.rs:73).
struct DirectionalLight final {
    Color8 color{255, 255, 255, 255};
    // Lux; Bevy's default, AMBIENT_DAYLIGHT (directional_light.rs:151).
    float illuminance = 10'000.0F;
};

// Light from a point, every way (Bevy's PointLight, bevy_light/src/point_light.rs:49).
struct PointLight final {
    Color8 color{255, 255, 255, 255};
    // Lumens (luminous power); Bevy's default, VERY_LARGE_CINEMA_LIGHT (point_light.rs:133).
    float intensity = 1'000'000.0F;
    // Metres; past it the light reaches nothing (its falloff reaches 0 there).
    float range = 20.0F;
};

// Light from a point along its forward, in a cone (Bevy's SpotLight, bevy_light/src/spot_light.rs:34): full inside
// innerAngle, none outside outerAngle, between them falling off (angles from the axis, in radians).
struct SpotLight final {
    Color8 color{255, 255, 255, 255};
    // Lumens, as a point light's.
    float intensity = 1'000'000.0F;
    float range = 20.0F;
    float innerAngle = 0.0F;
    float outerAngle = std::numbers::pi_v<float> / 4.0F;
};

// The source World's light from everywhere (Bevy's GlobalAmbientLight resource, bevy_light/src/ambient_light.rs:62):
// the ambient light of a 3D camera without an AmbientLight.
struct GlobalAmbientLight final {
    Color8 color{255, 255, 255, 255};
    // cd/m^2 once multiplied with color (Bevy's default 80, ambient_light.rs:86).
    float brightness = 80.0F;
};

// On a 3D camera: its ambient light, in place of the GlobalAmbientLight (Bevy's AmbientLight component,
// ambient_light.rs:12).
struct AmbientLight final {
    Color8 color{255, 255, 255, 255};
    float brightness = 80.0F;
};

inline void HashValue(Kernel::Hasher&, const DirectionalLight&) {}
inline void HashValue(Kernel::Hasher&, const PointLight&) {}
inline void HashValue(Kernel::Hasher&, const SpotLight&) {}
inline void HashValue(Kernel::Hasher&, const GlobalAmbientLight&) {}
inline void HashValue(Kernel::Hasher&, const AmbientLight&) {}

enum class LightKind : std::uint8_t {
    Directional = 1,
    Point,
    Spot,
};

// One light as the render World extracts it: the values a shader takes (as ViewDirectionalLight and ViewPointLight
// hold them), with what choosing a view's lights needs.
struct ExtractedLight final {
    std::uint64_t entity = 0;
    std::uint32_t layers = 1;
    LightKind kind = LightKind::Directional;
    Math::Vec3 position{};
    // The unit direction it shines along (its entity's forward).
    Math::Vec3 direction{0.0F, 0.0F, 1.0F};
    // Its colour (linear) times its illuminance (lux, directional) or luminous intensity (candela: lumens / 4 pi, as
    // Bevy's, bevy_pbr/src/render/light.rs:561,700).
    Math::Vec3 colour{};
    float range = 0.0F;
    float spotScale = 0.0F;
    float spotOffset = 1.0F;
};

// A 3D camera's own ambient light (AmbientLight), linear, times its brightness.
struct CameraAmbient final {
    std::uint64_t camera = 0;
    Math::Vec3 ambient{};
};

// render's Resource in the render World (mesh_render): this frame's lights, in source entity order (directional,
// then point, then spot lights), the GlobalAmbientLight's light and the cameras' own.
struct ExtractedLights final {
    std::vector<ExtractedLight> lights;
    Math::Vec3 globalAmbient{};
    std::vector<CameraAmbient> cameras;
};
inline void HashValue(Kernel::Hasher&, const ExtractedLights&) {}

// A light of an entity whose GlobalTransform is world, as the render World extracts it.
[[nodiscard]] ExtractedLight ExtractLight(std::uint64_t entity, const Math::Matrix4& world, const DirectionalLight& light, std::uint32_t layers);
[[nodiscard]] ExtractedLight ExtractLight(std::uint64_t entity, const Math::Matrix4& world, const PointLight& light, std::uint32_t layers);
[[nodiscard]] ExtractedLight ExtractLight(std::uint64_t entity, const Math::Matrix4& world, const SpotLight& light, std::uint32_t layers);
// An ambient light's colour, linear, times its brightness.
[[nodiscard]] Math::Vec3 AmbientOf(Color8 color, float brightness) noexcept;

// What one 3D camera's lighting takes of the camera: its position, its exposure and its tonemapping curve; no lights
// and no ambient light (Queue3d's pass starts with it).
[[nodiscard]] ViewLighting ViewLightingOf(const ExtractedCamera& camera);

// The lights one 3D camera's pass holds (Pass3D::lighting; render-pipeline declaration 19.3 point 3), its
// ViewLightingOf with: the lights whose layers it shares a bit with; of the point and spot lights, those with a range
// (a range of 0 or less reaches nothing) whose range's sphere is not wholly outside its frustum (as Bevy assigns to its clusters only what the frustum holds). The directional lights by source entity,
// at most kMaxDirectionalLights; the point lights before the spot lights, each by source entity (Bevy's order, light.rs
// :1256-1267: the same lights are kept from frame to frame when there are too many), at most kMaxPointLights; the
// lights past those are left out and added to dropped. Its camera's position and exposure, its ambient light (its own,
// else the global one) and its tonemapping curve.
[[nodiscard]] ViewLighting LightsFor(const ExtractedCamera& camera, const ExtractedLights& lights, std::uint64_t& dropped);

} // namespace GYO::Engine::Render
