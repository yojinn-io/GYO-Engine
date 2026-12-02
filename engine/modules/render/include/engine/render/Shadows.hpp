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

#include "engine/kernel/Hash.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

// The box around a box's eight corners put through a matrix (an item's world bounds: its Aabb through its
// GlobalTransform, as visibility's frustum test takes it).
[[nodiscard]] Math::Aabb BoxThrough(const Math::Matrix4& m, const Math::Aabb& box) noexcept;

// One cascade of one light for one camera (Bevy's Cascade, cascade.rs:182-193): what its layer is drawn with and what
// a shader takes (view), the light's rotation (world to light space, no translation) and the cascade's box in light
// space: x and y the projection's square (its centre on whole texels), z from the frustum slice's corner nearest the
// light to the farthest.
struct ShadowCascade final {
    ViewCascade view;
    Math::Matrix4 lightFromWorld{};
    Math::Aabb box{};
};

// The cascades of a directional light for a 3D camera: one per bound of the light's config, the first
// kMaxCascadesPerLight (ShaderAbi.hpp; Bevy's MAX_CASCADES_PER_LIGHT). Cascade i covers the camera's view-space
// distances from its near bound (the config's minimum distance for the first, (1 - overlap) times the bound before for
// the others) to its far bound; its frustum slice's corners are the camera's clipFromView taken back at those depths
// (any projection). Its diameter is the greater of the slice's body and far-face diagonals, rounded up to a whole
// number; a texel is diameter / mapSize; the projection is orthographic along the light, depth 0 at the box's near
// face. Empty when the camera is not valid or its projection has no inverse.
[[nodiscard]] std::vector<ShadowCascade> CascadesFor(const ExtractedCamera& camera, const ExtractedLight& light, std::uint32_t mapSize);

// Whether an item casts into a cascade: it casts shadows, its blend is Opaque (Bevy lets only depth-writing pipelines
// cast, bevy_pbr/src/render/light.rs:2552) and it has something to draw; it shares a layer bit with the light; and
// its world bounds meet the cascade's box with the near face taken away (what stands between the light and the box
// casts into it too, as Bevy's culling, light.rs:1982-1987; depth clamp draws it at the near face). An item without
// bounds meets every box. The camera's culling (CulledEntities) is not looked at: what the camera does not see still
// casts into what it sees.
[[nodiscard]] bool CastsInto(const Extracted3dItem& item, std::uint32_t lightLayers, const ShadowCascade& cascade) noexcept;

// The depth-only pass drawing one cascade on one layer of target: cleared (its depths clamped, PassDepth), its clipFromWorld the
// cascade's, its draws the items that cast into it, instanced as Queue3d instances (items with the same retained mesh
// and cull are one draw; one with geometry of its own a draw of its own), in item order.
[[nodiscard]] PassDepth ShadowPassFor(std::span<const Extracted3dItem> items, std::uint32_t lightLayers, const ShadowCascade& cascade,
                                      TextureId target, std::uint32_t layer);

// One camera's shadowed directional lights this frame: for each, its index in the camera's ViewLighting::directional
// (DirectionalLightsFor's order), its layers' cascades, the first of its layers and the values its shader takes.
struct CameraShadows final {
    struct Light final {
        std::size_t directional = 0;
        std::uint32_t layers = 0;
        std::vector<ShadowCascade> cascades;
        std::uint32_t firstLayer = 0;
        float depthBias = 0.0F;
        float normalBias = 0.0F;
        float overlapProportion = 0.0F;
    };
    std::vector<Light> lights;
    // The layers its lights take, from 0.
    std::uint32_t layers = 0;
};

// The layers of a camera's shadowed directional lights (C declaration 2.3 point 4): each light whose shadow maps are
// enabled, in DirectionalLightsFor's order, takes its cascades' layers after the light before it, from layer 0 (every
// camera starts at 0: each draws its cascades in its own Prepass, after the camera before it read them, as Bevy's
// per_view_shadow_pass). A camera that is not a valid 3D one has none. A view's directional lights' cascades always
// fit the array (below); the spot lights that will share it (C2) are the ones that can be left out.
[[nodiscard]] CameraShadows PlanShadows(const ExtractedCamera& camera, const ExtractedLights& lights);
static_assert(ShaderAbi::kMaxDirectionalLights * ShaderAbi::kMaxCascadesPerLight <= kMaxTargetLayers);

// A camera's lighting (LightsFor's) with its shadows: each planned light's cascades, first layer and biases (the normal
// bias times sqrt 2, as Bevy's, light.rs:867) and the shadow array; no shadows when none is planned.
void ApplyShadows(ViewLighting& lighting, const CameraShadows& shadows, TextureId shadowArray);

// render's Resource in the render World (mesh_render): the directional lights' shadow array (a Depth Array target,
// keyed by nothing but the frame's need: as many layers as the camera that needs most, each mapSize texels square; made
// again when either changes, let go when no camera needs it), and this frame's plan of every camera (ExtractedCameras'
// order).
struct ShadowMaps final {
    std::optional<TextureId> directional;
    std::uint32_t size = 0;
    std::uint32_t layers = 0;
    std::vector<CameraShadows> cameras;
};
inline void HashValue(Kernel::Hasher&, const ShadowMaps&) {}

// The shadow array for this frame's plan (maps.cameras): a target of the layers the plan needs most and size texels
// square, made (the old one let go) when there is none of that shape; let go when no layer is needed.
void EnsureShadowArray(ShadowMaps& maps, RenderTextures& textures, std::uint32_t size);

} // namespace GYO::Engine::Render
