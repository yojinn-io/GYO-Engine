#pragma once

// The directional lights' shadows as data and functions (C declaration section 2; Design Invariant RD-21): how one
// camera's view of one light is cut into cascades, which meshes cast into a cascade, the depth-only pass that draws it,
// and which layers of the shadow array each camera's lights take. mesh_render's Systems call these; everything here
// runs without a World.
//
// Bevy cuts its cascades in the main World (build_directional_light_cascades, bevy_light/src/cascade.rs:196) and keeps
// them on the light; here the render World cuts them each frame from what it extracted (K.3-6: the render side reads
// the source and keeps nothing of it), as a pure function an author may call too. The cut is Bevy's: the bounds, the
// cascade's diameter from its frustum slice, the box's centre on whole texels (calculate_cascade, :264-336); the
// coordinates are GYO's (left-handed, a light shining along +Z, depth 0 near to 1 far: the near face is the box's
// least z, where Bevy's right-handed reverse-Z takes the greatest).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

// One cascade of one light for one camera (Bevy's Cascade, cascade.rs:182-193): what its layer is drawn with and what
// a shader takes (view), and the cascade's box in the light's space (CameraShadows::Light::lightFromWorld): x and y the
// projection's square (its centre on whole texels), z from the frustum slice's corner nearest the light to the
// farthest. worldFromCascade: the cascade's view (the light's axes at the box's centre and near face) in the world, what
// a material's vertex stage takes as its view in the shadow pass (Bevy's world_from_cascade, light.rs:2010).
struct ShadowCascade final {
    ViewCascade view;
    Math::Aabb box{};
    Math::Matrix4 worldFromCascade{};
};

// World to a directional light's space: its right, up and direction as rows (an orthonormal basis, no translation;
// Bevy takes the light's rotation alone, cascade.rs:221-231).
[[nodiscard]] Math::Matrix4 LightFromWorld(const ExtractedLight& light) noexcept;

// The cascades of a directional light (its space lightFromWorld, LightFromWorld's; its cascades' config) for a 3D
// camera: one per bound of the config, the first
// kMaxCascadesPerLight (ShaderAbi.hpp; Bevy's MAX_CASCADES_PER_LIGHT, which takes the first ones as well). Cascade i
// covers the camera's view-space distances from its near bound (the config's minimum distance for the first,
// (1 - overlap) times the bound before for the others) to its far bound; its frustum slice's corners are the camera's
// clipFromView taken back at those depths (any projection). Its diameter is the greater of the slice's body and
// far-face diagonals, rounded up to a whole number; a texel is diameter / mapSize; the projection is orthographic
// along the light, depth 0 at the box's near face. A bound at distance 0 is the camera's own point (all four corners
// there, as Bevy's get_frustum_corners at 0). A cascade whose slice does not project (behind a perspective camera)
// is left out alone; empty when the camera is not valid or its projection has no inverse.
[[nodiscard]] std::vector<ShadowCascade> CascadesFor(const ExtractedCamera& camera, const Math::Matrix4& lightFromWorld, const CascadeShadowConfig& config,
                                                   std::uint32_t mapSize);

// An item that casts a light's shadow (one of this frame's items, which outlive it), and its world bounds in the
// light's space (nullopt: no bounds, unbounded).
struct ShadowCaster final {
    const Extracted3dItem* item = nullptr;
    std::optional<Math::Aabb> lightBounds;
};

// The items that cast a light's shadow, in item order (worked out once per light, for all its cascades): those that
// cast shadows, whose blend is Opaque (C declaration 2.3 point 5: the depth-only pass has no fragment stage to drop the
// clear parts of a blended material, so one would cast a solid shadow), that have something to draw and share a render
// layer bit with the light (renderLayers), each with its bounds in the light's space (lightFromWorld).
[[nodiscard]] std::vector<ShadowCaster> CastersFor(std::span<const Extracted3dItem> items, std::uint32_t renderLayers, const Math::Matrix4& lightFromWorld);

// Whether a caster reaches a cascade: its light-space bounds meet the cascade's box with the near face taken away (what
// stands between the light and the box casts into it too, as Bevy's culling, light.rs:1982-1987; it is drawn at the
// near face, PassDepth's depths being clamped); one without bounds reaches every cascade. The camera's culling
// (CulledEntities) is not looked at: what the camera does not see still casts into what it sees.
[[nodiscard]] bool Reaches(const ShadowCaster& caster, const ShadowCascade& cascade) noexcept;

