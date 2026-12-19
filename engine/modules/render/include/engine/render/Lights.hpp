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
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::Render {

struct ExtractedCamera;
struct ColorGrading;
struct DistanceFog;

// Light from far away, the same direction everywhere (the sun; Bevy's DirectionalLight,
// bevy_light/src/directional_light.rs:73). With shadowMapsEnabled it casts shadows (C declaration 2.3; Design
// Invariant RD-21): cascaded shadow maps, cut as its entity's CascadeShadowConfig says (none: the default one).
struct DirectionalLight final {
    static constexpr bool kInSummary = false;
    Color8 color{255, 255, 255, 255};
    // Lux; Bevy's default, AMBIENT_DAYLIGHT (directional_light.rs:151).
    float illuminance = 10'000.0F;
    // Bevy's defaults (directional_light.rs:150-168): no shadow; the depth bias in world units along the direction
    // towards the light, the normal bias in texels of the cascade.
    bool shadowMapsEnabled = false;
    float shadowDepthBias = 0.02F;
    float shadowNormalBias = 1.8F;
};

// What CascadeShadowConfigOf cuts from (Bevy's CascadeShadowConfigBuilder, cascade.rs:61-97, its defaults :136-158,
// chosen after Unity's, Unreal's and Godot's): numCascades cascades from minimumDistance to maximumDistance, the first
// ending at firstCascadeFarBound.
struct CascadeShadowConfigBuilder final {
    std::uint32_t numCascades = 4;
    float minimumDistance = 0.1F;
    float maximumDistance = 150.0F;
    float firstCascadeFarBound = 10.0F;
    float overlapProportion = 0.2F;
};

// A builder's far bounds: they grow exponentially from the first to the maximum distance, bound i = first * (maximum /
// first)^(i / (n - 1)) (calc_cascade_bounds, cascade.rs:41-56); one cascade ends at the maximum distance. No cascades,
// a first bound not past the minimum distance or a maximum distance not past the minimum is a Programmer Error
// (Bevy's assertions, :99-123).
[[nodiscard]] std::vector<float> CascadeBoundsOf(const CascadeShadowConfigBuilder& builder);

// On a directional light: how its shadow is cut into cascades along the camera's view (Bevy's CascadeShadowConfig,
// bevy_light/src/cascade.rs:26-33): each cascade's far bound (view-space distances, nearest first), the part of a
// cascade's far bound the next cascade starts before (so the two are blended there), and where the first cascade
// starts. Its default is the default builder's (Bevy's Default, :35-39), and a light without it takes that default
// (Bevy requires the component; here none is the default, as Exposure). The first kMaxCascadesPerLight bounds are cut
// (ShaderAbi.hpp; Bevy takes the first MAX_CASCADES_PER_LIGHT as well). A config is made one way, from its bounds,
// overlap and minimum distance, and keeps them: no bounds, a minimum distance below 0, bounds that do not grow from
// past the minimum distance, or an overlap outside [0, 1) is a Programmer Error (Bevy's builder's assertions,
// cascade.rs:99-123, made the config's own: the shader picks a cascade by growing bounds).
class CascadeShadowConfig final {
public:
    static constexpr bool kInSummary = false;
    // The default builder's (CascadeShadowConfigOf).
    CascadeShadowConfig();
    CascadeShadowConfig(std::vector<float> cascadeBounds, float overlap, float minimum);

    [[nodiscard]] const std::vector<float>& Bounds() const noexcept { return bounds_; }
    [[nodiscard]] float OverlapProportion() const noexcept { return overlapProportion_; }
    [[nodiscard]] float MinimumDistance() const noexcept { return minimumDistance_; }

private:
    std::vector<float> bounds_;
    float overlapProportion_ = 0.0F;
    float minimumDistance_ = 0.0F;
};

// The config a builder cuts (Bevy's build): CascadeBoundsOf's bounds, its overlap and minimum distance; the builder's
// errors are Programmer Errors (CascadeBoundsOf's and the config's).
[[nodiscard]] CascadeShadowConfig CascadeShadowConfigOf(const CascadeShadowConfigBuilder& builder);

// The source World's Resource: the size in texels of each layer of the directional lights' shadow array (Bevy's
// DirectionalLightShadowMap, directional_light.rs:193-214, default 2048). A size that is not a power of two is taken
// up to the next one (as Bevy's, :208-214: a whole cascade diameter over it is a texel a float holds exactly); none:
// the default.
struct DirectionalLightShadowMap final {
    static constexpr bool kInSummary = false;
    std::uint32_t size = 2048;
};
// The size a shadow map of this size is made at: the next power of two, at least 1.
[[nodiscard]] std::uint32_t ShadowMapSizeOf(std::uint32_t size) noexcept;

// The source World's Resource: the size in texels of each face of the point lights' shadow cubes (Bevy's
// PointLightShadowMap, point_light.rs:180-191, default 1024), taken up to a power of two as DirectionalLightShadowMap's;
// none: the default. The spot lights' shadows are layers of the directional lights' array, of its size.
struct PointLightShadowMap final {
    static constexpr bool kInSummary = false;
    std::uint32_t size = 1024;
};

// On a mesh: it casts no shadow (Bevy's NotShadowCaster, bevy_light/src/lib.rs:264).
struct NotShadowCaster final {
    static constexpr bool kInSummary = false;
};
// On a mesh: no shadow falls on it (Bevy's NotShadowReceiver, lib.rs:272).
struct NotShadowReceiver final {
    static constexpr bool kInSummary = false;
};

// On a 3D camera: how its lit materials filter the shadows (Bevy's ShadowFilteringMethod, lib.rs:291-318; its Temporal,
// which needs TAA to settle, comes with TAA: RC-C1-1). The values are LightingLimits.h's.
struct ShadowFilteringMethod final {
    static constexpr bool kInSummary = false;
    enum class Method : std::uint8_t {
        // One comparison sample, the GPU's 2x2 filter (Bevy's Hardware2x2).
        Hardware2x2 = GYO_SHADOW_FILTER_HARDWARE_2X2,
        // Castano's 9 comparison samples, a 5x5 Gaussian (Bevy's default, sample_shadow_map_castano_thirteen).
        Gaussian = GYO_SHADOW_FILTER_GAUSSIAN,
    };
    Method method = Method::Gaussian;
};

// Light from a point, every way (Bevy's PointLight, bevy_light/src/point_light.rs:49). With shadowMapsEnabled it casts
// shadows (C declaration 3.3; Design Invariant RD-21): a cube of six faces around it, from shadowMapNearZ to its range.
struct PointLight final {
    static constexpr bool kInSummary = false;
    Color8 color{255, 255, 255, 255};
    // Lumens (luminous power); Bevy's default, VERY_LARGE_CINEMA_LIGHT (point_light.rs:133).
    float intensity = 1'000'000.0F;
    // Metres; past it the light reaches nothing (its falloff reaches 0 there).
    float range = 20.0F;
    // Bevy's defaults (point_light.rs:150-154): no shadow; the depth bias in world units along the direction towards
    // the light, the normal bias in texels of a face, the near plane of the faces in metres (nothing nearer the light
    // than it is drawn apart: it is drawn at the near plane).
    bool shadowMapsEnabled = false;
    float shadowDepthBias = 0.08F;
    float shadowNormalBias = 0.6F;
    float shadowMapNearZ = 0.1F;
};

// Light from a point along its forward, in a cone (Bevy's SpotLight, bevy_light/src/spot_light.rs:34): full inside
// innerAngle, none outside outerAngle, between them falling off (angles from the axis, in radians).
struct SpotLight final {
    static constexpr bool kInSummary = false;
    Color8 color{255, 255, 255, 255};
    // Lumens, as a point light's.
    float intensity = 1'000'000.0F;
    float range = 20.0F;
    float innerAngle = 0.0F;
    float outerAngle = std::numbers::pi_v<float> / 4.0F;
    // As a point light's, Bevy's defaults (spot_light.rs:140-144): the normal bias in texels of its layer of the
    // directional lights' shadow array (DirectionalLightShadowMap's size).
    bool shadowMapsEnabled = false;
    float shadowDepthBias = 0.02F;
    float shadowNormalBias = 1.8F;
    float shadowMapNearZ = 0.1F;
};

// The source World's light from everywhere (Bevy's GlobalAmbientLight resource, bevy_light/src/ambient_light.rs:62):
// the ambient light of a 3D camera without an AmbientLight.
struct GlobalAmbientLight final {
    static constexpr bool kInSummary = false;
    Color8 color{255, 255, 255, 255};
    // cd/m^2 once multiplied with color (Bevy's default 80, ambient_light.rs:86).
    float brightness = 80.0F;
};

// On a 3D camera: its ambient light, in place of the GlobalAmbientLight (Bevy's AmbientLight component,
// ambient_light.rs:12).
struct AmbientLight final {
    static constexpr bool kInSummary = false;
    Color8 color{255, 255, 255, 255};
    float brightness = 80.0F;
};

// A light's shadow biases as its component gives them (RC-C1-7): the depth bias in world units towards the light, the
// normal bias in texels of its shadow map (a cascade's, a cube face's, a spot light's layer's). A view's are scaled
// to the shadow map (ViewShadowBiases, RenderCommands.hpp).
struct ShadowBiases final {
    float depth = 0.0F;
    float normal = 0.0F;
};

// A directional light's shadow as the render World extracts it: its biases (DirectionalLight's) and its cascades'
// config (its entity's CascadeShadowConfig, or the default).
struct ExtractedDirectionalShadow final {
    ShadowBiases biases;
    CascadeShadowConfig cascades;
};

// A point or spot light's shadow as the render World extracts it: its biases and the near plane of its views (its
// component's shadowMapNearZ).
struct ExtractedPunctualShadow final {
    ShadowBiases biases;
    float nearZ = 0.1F;
};

// A light's shadow, each kind its own (RC-C1-6): none (its shadow maps not enabled), a directional light's, a point or
// spot light's.
using ExtractedShadow = std::variant<std::monostate, ExtractedDirectionalShadow, ExtractedPunctualShadow>;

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
    // A spot light's cone: the angle from its axis to its edge (SpotLight::outerAngle), what its shadow's view spans.
    float spotOuterAngle = 0.0F;
    // A directional light's orientation, unit and orthogonal: its entity's right (+X) and up (+Y) made orthogonal to
    // direction (Bevy takes the light's rotation alone, cascade.rs:221-231).
    Math::Vec3 right{1.0F, 0.0F, 0.0F};
    Math::Vec3 up{0.0F, 1.0F, 0.0F};
    // Its shadow when its shadow maps are enabled (its kind's), else none.
    ExtractedShadow shadow;
};

// A 3D camera's own ambient light (AmbientLight), linear, times its brightness.
struct CameraAmbient final {
    std::uint64_t camera = 0;
    Math::Vec3 ambient{};
};

// A 3D camera's ShadowFilteringMethod (one without has the default).
struct CameraShadowFiltering final {
    std::uint64_t camera = 0;
    ShadowFilteringMethod::Method method = ShadowFilteringMethod{}.method;
};

// render's Resource in the render World (mesh_render): this frame's lights, in source entity order (directional,
// then point, then spot lights), the GlobalAmbientLight's light and the cameras' own.
struct ExtractedLights final {
    static constexpr bool kInSummary = false;
    std::vector<ExtractedLight> lights;
    Math::Vec3 globalAmbient{};
    std::vector<CameraAmbient> cameras;
    // The directional lights' shadow map size (ShadowMapSizeOf the DirectionalLightShadowMap's; the spot lights' too),
    // the point lights' (ShadowMapSizeOf the PointLightShadowMap's) and the cameras' ShadowFilteringMethods.
    std::uint32_t shadowMapSize = 2048;
    std::uint32_t pointShadowMapSize = 1024;
    std::vector<CameraShadowFiltering> filtering;
};

// A point or spot light's shadow this frame (C declaration 3.3 point 6): the light's entity and its shadow as every
// view holds it (the frame draws one per light, shared by the cameras: Shadows.hpp's PlanPunctualShadows).
struct PunctualShadow final {
    std::uint64_t entity = 0;
    std::variant<ViewCubeShadow, ViewSpotShadow> shadow;
};