// The depth-only pass drawing one cascade on one layer of target: cleared, its clipFromWorld the cascade's, its draws
// the casters (CastersFor's) that reach it, items with the same retained mesh and cull instances of one draw, one with
// geometry of its own a draw of its own, in the casters' order. An item whose material (of materials, the items')
// has a vertex stage of its own is drawn with it (DepthDraw::material; a draw of that material alone: its vertex stage
// may read its parameters), so the shadow falls where the 3D pass draws the mesh (Bevy's shadow passes take the
// material's prepass vertex shader, bevy_pbr/src/render/light.rs specialize_shadows).
// Its view for a material's vertex stage (MeshGeometry::worldFromView, lodPosition) is the cascade's and the camera's
// position (lodPosition: the camera's, so a mesh picks the same level of detail in its shadow as in the 3D pass; Bevy's
// lod_view_world_position is the main camera's unless a ShadowLodOrigin, bevy_render/src/view/mod.rs:1247-1260), and
// its visibility ranges the items' (visibilityRanges, Extracted3dItems'): a caster that crossfades is never one draw with
// one that does not, its draw crossfades, so its shadow fades as the mesh does (F declaration 2.3 point 7).
[[nodiscard]] PassDepth ShadowPassFor(std::span<const ShadowCaster> casters, std::span<const ExtractedMaterial> materials, const ShadowCascade& cascade,
                                      TextureId target, std::uint32_t layer, Math::Vec3 lodPosition,
                                      std::span<const Math::Vec4> visibilityRanges = {});

// One camera's shadowed directional lights this frame: for each, its index in the camera's ViewLighting::directional
// (DirectionalLightsFor's order), its render layers, its space, its cascades (one array layer each, from firstLayer)
// and the values its shader takes.
struct CameraShadows final {
    struct Light final {
        std::size_t directional = 0;
        std::uint32_t renderLayers = RenderLayers{}.mask;
        Math::Matrix4 lightFromWorld{};
        std::vector<ShadowCascade> cascades;
        std::uint32_t firstLayer = 0;
        float depthBias = 0.0F;
        float normalBias = 0.0F;
        float overlapProportion = 0.0F;
    };
    std::vector<Light> lights;
    // The array layers its lights take, from 0.
    std::uint32_t layersNeeded = 0;
    // The cascades its shadowed lights' configs ask for that could not be cut (CascadesFor left them out): those
    // distances have no shadow.
    std::uint32_t cascadesDropped = 0;
};

// The layers of a camera's shadowed directional lights (C declaration 2.3 point 4): each light whose shadow maps are
// enabled, in DirectionalLightsFor's order, takes its cascades' layers after the light before it, from layer 0 (every
// camera starts at 0: each draws its cascades in its own Prepass, after the camera before it read them, as Bevy's
// per_view_shadow_pass). A camera that is not a valid 3D one has none. A view's directional lights' cascades always
// fit the array (below); the spot lights that will share it (C2) are the ones that can be left out.
[[nodiscard]] CameraShadows PlanShadows(const ExtractedCamera& camera, const ExtractedLights& lights);
static_assert(ShaderAbi::kMaxDirectionalLights * ShaderAbi::kMaxCascadesPerLight <= kMaxTargetLayers);

// A camera's lighting (LightsFor's) with its shadows: each planned light's shadow (its cascades, first layer and
// biases, the normal bias times sqrt 2 as Bevy's, light.rs:867) and the shadow array; nothing when none is planned. A
// planned light past the lighting's directional lights is a Programmer Error (the two come from DirectionalLightsFor).
void ApplyShadows(ViewLighting& lighting, const CameraShadows& shadows, TextureId shadowArray);

// render's Resource in the render World (mesh_render): this frame's directional lights' shadow array (taken from
// render_world's RenderTargetCache at the layers the frame needs, as Bevy's: no light keeps a layer from frame to
// frame; none when no layer is needed) and this frame's plan of every camera (ExtractedCameras' order).
struct ShadowMaps final {
    static constexpr bool kInSummary = false;
    std::optional<TextureId> directional;
    std::vector<CameraShadows> cameras;
};

// The layers a frame's plans need: the most any camera's takes (each camera's start at layer 0).
[[nodiscard]] std::uint32_t ShadowLayersNeeded(std::span<const CameraShadows> cameras) noexcept;

// The directional lights' shadow array of this many layers of size x size (Bevy's directional_light_depth_texture,
// light.rs:1525-1538): a Depth Array target, read between its texels by comparison (the shader's sampler, not the
// target's filter).
[[nodiscard]] RenderTargetDesc ShadowArrayDesc(std::uint32_t size, std::uint32_t layers) noexcept;

} // namespace GYO::Engine::Render