// A light of an entity whose GlobalTransform is world, as the render World extracts it; a directional light's cascades
// are config's (null: the default CascadeShadowConfig).
[[nodiscard]] ExtractedLight ExtractLight(std::uint64_t entity, const Math::Matrix4& world, const DirectionalLight& light, std::uint32_t layers,
                                          const CascadeShadowConfig* config = nullptr);
[[nodiscard]] ExtractedLight ExtractLight(std::uint64_t entity, const Math::Matrix4& world, const PointLight& light, std::uint32_t layers);
[[nodiscard]] ExtractedLight ExtractLight(std::uint64_t entity, const Math::Matrix4& world, const SpotLight& light, std::uint32_t layers);
// An ambient light's colour, linear, times its brightness.
[[nodiscard]] Math::Vec3 AmbientOf(Color8 color, float brightness) noexcept;

// A camera's ColorGrading as its tonemapping takes it (Bevy's From<ColorGrading> for ColorGradingUniform,
// bevy_render/src/view/mod.rs:818-882): the white balance's matrix worked out from the white point (D65 moved by the
// temperature and the tint, through the LMS space, :829-858), the sections' values by section, and the parts that run
// (Bevy's tonemapping_key_flags, bevy_core_pipeline/src/tonemapping/mod.rs:340-356: a hue other than 0, a temperature or
// tint other than 0, a section other than the default). The one rule the tonemapping pass and the lit materials share.
[[nodiscard]] ViewColorGrading ViewColorGradingOf(const ColorGrading& grading);
// A camera's DistanceFog as a lit material takes it (Bevy's prepare_fog, bevy_pbr/src/render/fog.rs:60-110): its colours
// decoded to linear light (alpha its strength), its falloff's kind and values.
[[nodiscard]] ViewFog ViewFogOf(const DistanceFog& fog);

// What one 3D camera's lighting takes of the camera: its position, its exposure, its tonemapping curve, its colour
// grading, its fog, its environment light, its view-space depth row and its view from clip (its projection's inverse;
// identity where it has none); no lights, no ambient light and no shadow (Queue3d's pass starts with it).
[[nodiscard]] ViewLighting ViewLightingOf(const ExtractedCamera& camera);

// The lights one 3D camera's pass holds (Pass3D::lighting; render-pipeline declaration 19.3 point 3), its
// ViewLightingOf with: the lights whose layers it shares a bit with; of the point and spot lights, those with a range
// (a range of 0 or less reaches nothing) whose range's sphere is not wholly outside its frustum (as Bevy assigns to its clusters only what the frustum holds). The directional lights by source entity,
// at most kMaxDirectionalLights; the point lights before the spot lights, each by source entity (Bevy's order, light.rs
// :1256-1267: the same lights are kept from frame to frame when there are too many), at most kMaxPointLights; the
// lights past those are left out and added to dropped. Its camera's position and exposure, its ambient light (its own,
// else the global one) and its tonemapping curve. A point or spot light with a shadow this frame (shadows, by entity:
// PlanPunctualShadows's, in entity order; empty: none) holds it.
[[nodiscard]] ViewLighting LightsFor(const ExtractedCamera& camera, const ExtractedLights& lights, std::uint64_t& dropped,
                                     std::span<const PunctualShadow> shadows);

// The point and spot lights LightsFor gives one 3D camera, in its order (index i is ViewLighting::points[i]); the ones
// it leaves out past kMaxPointLights are added to dropped. PlanPunctualShadows draws shadows for these lights only.
[[nodiscard]] std::vector<const ExtractedLight*> PointLightsFor(const ExtractedCamera& camera, const ExtractedLights& lights, std::uint64_t& dropped);

// The directional lights LightsFor gives one 3D camera, in its order (those whose layers it shares a bit with, by
// source entity, at most kMaxDirectionalLights): index i is ViewLighting::directional[i].
[[nodiscard]] std::vector<const ExtractedLight*> DirectionalLightsFor(const ExtractedCamera& camera, const ExtractedLights& lights);

} // namespace GYO::Engine::Render
