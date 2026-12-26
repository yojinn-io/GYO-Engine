#pragma once

// The C++ side of the passes' shader ABI (docs/architecture/target/v2/render.zh-Hant.md, section 4; Design Invariant
// RD-4). The HLSL side is shaders/Pass2D.hlsli, Mesh3D.hlsli, Fullscreen.hlsli, Tonemapping.hlsli and
// TonemappingMethods.h, Lighting.hlsli, Pbr.hlsli and LightingLimits.h; a backend binds what is written here. Both
// sides change together.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <variant>

#include "engine/render/LightingLimits.h"
#include "engine/render/ViewTextures.h"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/ShaderData.hpp"

namespace GYO::Engine::Render::ShaderAbi {

// The name a backend carries a shader under: its source's file name without ".hlsl" (sdl_gpu's shader tool, --shader).
[[nodiscard]] constexpr std::string_view ShaderName(const std::string_view source) noexcept {
    constexpr std::string_view kSuffix = ".hlsl";
    return source.ends_with(kSuffix) ? source.substr(0, source.size() - kSuffix.size()) : source;
}

// The shaders' sources, under render's shaders/ directory; entry point "main" in both.
inline constexpr std::string_view kPass2DVertexSource = "pass2d.vert.hlsl";
inline constexpr std::string_view kPass2DFragmentSource = "pass2d.frag.hlsl";

// Vertex input: one buffer of Vertex2D.
inline constexpr std::uint32_t kPass2DVertexStride = sizeof(Vertex2D);
inline constexpr std::uint32_t kPass2DPositionLocation = 0;  // float2
inline constexpr std::uint32_t kPass2DUvLocation = 1;        // float2
inline constexpr std::uint32_t kPass2DColorLocation = 2;     // 4 bytes, normalized to 0..1
inline constexpr std::uint32_t kPass2DPositionOffset = offsetof(Vertex2D, position);
inline constexpr std::uint32_t kPass2DUvOffset = offsetof(Vertex2D, uv);
inline constexpr std::uint32_t kPass2DColorOffset = offsetof(Vertex2D, color);
static_assert(kPass2DPositionOffset == 0 && kPass2DUvOffset == 8 && kPass2DColorOffset == 16);

// Vertex uniform slot 0: ViewTransform as one float4 (scale.x, scale.y, offset.x, offset.y).
inline constexpr std::uint32_t kPass2DViewUniformSlot = 0;
struct Pass2DViewUniform final {
    float lanes[4];
};
static_assert(sizeof(Pass2DViewUniform) == 16);
[[nodiscard]] constexpr Pass2DViewUniform ToUniform(const ViewTransform& t) noexcept {
    return Pass2DViewUniform{{t.scale.x, t.scale.y, t.offset.x, t.offset.y}};
}

// Fragment sampler slot 0: the draw's texture.
inline constexpr std::uint32_t kPass2DTextureSlot = 0;

// What each stage uses (a backend states it when it makes the shader; the shader tool checks the compiled shader
// against it).
inline constexpr std::uint32_t kPass2DVertexUniformBuffers = 1;
inline constexpr std::uint32_t kPass2DVertexSamplers = 0;
inline constexpr std::uint32_t kPass2DFragmentUniformBuffers = 0;
inline constexpr std::uint32_t kPass2DFragmentSamplers = 1;

// ---- The 3D pass (render.zh-Hant.md section 8). Its fragment stage is its draw's material's (below); the built-in
// unlit material's is mesh3d.frag (the texture times the instance's colour) and, on a linear target, mesh3d_linear.frag.
inline constexpr std::string_view kMesh3DVertexSource = "mesh3d.vert.hlsl";
inline constexpr std::string_view kMesh3DFragmentSource = "mesh3d.frag.hlsl";
// The built-in screen texture material's (ScreenTextureMaterial): mesh3d.frag and mesh3d_linear.frag with the texture
// read at the pixel's own place on the target instead of the mesh's uv; the same inputs and resources.
inline constexpr std::string_view kScreenTextureFragmentSource = "screen_texture.frag.hlsl";
inline constexpr std::string_view kScreenTextureLinearFragmentSource = "screen_texture_linear.frag.hlsl";

// Vertex input, buffer slot 0, one Vertex3D per vertex. The normal and the tangent came after the instance's inputs
// (render-pipeline declaration 19.3 point 7): their locations follow, the others' stay.
inline constexpr std::uint32_t kMesh3DVertexSlot = 0;
inline constexpr std::uint32_t kMesh3DVertexStride = sizeof(Vertex3D);
inline constexpr std::uint32_t kMesh3DPositionLocation = 0;  // float3
inline constexpr std::uint32_t kMesh3DUvLocation = 1;        // float2
inline constexpr std::uint32_t kMesh3DNormalLocation = 7;    // float3
inline constexpr std::uint32_t kMesh3DTangentLocation = 8;   // float4
inline constexpr std::uint32_t kMesh3DPositionOffset = offsetof(Vertex3D, position);
inline constexpr std::uint32_t kMesh3DNormalOffset = offsetof(Vertex3D, normal);
inline constexpr std::uint32_t kMesh3DUvOffset = offsetof(Vertex3D, uv);
inline constexpr std::uint32_t kMesh3DTangentOffset = offsetof(Vertex3D, tangent);
static_assert(kMesh3DPositionOffset == 0 && kMesh3DNormalOffset == 12 && kMesh3DUvOffset == 24 && kMesh3DTangentOffset == 32 &&
              kMesh3DVertexStride == 48);

// Vertex input, buffer slot 1, one Instance3D per instance (big-map declaration section 16; its flags came after the
// tangent, C declaration 1.2 point 4: location 9). A backend binds the pass's
// instances and a draw names its range by its first instance (first_instance), which instance-rate inputs follow on
// every GPU API; the shader reads its instance through these inputs alone and never through an instance id (whose base
// differs between GPU APIs). The world is four float4s at locations 2 to 5: Matrix4's four columns in storage order,
// which HLSL's float4x4 constructor takes as its rows (mul(float4(p, 1), M), as the uniforms).
inline constexpr std::uint32_t kMesh3DInstanceSlot = 1;
inline constexpr std::uint32_t kMesh3DInstanceStride = sizeof(Instance3D);
inline constexpr std::uint32_t kMesh3DWorldLocation = 2;      // float4 x kMesh3DWorldColumns, column c at location 2 + c
inline constexpr std::uint32_t kMesh3DWorldColumns = 4;
inline constexpr std::uint32_t kMesh3DColorLocation = 6;      // 4 bytes, normalized to 0..1
inline constexpr std::uint32_t kMesh3DFlagsLocation = 9;      // uint
// The instance's visibility range (F declaration 2.3 point 2: after the flags, the last location).
inline constexpr std::uint32_t kMesh3DVisibilityRangeLocation = 10;  // uint
inline constexpr std::uint32_t kMesh3DWorldOffset = offsetof(Instance3D, world);
inline constexpr std::uint32_t kMesh3DColorOffset = offsetof(Instance3D, color);
inline constexpr std::uint32_t kMesh3DFlagsOffset = offsetof(Instance3D, flags);
inline constexpr std::uint32_t kMesh3DVisibilityRangeOffset = offsetof(Instance3D, visibilityRange);
static_assert(kMesh3DWorldOffset == 0 && kMesh3DColorOffset == 64 && kMesh3DFlagsOffset == 68 && kMesh3DVisibilityRangeOffset == 72 &&
              kMesh3DInstanceStride == 76);

// Vertex uniform slot 0: the pass's view (MeshGeometry), each Matrix4's 16 floats in order (the HLSL side declares
// row_major float4x4 and computes mul(mul(float4(p, 1), world), clipFromWorld), engine/core/math's Matrix4.hpp): world
// to clip space, view to world space (the camera's axes and position, a billboard's; Bevy's
// ViewUniform::world_from_view, bevy_render/src/view/mod.rs:712) and the position distances to it choose a level of
// detail by (xyz; w 0; Bevy's lod_view_world_position, :763). E declaration E.3.3 point 5; a shader that declares the
// first member alone reads the same first 64 bytes.
inline constexpr std::uint32_t kMesh3DViewUniformSlot = 0;
struct Mesh3DViewUniform final {
    float clipFromWorld[16];
    float worldFromView[16];
    float lodPosition[4];
};
static_assert(sizeof(Mesh3DViewUniform) == 144);
[[nodiscard]] inline Mesh3DViewUniform ToUniform(const MeshGeometry& view) noexcept {
    Mesh3DViewUniform u{};
    for (std::size_t i = 0; i < 16; ++i) {
        u.clipFromWorld[i] = view.clipFromWorld.values[i];
        u.worldFromView[i] = view.worldFromView.values[i];
    }
    u.lodPosition[0] = view.lodPosition.x;
    u.lodPosition[1] = view.lodPosition.y;
    u.lodPosition[2] = view.lodPosition.z;
    return u;
}

inline constexpr std::uint32_t kMesh3DVertexUniformBuffers = 1;
inline constexpr std::uint32_t kMesh3DVertexSamplers = 0;
// The built-in unlit material's fragment stage: one texture, no parameters (the colour comes with the instance).
inline constexpr std::uint32_t kMesh3DFragmentUniformBuffers = 0;
inline constexpr std::uint32_t kMesh3DFragmentSamplers = 1;

// ---- A material's fragment stage (render-pipeline declaration 17.3 point 4, RD-16; Material3d, ExtractedMaterial).
// It takes Mesh3D.hlsli's Mesh3DVarying (the uv, the instance's colour). Its textures and samplers at slots
// kMaterialFirstTextureSlot, ... in the material's order (space2); its parameters, when it has some, the cbuffer at
// fragment uniform slot kMaterialParametersSlot (b0, space3); a shader without parameters declares none. Its linear
// variant (the one drawn on a linear target) takes the Engine's LinearColourUniform at the slot after the parameters
// (LinearColourSlotOf: slot 0 without parameters, so the unlit material's is as the A4 one; slot 1 with), lane i being 1
// when texture i samples as linear light (so such a material has at most kMaterialLinearTexturesAtMost textures); a
// linear variant that reads no lane (no texture to decode) need not declare it, and the backend pushes it only when it
// is declared. A backend asserts that the shader declares as many samplers as the material has textures and a number
// of uniform buffers MaterialUniformBuffersAccepted takes (a Programmer Error otherwise).
inline constexpr std::uint32_t kMaterialFirstTextureSlot = 0;
inline constexpr std::uint32_t kMaterialParametersSlot = 0;
inline constexpr std::uint32_t kMaterialLinearTexturesAtMost = 4;
[[nodiscard]] constexpr std::uint32_t LinearColourSlotOf(const bool hasParameters) noexcept { return hasParameters ? 1 : 0; }
// The parameters' uniform buffers a material's shader declares (one when it has parameters).
[[nodiscard]] constexpr std::uint32_t MaterialParameterBuffers(const bool hasParameters) noexcept { return hasParameters ? 1 : 0; }
// Whether a material's shader may declare this many uniform buffers: its parameters', and on a linear target (its
// linear variant) the linear colour's too or not.
[[nodiscard]] constexpr bool MaterialUniformBuffersAccepted(const std::uint32_t declared, const bool hasParameters, const bool linear) noexcept {
    const std::uint32_t parameters = MaterialParameterBuffers(hasParameters);
    return declared == parameters || (linear && declared == parameters + 1);
}

// ---- The view's textures a material's shader may read after its own (C declaration 1.2 point 1; Design Invariant
// RD-4): the ones that are the view's and not the material's, ViewTextures.h's list (the one these, the shaders'
// ViewTextures.hlsli and sdl_gpu's shader tool expand). A shader declares them all (ViewTextures.hlsli) and reads the
// ones it needs (StandardMaterial: the shadows); the shader tool records the slots the compiled shader reads, by their
// names, as a set of bits (ShaderResourceCounts::viewTextures; the user's Q3 C, 2026-12-04), and a backend binds those
// slots and no others. Bevy decides its view layout's entries by flags the same way (MeshPipelineViewLayoutKey,
// bevy_pbr/src/render/mesh_view_bindings.rs:102-201, 382-523; its shadow maps are in every layout, :293-313, as here
// any slot a shader reads is always bound: the view's own texture or a fallback). SDL_GPU numbers a stage's sampled
// textures before its storage buffers in one run of t registers (SDL_gpu.h:2694-2697), so the slots read come after the
// material's textures, in slot order with no gap (t[textures], t[textures + 1], ...), and the lights' buffers right
// after them: the shader tool gives those registers when it compiles (it reads the shader once, then compiles it with
// them). A backend binds a view's texture where the pass has one (ViewLighting) and its own fallback where it has none:
// an array of one layer cleared to far (no shadow), a cube array cleared to far, black cubes, a white texture (no
// occlusion). The prepass depth (E declaration E.6.2 point 3) has none: a draw whose shader reads it on a pass without
// one is not drawn (counted), as its camera has no depth prepass to read (an author's camera, not a fault of the data).
#define GYO_VIEW_TEXTURE_COUNTED(slot, name, texture, sampler) +1
inline constexpr std::uint32_t kViewTextures = 0 GYO_VIEW_TEXTURE_LIST(GYO_VIEW_TEXTURE_COUNTED);
#undef GYO_VIEW_TEXTURE_COUNTED
// The directional and spot lights' shadows: a Depth array, sampled with depth comparison (LESS_OR_EQUAL: lit where
// the reference is no farther than the stored depth), between texels linearly.
inline constexpr std::uint32_t kViewShadowsTexture = 0;
// The point lights' shadows (C2), the environment's diffuse and specular light (C3), the ambient occlusion (C4).
inline constexpr std::uint32_t kViewPointShadowsTexture = 1;
inline constexpr std::uint32_t kViewEnvironmentDiffuseTexture = 2;
inline constexpr std::uint32_t kViewEnvironmentSpecularTexture = 3;
inline constexpr std::uint32_t kViewAmbientOcclusionTexture = 4;
// The camera's prepass depth as a texture a material samples (E3's forward decals; ViewLighting::prepassDepth), one
// value per pixel of the view's target, read texel by texel.
inline constexpr std::uint32_t kViewPrepassDepthTexture = 5;
// Each slot's texture's name in the shaders, by which the shader tool knows it.
#define GYO_VIEW_TEXTURE_NAMED(slot, name, texture, sampler) #name,
inline constexpr std::array<std::string_view, kViewTextures> kViewTextureNames{GYO_VIEW_TEXTURE_LIST(GYO_VIEW_TEXTURE_NAMED)};
#undef GYO_VIEW_TEXTURE_NAMED
static_assert(kViewTextureNames[kViewShadowsTexture] == "viewShadows" && kViewTextureNames[kViewPointShadowsTexture] == "viewPointShadows" &&
                  kViewTextureNames[kViewEnvironmentDiffuseTexture] == "viewEnvironmentDiffuse" &&
                  kViewTextureNames[kViewEnvironmentSpecularTexture] == "viewEnvironmentSpecular" &&
                  kViewTextureNames[kViewAmbientOcclusionTexture] == "viewAmbientOcclusion" &&
                  kViewTextureNames[kViewPrepassDepthTexture] == "viewPrepassDepth",
              "the slots' constants name ViewTextures.h's slots");
// A slot's bit in a set of view textures, and the set of them all.
[[nodiscard]] constexpr std::uint32_t ViewTextureBit(const std::uint32_t slot) noexcept { return 1U << slot; }
inline constexpr std::uint32_t kAllViewTextures = (1U << kViewTextures) - 1;
// The samplers a material's shader declares: its textures', and the view's it reads.
[[nodiscard]] constexpr std::uint32_t MaterialSamplers(const std::size_t textures, const std::uint32_t viewTextures) noexcept {
    return static_cast<std::uint32_t>(textures) + ViewTextureCount(viewTextures);
}

// ---- The lights a lit material reads (render-pipeline declaration 19.3 point 6; Design Invariant RD-17; the C++ side
// of shaders/Lighting.hlsli). Two fragment storage buffers after the material's sampled textures (SDL_GPU puts storage
// buffers after the sampled textures in t[n], space2: SDL_gpu.h:2696-2697), so their registers are t[the shader's
// sampler count + slot] (its textures', and the view's it reads): slot kLightingViewSlot the view, one GpuView (the camera's position, exposure and tonemapping
// curve, and the lights' header: the ambient light, the counts, the directional lights; the user's Q-B4-4, one buffer
// for the view where Bevy binds its ViewUniform and its Lights apart), slot kLightingPointsSlot the point and spot
// lights (GpuPointLight, points first). A shader
// declares none (it is not lit), the first, or both (LightingStorageBuffersAccepted): a backend binds what it declares
// and asserts the rest (a Programmer Error). The one rule for every lit shader, the Engine's and a game's.
inline constexpr std::uint32_t kLightingViewSlot = 0;
inline constexpr std::uint32_t kLightingPointsSlot = 1;
// The lights one view holds at most (Bevy's MAX_DIRECTIONAL_LIGHTS, bevy_pbr/src/render/light.rs:236; its clusterable
// objects have no such limit with storage buffers, 204 without, bevy_pbr/src/cluster/mod.rs:31): the rest are left
// out and counted (MeshRenderStatus::LightsDropped). A directional light's shadow has at most kMaxCascadesPerLight
// cascades (the first ones of its CascadeShadowConfig).
inline constexpr std::uint32_t kMaxDirectionalLights = GYO_MAX_DIRECTIONAL_LIGHTS;
inline constexpr std::uint32_t kMaxPointLights = GYO_MAX_POINT_LIGHTS;
inline constexpr std::uint32_t kMaxCascadesPerLight = GYO_MAX_CASCADES_PER_LIGHT;
[[nodiscard]] constexpr bool LightingStorageBuffersAccepted(const std::uint32_t declared) noexcept { return declared <= 2; }

// The size a material's or a full-screen pass's parameter bytes have for a cbuffer of this size (float4 lanes).
[[nodiscard]] constexpr std::size_t ParameterLanes(const std::size_t cbufferBytes) noexcept { return (cbufferBytes + 15) / 16 * 16; }
// Why a fragment shader declaring these counts does not fit a material of this many textures and parameter bytes drawn
// on a target of linear light or not; nullptr when it fits. The one rule a game shader's file is checked by when it
// loads (ShaderLoader) and a backend checks each draw by (render-pipeline declaration 18.3 point 4; RC-B1-7): a misfit
// of content is the data's error, one of C++ a Programmer Error.
[[nodiscard]] constexpr const char* MaterialMisfit(const ShaderResourceCounts& shader, const std::size_t textures, const std::size_t parameterBytes,
                                                   const bool linear) noexcept {
    if (shader.storageTextures != 0) return "the shader declares storage textures (a material has none)";
    if (!LightingStorageBuffersAccepted(shader.storageBuffers)) return "the shader declares storage buffers other than the lights' (none, the view's, or it and the point lights)";
    if ((shader.viewTextures & ~kAllViewTextures) != 0) return "the shader reads view textures the ABI does not have";
    if (shader.samplers != MaterialSamplers(textures, shader.viewTextures)) {
        return "the shader samples another number of textures than the material has and the view's it reads";
    }
    if (!MaterialUniformBuffersAccepted(shader.uniformBuffers, parameterBytes != 0, linear)) {
        return "the shader declares uniforms other than the parameters' (and, on a linear target, the linear colour's)";
    }
    if (parameterBytes % 16 != 0) return "the parameters are not float4 lanes (a multiple of 16 bytes)";
    if (linear && shader.uniformBuffers > MaterialParameterBuffers(parameterBytes != 0) && textures > kMaterialLinearTexturesAtMost) {
        return "more than four textures for the linear colour uniform's lanes (a linear variant that declares it)";
    }
    return nullptr;
}

// ---- A material's vertex stage (E declaration E.3.3 point 5; RD-4, RD-16): its own in place of mesh3d.vert, when its
// shader has a Vertex variant (or its Material3d::vertexShader). It takes Mesh3DVertex and gives the whole
// Mesh3DVarying, so any vertex stage goes with any fragment stage. It reads the view at vertex uniform slot
// kMesh3DViewUniformSlot; the material's parameters, when it declares them, at vertex uniform slot
// kMaterialVertexParametersSlot (b1, space1: the same bytes as the fragment stage's, Mesh3D.hlsli's
// GYO_MATERIAL_PARAMETERS_REGISTER); the pass's visibility ranges, when it declares them, at vertex storage buffer slot
// kMeshVisibilityRangesSlot (t0, space0: MeshGeometry::visibilityRanges, a fallback of one zero range when the pass has
// none; F2 fills them). It samples no texture (RC-E0-1).
inline constexpr std::uint32_t kMaterialVertexParametersSlot = 1;
inline constexpr std::uint32_t kMeshVisibilityRangesSlot = 0;
// Why a vertex shader declaring these counts does not fit a material of this many parameter bytes; nullptr when it
// fits. The one rule a game shader's vertex variant is checked by when it loads (ShaderLoader) and a backend checks each
// draw by, as MaterialMisfit.
[[nodiscard]] constexpr const char* MaterialVertexMisfit(const ShaderResourceCounts& shader, const std::size_t parameterBytes) noexcept {
    if (shader.samplers != 0 || shader.storageTextures != 0 || shader.viewTextures != 0) {
        return "the vertex shader samples textures or declares storage textures (a material's vertex stage reads none)";
    }
    if (shader.storageBuffers > 1) return "the vertex shader declares storage buffers other than the visibility ranges";
    if (shader.uniformBuffers != 1 && !(shader.uniformBuffers == 2 && parameterBytes != 0)) {
        return "the vertex shader declares uniforms other than the view's and the parameters' (when the material has some)";
    }
    return nullptr;
}

// ---- The particles' vertex stages (render-effects declaration E.4.2 point 4, Q-E1-1 B): built-in material vertex stages
// that effect_render gives a particle emitter's material without one of its own. Each reads an instance (Instance3D) as
// effect_render's ParticleInstance writes it, the same for every camera, turns it to the pass's camera by the view's
// worldFromView, then hands it to the Engine's (Mesh3D.hlsli's Mesh3DVaryingOf): any material's fragment stage goes with
// them. No parameters, no visibility ranges.
// - particle_billboard.vert (ParticleFacing::Camera; Godot's BILLBOARD_PARTICLES, scene/resources/material.cpp:1292-1301):
//   the instance world's fourth column is the particle's position; its 3x3 (its angle's turn round z times its size) is
//   given in the camera's axes (x right, y up, z forward: worldFromView's rows 0 to 2, each of unit length).
// - particle_velocity.vert (ParticleFacing::Velocity; Godot's PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY with a billboard): the
//   fourth column as above; the second column is the quad's y axis (along the velocity, its length); the first column's
//   length is its width. x = normalize(cross(toCamera, y)) x width, z = normalize(cross(x, y)) x width (the Camera
//   facing's axes when the velocity is across the line of sight); a velocity of zero or along the line of sight: the
//   Camera facing at the width. toCamera: a perspective camera's position - the particle's; an orthographic camera's
//   -forward (an orthographic camera's clip w does not depend on the position: Matrix4's values[3], [7], [11] of
//   clipFromWorld, HLSL's clipFromWorld[0..2].w, are zero; worldFromView's row 2 is its forward axis).
inline constexpr std::string_view kParticleBillboardVertexSource = "particle_billboard.vert.hlsl";
inline constexpr std::string_view kParticleVelocityVertexSource = "particle_velocity.vert.hlsl";

// ---- The trails' vertex stage (render-effects declaration E.5.2 point 3): the built-in material vertex stage that
// effect_render gives a trail's material without one of its own (CameraFacing.hlsli's WidenTrail; trail.vert.hlsl).
// Its vertices are TrailVertex's, the same for every camera, its one instance's world the identity. It goes out by
// its half width to -side (side 0) or +side (side 1), side = normalize(cross(direction, toCamera)) (toCamera as the
// particles' Velocity facing's: a perspective camera's position, worldFromView's row 3, - the point; an orthographic
// camera's -forward); a direction of zero or along the line of sight: side is the
// camera's right axis (its neighbours' sides are not looked at: there the band may turn its back to the camera). Its
// normal faces the camera, its tangent is the direction (w 1); then the Engine's (Mesh3D.hlsli's Mesh3DVaryingOf). No
// parameters, no visibility ranges.
inline constexpr std::string_view kTrailVertexSource = "trail.vert.hlsl";

// A trail vertex as the trail vertex stage reads it: position the point of the centre line in the world, tangent xyz
// the line's direction there and w its half width, uv (u, side), normal zero.
[[nodiscard]] inline Vertex3D TrailVertex(const Math::Vec3 point, const Math::Vec3 direction, const float halfWidth, const float u,
                                          const std::uint32_t side) noexcept {
    return Vertex3D{point, {}, {u, static_cast<float>(side)}, {direction.x, direction.y, direction.z, halfWidth}};
}

// float4 lanes, as the HLSL structs (StructuredBuffer elements: 16-byte lanes on every backend). A matrix is its four
// columns (Matrix4's storage order, four float4s): the HLSL side multiplies by them as columns, so no backend's
// matrix layout in a buffer matters.
struct GpuCascade final {
    float clipFromWorld[16];
    // x the texel size, y the far bound; z, w 0.
    float texelSizeFarBound[4];
};
static_assert(sizeof(GpuCascade) == 80);
struct GpuDirectionalLight final {
    float towardLight[4];
    float colour[4];
    // x the depth bias, y the normal bias (times sqrt 2), z the overlap proportion; w 0.
    float shadowBiases[4];
    // x the first layer, y the cascades (0: no shadow); z, w 0.
    std::int32_t shadow[4];
    GpuCascade cascades[kMaxCascadesPerLight];
};
static_assert(sizeof(GpuDirectionalLight) == 64 + 80 * kMaxCascadesPerLight);
// A camera's colour grading (ViewColorGrading; HLSL ColorGrading.hlsli's GpuColorGrading): the white balance's rows
// (w 0), the sections' values (x shadows, y midtones, z highlights; w 0), then x the exposure, y the hue, z the
// saturation after the curve, w the parts that run (kColorGrading*, as a float), and x, y the midtones' range.
struct GpuColorGrading final {
    float balance[3][4];
    float saturation[4];
    float contrast[4];
    float gamma[4];
    float gain[4];
    float lift[4];
    float exposureHueSaturationParts[4];
    float midtonesRange[4];
};
static_assert(sizeof(GpuColorGrading) == 160);
[[nodiscard]] inline GpuColorGrading ToGpu(const ViewColorGrading& grading) noexcept {
    GpuColorGrading out{};
    for (int i = 0; i < 3; ++i) {
        out.balance[i][0] = grading.balance[i].x;
        out.balance[i][1] = grading.balance[i].y;
        out.balance[i][2] = grading.balance[i].z;
    }
    const auto lanes = [](float (&lane)[4], const Math::Vec3& v) {
        lane[0] = v.x;
        lane[1] = v.y;
        lane[2] = v.z;
    };
    lanes(out.saturation, grading.saturation);
    lanes(out.contrast, grading.contrast);
    lanes(out.gamma, grading.gamma);
    lanes(out.gain, grading.gain);
    lanes(out.lift, grading.lift);
    out.exposureHueSaturationParts[0] = grading.exposure;
    out.exposureHueSaturationParts[1] = grading.hue;
    out.exposureHueSaturationParts[2] = grading.postSaturation;
    out.exposureHueSaturationParts[3] = static_cast<float>(grading.parts);
    out.midtonesRange[0] = grading.midtonesRange.x;
    out.midtonesRange[1] = grading.midtonesRange.y;
    return out;
}
// A camera's fog (ViewFog; HLSL Fog.hlsli's GpuFog): its colour and the colour towards the directional lights (linear,
// w the strength), the falloff's be (w the directional colour's exponent) and bi, and x its falloff (kFog*).
struct GpuFog final {
    float colour[4];
    float directionalLightColour[4];
    float beExponent[4];
    float bi[4];
    std::uint32_t falloff[4];
};
static_assert(sizeof(GpuFog) == 80);
[[nodiscard]] inline GpuFog ToGpu(const ViewFog& fog) noexcept {
    return GpuFog{{fog.colour.x, fog.colour.y, fog.colour.z, fog.colour.w},
                  {fog.directionalLightColour.x, fog.directionalLightColour.y, fog.directionalLightColour.z, fog.directionalLightColour.w},
                  {fog.be.x, fog.be.y, fog.be.z, fog.directionalLightExponent},
                  {fog.bi.x, fog.bi.y, fog.bi.z, 0.0F},
                  {fog.falloff, 0, 0, 0}};
}
struct GpuView final {
    // x, y, z the camera's position, w its exposure.
    float cameraPositionExposure[4];
    // x, y, z the ambient light; w 0.
    float ambient[4];
    // x the directional lights, y the point and spot lights, z the tonemapping method, w the shadow filtering method.
    std::uint32_t counts[4];
    // The camera's view-space depth of a world position p: dot(viewDepth, (p, 1)).
    float viewDepth[4];
    GpuDirectionalLight directional[kMaxDirectionalLights];
    // After the lights (render-pipeline D declaration 1.3 points 3 and 4): the camera's fog and its colour grading.
    GpuFog fog;
    GpuColorGrading grading;
    // The environment light (C declaration 4.3 point 4): x its intensity, y its specular cube's last level, z 1 with one
    // (else 0), w 0; and the rows of its cubeFromWorld rotation (w 0).
    float environment[4];
    float environmentRotation[3][4];
    // After them (E declaration E.6.2 point 5): the camera's view from clip (its projection's inverse; Matrix4's
    // values in storage order, HLSL's row_major float4x4 for mul(v, M)), which turns a depth back into view space.
    float viewFromClip[16];
};
static_assert(sizeof(GpuView) == 64 + sizeof(GpuDirectionalLight) * kMaxDirectionalLights + sizeof(GpuFog) + sizeof(GpuColorGrading) +
                                     sizeof(float[4]) + sizeof(float[3][4]) + 16 * sizeof(float));
// A point or spot light's shadow kinds (GpuPointLight::shadow's y; C declaration 3.3 point 6).
inline constexpr std::int32_t kPointShadowCube = GYO_POINT_SHADOW_CUBE;
inline constexpr std::int32_t kPointShadowSpot = GYO_POINT_SHADOW_SPOT;
struct GpuPointLight final {
    // x, y, z the position, w 1 / range^2.
    float positionInverseSquareRange[4];
    float colour[4];
    // x, y, z the direction it shines along, w the cone's scale.
    float spotDirectionScale[4];
    // x the cone's offset; y, z, w 0.
    float spotOffset[4];
    // x its shadow's cube of the point shadows or layer of the shadow array (-1: no shadow), y its kind
    // (kPointShadowCube, kPointShadowSpot); z, w 0.
    std::int32_t shadow[4];
    // x the depth bias, y the normal bias (scaled, ViewShadowBiases), z, w a cube's depth of a distance (x + y / m,
    // ViewCubeShadow::depthOfDistance); a spot light's z, w 0.
    float shadowBiases[4];
    // A spot light's world to its view's clip space (ViewSpotShadow::clipFromWorld; a point light's 0).
    float clipFromWorld[16];
};
static_assert(sizeof(GpuPointLight) == 64 + 32 + 64);
// A view's lighting as its first buffer holds it (at most kMaxDirectionalLights directional lights: the view holds no
// more, ViewLighting).
// The rows of a rotation's upper 3 x 3 (w 0), as the shaders turn a direction (three dots): matrix is column-major
// (MakeRotation), row r's column c at values[c * 4 + r].
inline void RotationRows(const Math::Matrix4& matrix, float (&rows)[3][4]) noexcept {
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) rows[r][c] = matrix.values[c * 4 + r];
        rows[r][3] = 0.0F;
    }
}

[[nodiscard]] inline GpuView ToGpu(const ViewLighting& lighting) noexcept {
    GpuView out{};
    out.cameraPositionExposure[0] = lighting.cameraPosition.x;
    out.cameraPositionExposure[1] = lighting.cameraPosition.y;
    out.cameraPositionExposure[2] = lighting.cameraPosition.z;
    out.cameraPositionExposure[3] = lighting.exposure;
    out.ambient[0] = lighting.ambient.x;
    out.ambient[1] = lighting.ambient.y;
    out.ambient[2] = lighting.ambient.z;
    const std::size_t directional = lighting.directional.size() < kMaxDirectionalLights ? lighting.directional.size() : kMaxDirectionalLights;
    out.counts[0] = static_cast<std::uint32_t>(directional);
    out.counts[1] = static_cast<std::uint32_t>(lighting.points.size());
    out.counts[2] = lighting.tonemapping;
    out.counts[3] = lighting.shadowFiltering;
    out.viewDepth[0] = lighting.viewDepth.x;
    out.viewDepth[1] = lighting.viewDepth.y;
    out.viewDepth[2] = lighting.viewDepth.z;
    out.viewDepth[3] = lighting.viewDepth.w;
    for (std::size_t i = 0; i < directional; ++i) {
        const ViewDirectionalLight& d = lighting.directional[i];
        GpuDirectionalLight& g = out.directional[i];
        g.towardLight[0] = d.towardLight.x;
        g.towardLight[1] = d.towardLight.y;
        g.towardLight[2] = d.towardLight.z;
        g.colour[0] = d.colour.x;
        g.colour[1] = d.colour.y;
        g.colour[2] = d.colour.z;
        if (!d.shadow) continue;
        const ViewDirectionalShadow& shadow = *d.shadow;
        g.shadowBiases[0] = shadow.biases.depth;
        g.shadowBiases[1] = shadow.biases.normal;
        g.shadowBiases[2] = shadow.overlapProportion;
        const std::size_t cascades = shadow.cascades.size() < kMaxCascadesPerLight ? shadow.cascades.size() : kMaxCascadesPerLight;
        g.shadow[0] = static_cast<std::int32_t>(shadow.firstLayer);
        g.shadow[1] = static_cast<std::int32_t>(cascades);
        for (std::size_t c = 0; c < cascades; ++c) {
            for (std::size_t v = 0; v < 16; ++v) g.cascades[c].clipFromWorld[v] = shadow.cascades[c].clipFromWorld.values[v];
            g.cascades[c].texelSizeFarBound[0] = shadow.cascades[c].texelSize;
            g.cascades[c].texelSizeFarBound[1] = shadow.cascades[c].farBound;
        }
    }
    out.fog = ToGpu(lighting.fog);
    out.grading = ToGpu(lighting.grading);
    if (lighting.environment) {
        const ViewEnvironment& e = *lighting.environment;
        out.environment[0] = e.intensity;
        out.environment[1] = static_cast<float>(e.specularLevels - 1);
        out.environment[2] = 1.0F;
        RotationRows(Math::MakeRotation(e.cubeFromWorld), out.environmentRotation);
    } else {
        for (std::size_t r = 0; r < 3; ++r) out.environmentRotation[r][r] = 1.0F;
    }
    for (std::size_t v = 0; v < 16; ++v) out.viewFromClip[v] = lighting.viewFromClip.values[v];
    return out;
}
[[nodiscard]] inline GpuPointLight ToGpu(const ViewPointLight& light) noexcept {
    GpuPointLight out{{light.position.x, light.position.y, light.position.z, light.inverseSquareRange},
                      {light.colour.x, light.colour.y, light.colour.z, 0.0F},
                      {light.spotDirection.x, light.spotDirection.y, light.spotDirection.z, light.spotScale},
                      {light.spotOffset, 0.0F, 0.0F, 0.0F},
                      {-1, 0, 0, 0},
                      {},
                      {}};
    if (const auto* cube = std::get_if<ViewCubeShadow>(&light.shadow)) {
        out.shadow[0] = static_cast<std::int32_t>(cube->cube);
        out.shadow[1] = kPointShadowCube;
        out.shadowBiases[0] = cube->biases.depth;
        out.shadowBiases[1] = cube->biases.normal;
        out.shadowBiases[2] = cube->depthOfDistance.x;
        out.shadowBiases[3] = cube->depthOfDistance.y;
    } else if (const auto* spot = std::get_if<ViewSpotShadow>(&light.shadow)) {
        out.shadow[0] = static_cast<std::int32_t>(spot->layer);
        out.shadow[1] = kPointShadowSpot;
        out.shadowBiases[0] = spot->biases.depth;
        out.shadowBiases[1] = spot->biases.normal;
        for (std::size_t v = 0; v < 16; ++v) out.clipFromWorld[v] = spot->clipFromWorld.values[v];
    }
    return out;
}

// ---- The built-in PBR material (render-pipeline declaration 19.3 point 4; Design Invariant RD-18; StandardMaterial.hpp):
// its fragment shaders, lit (encoded: tonemapped and encoded in the shader, linear: linear light for the tonemapping
// pass) and unlit (StandardMaterial::unlit), its four textures in this order at sampler slots 0 to 3, its parameters
// at fragment uniform slot 0. Lit, it samples the view's shadows (t4, GYO_VIEW_SHADOWS) and reads both lighting buffers (t5, t6);
// unlit, its base colour texture alone and the view's buffer (t1; the camera's fog, D declaration 1.3 point 3). None declares LinearColourUniform: its textures' formats say how they sample.
inline constexpr std::string_view kStandardFragmentSource = "standard.frag.hlsl";
inline constexpr std::string_view kStandardLinearFragmentSource = "standard_linear.frag.hlsl";
inline constexpr std::string_view kStandardUnlitFragmentSource = "standard_unlit.frag.hlsl";
inline constexpr std::string_view kStandardUnlitLinearFragmentSource = "standard_unlit_linear.frag.hlsl";
inline constexpr std::uint32_t kStandardBaseColorTexture = 0;
inline constexpr std::uint32_t kStandardEmissiveTexture = 1;
inline constexpr std::uint32_t kStandardOrmTexture = 2;
inline constexpr std::uint32_t kStandardNormalMapTexture = 3;
inline constexpr std::uint32_t kStandardTextures = 4;
struct StandardMaterialParameters final {
    // The base colour, linear, alpha straight.
    float baseColor[4];
    // x, y, z the emissive light (linear); w how much the camera's exposure applies to it (0: none, 1: all).
    float emissive[4];
    // x the perceptual roughness, y the metallic, z the reflectance; w 0.
    float surface[4];
    // x 1 with a normal map, y 1 to flip its green (DirectX's), z 1 when both faces are lit as the front (no
    // culling: the back face's normal turned round), w 1 when the camera's fog is mixed in (fogEnabled).
    float flags[4];
};
static_assert(sizeof(StandardMaterialParameters) == 64);

// ---- The forward decal (E declaration E.6.2 points 1, 2 and 7; Design Invariant RD-29; StandardMaterial.hpp's
// ForwardDecalMaterialOf): StandardMaterial's four fragment shaders drawn as a decal (shaders/ForwardDecal.hlsli), each
// reading the view's prepass depth (view texture slot kViewPrepassDepthTexture) after what its plain one reads, and its
// parameters ForwardDecalParameters (StandardMaterialParameters.hlsli with GYO_FORWARD_DECAL).
inline constexpr std::string_view kStandardDecalFragmentSource = "standard_decal.frag.hlsl";
inline constexpr std::string_view kStandardDecalLinearFragmentSource = "standard_decal_linear.frag.hlsl";
inline constexpr std::string_view kStandardUnlitDecalFragmentSource = "standard_unlit_decal.frag.hlsl";
inline constexpr std::string_view kStandardUnlitDecalLinearFragmentSource = "standard_unlit_decal_linear.frag.hlsl";
struct ForwardDecalParameters final {
    StandardMaterialParameters standard;
    // x 1 / the distance along the decal's normal at which it has faded out (Bevy's inv_depth_fade_factor,
    // bevy_pbr/src/decal/forward.rs:109); y, z, w 0.
    float decal[4];
};
static_assert(sizeof(ForwardDecalParameters) == 80);

// ---- The depth-only pass (render-pipeline declaration section 14): the 3D pass's vertex input and uniform, no colour.
inline constexpr std::string_view kDepthVertexSource = "depth.vert.hlsl";
inline constexpr std::string_view kDepthFragmentSource = "depth.frag.hlsl";
// Vertex input: the 3D pass's position (slot kMesh3DVertexSlot, location kMesh3DPositionLocation) and instance world
// (slot kMesh3DInstanceSlot, locations kMesh3DWorldLocation on); uv and colour are not bound. Vertex uniform slot 0:
// the pass's clipFromWorld as Mesh3DViewUniform.
inline constexpr std::uint32_t kDepthVertexUniformBuffers = 1;
inline constexpr std::uint32_t kDepthVertexSamplers = 0;
inline constexpr std::uint32_t kDepthFragmentUniformBuffers = 0;
inline constexpr std::uint32_t kDepthFragmentSamplers = 0;

// ---- The normal prepass (C declaration 5.3 point 3; PassDepth::normals): a depth-only pass with a normal target draws
// with the 3D pass's vertex stage (the material's, else mesh3d.vert, which gives Mesh3DVarying) and this fragment stage
// of the Engine's own, which writes the world normal n * 0.5 + 0.5 to colour target 0; no sampler, no uniform.
inline constexpr std::string_view kPrepassNormalFragmentSource = "prepass_normal.frag.hlsl";
inline constexpr std::uint32_t kPrepassNormalFragmentUniformBuffers = 0;
inline constexpr std::uint32_t kPrepassNormalFragmentSamplers = 0;

// ---- The crossfade's dithered variants (F declaration 2.3 points 3 and 4; Design Invariant VS-4): a draw that
// crossfades (MeshDraw::crossfade) is drawn with these in place of the ones above. Each is its plain one compiled with
// GYO_VISIBILITY_RANGE_DITHER_ON (ShaderVariantDefines.h's dither row): its vertex stage writes Mesh3DVarying::visibilityRangeDither by
// Mesh3D.hlsli's VisibilityRangeDitherLevel, reading the pass's visibility ranges at vertex storage buffer slot
// kMeshVisibilityRangesSlot (one storage buffer more than the plain one declares); its fragment stage discards by it
// first (VisibilityRangeDither). The depth-only pass's dithered vertex stage is the 3D pass's (mesh3d_dither.vert, which
// gives Mesh3DVarying, by the same precise position), its fragment stage depth_dither.frag, which takes Mesh3DVarying.
inline constexpr std::string_view kMesh3DDitherVertexSource = "mesh3d_dither.vert.hlsl";
inline constexpr std::string_view kMesh3DDitherFragmentSource = "mesh3d_dither.frag.hlsl";
inline constexpr std::string_view kMesh3DLinearDitherFragmentSource = "mesh3d_linear_dither.frag.hlsl";
inline constexpr std::string_view kScreenTextureDitherFragmentSource = "screen_texture_dither.frag.hlsl";
inline constexpr std::string_view kScreenTextureLinearDitherFragmentSource = "screen_texture_linear_dither.frag.hlsl";
inline constexpr std::string_view kStandardDitherFragmentSource = "standard_dither.frag.hlsl";
inline constexpr std::string_view kStandardLinearDitherFragmentSource = "standard_linear_dither.frag.hlsl";
inline constexpr std::string_view kStandardUnlitDitherFragmentSource = "standard_unlit_dither.frag.hlsl";
inline constexpr std::string_view kStandardUnlitLinearDitherFragmentSource = "standard_unlit_linear_dither.frag.hlsl";
inline constexpr std::string_view kDepthDitherFragmentSource = "depth_dither.frag.hlsl";
inline constexpr std::string_view kPrepassNormalDitherFragmentSource = "prepass_normal_dither.frag.hlsl";

// ---- A TAA camera's motion prepass (render-pipeline D declaration 3.3 point 8; PassDepth::motion): a depth-only pass
// with a motion target draws with the Engine's motion vertex stage (prepass_motion.vert, its dithered variant for a draw
// that crossfades; Prepass.hlsli's MotionVarying) and one of the motion fragment stages, which write the motion (uv
// units, this frame less the frame before) to the Rg16Float target after the normal target when the pass has one.
// Beside the 3D pass's slots 0 and 1 the vertex stage reads the frame before: slot 2 per instance
// (PassDepth::previousInstances, Instance3D's stride, its world's four columns at locations 11 to 14) and slot 3 per
// vertex (PassDepth::previousVertices, or a retained mesh's own vertices; Vertex3D's stride, its position at location
// 15). A draw with a material's own vertex stage takes that stage and a static fragment stage, which takes Mesh3DVarying
// alone: its pixels move with the camera alone (no position of the frame before). Fragment uniform slot 0:
// PrepassMotionUniform.
inline constexpr std::string_view kPrepassMotionVertexSource = "prepass_motion.vert.hlsl";
inline constexpr std::string_view kPrepassMotionDitherVertexSource = "prepass_motion_dither.vert.hlsl";
inline constexpr std::uint32_t kPrepassMotionPreviousInstanceSlot = 2;
inline constexpr std::uint32_t kPrepassMotionPreviousVertexSlot = 3;
inline constexpr std::uint32_t kPrepassMotionPreviousWorldLocation = 11;
inline constexpr std::uint32_t kPrepassMotionPreviousPositionLocation = 15;
inline constexpr std::uint32_t kPrepassMotionFragmentUniformBuffers = 1;
inline constexpr std::uint32_t kPrepassMotionFragmentSamplers = 0;

// The motion fragment stage of a draw: with the pass's normal target or not, of a material's own vertex stage
// (isStatic) or not, crossfading (dither) or not.
[[nodiscard]] constexpr std::string_view PrepassMotionFragmentSource(const bool normals, const bool isStatic, const bool dither) noexcept {
    constexpr std::string_view kSources[8] = {
        "prepass_motion.frag.hlsl",          "prepass_motion_dither.frag.hlsl",          "prepass_motion_static.frag.hlsl",
        "prepass_motion_static_dither.frag.hlsl", "prepass_normal_motion.frag.hlsl",   "prepass_normal_motion_dither.frag.hlsl",
        "prepass_normal_motion_static.frag.hlsl", "prepass_normal_motion_static_dither.frag.hlsl"};
    return kSources[(normals ? 4 : 0) + (isStatic ? 2 : 0) + (dither ? 1 : 0)];
}

// Fragment uniform slot 0 of a motion fragment stage: the camera's unjittered world to clip this frame and the frame
// before (Matrix4's floats in order, used as mul(float4(p, 1), M)).
struct PrepassMotionUniform {
    float motionClipFromWorld[16];
    float previousClipFromWorld[16];
};
static_assert(sizeof(PrepassMotionUniform) == 128);

// A depth-only pass's motion uniform of its views (PassDepth::motionClipFromWorld, previousClipFromWorld).
[[nodiscard]] inline PrepassMotionUniform ToPrepassMotionUniform(const Math::Matrix4& motionClipFromWorld,
                                                                 const Math::Matrix4& previousClipFromWorld) noexcept {
    PrepassMotionUniform uniform{};
    for (std::size_t i = 0; i < 16; ++i) {
        uniform.motionClipFromWorld[i] = motionClipFromWorld.values[i];
        uniform.previousClipFromWorld[i] = previousClipFromWorld.values[i];
    }
    return uniform;
}

// ---- The full-screen pass (render-pipeline declaration section 14): one triangle, its vertices 0, 1, 2 (no vertex
// input, no vertex uniform). Its fragment shader (PassFullscreen::shader) samples the pass's inputs at sampler slots
// kFullscreenFirstInputSlot, ... in order and reads its parameters, when it has some, at fragment uniform slot
// kFullscreenParametersSlot (the cbuffer at b0, space3).
inline constexpr std::string_view kFullscreenVertexSource = "fullscreen.vert.hlsl";
inline constexpr std::uint32_t kFullscreenVertices = 3;
inline constexpr std::uint32_t kFullscreenVertexUniformBuffers = 0;
inline constexpr std::uint32_t kFullscreenVertexSamplers = 0;
inline constexpr std::uint32_t kFullscreenFirstInputSlot = 0;
inline constexpr std::uint32_t kFullscreenParametersSlot = 0;
// A full-screen fragment shader declares at most one uniform buffer (its parameters).
inline constexpr std::uint32_t kFullscreenFragmentUniformBuffersAtMost = 1;
// Why a fragment shader declaring these counts does not fit a full-screen pass of this many inputs and parameter
// bytes; nullptr when it fits (as MaterialMisfit, for the full-screen ABI).
[[nodiscard]] constexpr const char* FullscreenMisfit(const ShaderResourceCounts& shader, const std::size_t inputs, const std::size_t parameterBytes) noexcept {
    if (shader.storageTextures != 0 || shader.storageBuffers != 0) return "the shader declares storage textures or buffers (a full-screen pass has none)";
    if (shader.viewTextures != 0) return "the shader reads the view's textures (a full-screen pass has none)";
    if (shader.samplers != inputs) return "the shader samples another number of inputs than the pass has";
    if ((parameterBytes != 0) != (shader.uniformBuffers != 0) || shader.uniformBuffers > kFullscreenFragmentUniformBuffersAtMost) {
        return "the shader declares uniforms other than the pass's parameters'";
    }
    if (parameterBytes % 16 != 0) return "the parameters are not float4 lanes (a multiple of 16 bytes)";
    return nullptr;
}

// ---- A game's shader (render-pipeline declaration 18; ShaderData.hpp has its file's layout). One source compiled once
// for each variant, with the defines of its key (ShaderVariantDefines.h's table, the one list the shader tool compiles
// them by: GYO_TARGET_LINEAR defined as 1 in a linear one, GYO_STAGE_VERTEX in a vertex one); a fragment variant's entry
// point is "main", a vertex variant's kVertexEntryPoint. Its parameters are the one cbuffer at b0, space3 (b1, space1 in
// its vertex stage) other than the Engine's linear colour uniform (LinearColour.hlsli's cbuffer kLinearColourBlock).
inline constexpr std::string_view kVertexEntryPoint = "VertexMain";
inline constexpr std::string_view kLinearColourBlock = "LinearColour";

// ---- The 2D and 3D passes on a linear target (ColourSpace::Linear, RenderTextures.hpp; render-pipeline declaration
// 16.8): the same vertex stages, inputs and texture slot as pass2d / mesh3d, a fragment stage of their own that takes the
// colour and the texel to linear light before it multiplies them (a Color8 decoded; a texel decoded unless the draw's
// texture samples as linear light). Their fragment uniform at slot 0 (b0, space3) is LinearColourUniform: lane 0 is 1
// when the draw's texture samples as linear light (SampledAsLinear), else 0 (a material's lanes 1 to 3: its textures 1
// to 3, above). A backend uses these on a target whose ColourSpaceOf is Linear and the pass2d / mesh3d ones on every
// other.
inline constexpr std::string_view kPass2DLinearFragmentSource = "pass2d_linear.frag.hlsl";
inline constexpr std::string_view kMesh3DLinearFragmentSource = "mesh3d_linear.frag.hlsl";
inline constexpr std::uint32_t kLinearColourUniformSlot = 0;
inline constexpr std::uint32_t kLinearFragmentUniformBuffers = 1;
inline constexpr std::uint32_t kLinearFragmentSamplers = 1;
struct LinearColourUniform final {
    float lanes[4];
};
static_assert(sizeof(LinearColourUniform) == 16);
[[nodiscard]] constexpr LinearColourUniform ToLinearColour(const bool texelsLinear) noexcept {
    return LinearColourUniform{{texelsLinear ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F}};
}

// ---- The tonemapping pass (render-pipeline declaration section 16; Compose.hpp's TonemappingPass): a full-screen
// fragment shader of the Engine's own. Its one input is a Hdr camera's picture, read at the pass's own pixel (the
// picture is as large as the target); its parameters a float4, lane 0 the method's value (TonemappingMethods.h, the
// one list both sides take), lanes 1 to 3 zero, then the camera's colour grading (GpuColorGrading; D declaration 1.3
// point 4). It writes the graded curve's result as linear light, premultiplied by the picture's alpha, and that alpha
// (D declaration 3.10 point 2: the output pass encodes).
inline constexpr std::string_view kTonemappingFragmentSource = "tonemapping.frag.hlsl";
inline constexpr std::uint32_t kTonemappingInputs = 1;
struct TonemappingParameters final {
    float lanes[4];
    GpuColorGrading grading;
};
static_assert(sizeof(TonemappingParameters) == 16 + sizeof(GpuColorGrading));
[[nodiscard]] inline TonemappingParameters ToParameters(const std::uint8_t method, const ViewColorGrading& grading) noexcept {
    return TonemappingParameters{{static_cast<float>(method), 0.0F, 0.0F, 0.0F}, ToGpu(grading)};
}

// ---- The sky (C declaration 4.3 point 3; Design Invariant RD-30; RenderCommands.hpp's PassSkybox): the Engine's own
// vertex stage (one triangle over the viewport at the far plane) and fragment stage, by the target's colour space:
// bytes (tonemapped with the pass's curve and grading and encoded) or linear light. Its one texture the cube (t0 / s0);
// its parameters the camera's clip to view space by its columns, the rows of the cube's direction of a view direction,
// a float4 (lane 0 the brightness times the exposure, lane 1 the tonemapping method's value), the colour grading.
inline constexpr std::string_view kSkyboxVertexSource = "skybox.vert.hlsl";
inline constexpr std::string_view kSkyboxFragmentSource = "skybox.frag.hlsl";
inline constexpr std::string_view kSkyboxLinearFragmentSource = "skybox_linear.frag.hlsl";
// The sky's cube (t0 / s0 in space2) and its parameters (b0 in space3), as Skybox.hlsli declares them.
inline constexpr std::uint32_t kSkyboxCubeSlot = 0;
inline constexpr std::uint32_t kSkyboxParametersSlot = 0;
struct SkyboxParameters final {
    float viewFromClip[4][4];
    float cubeFromView[3][4];
    float brightnessTonemapping[4];
    GpuColorGrading grading;
};
static_assert(sizeof(SkyboxParameters) == 64 + 48 + 16 + sizeof(GpuColorGrading));
// worldFromView and lighting: the pass's the sky is drawn in (Pass3D's; the lighting's curve and grading).
[[nodiscard]] inline SkyboxParameters ToParameters(const PassSkybox& sky, const Math::Matrix4& worldFromView, const ViewLighting& lighting) noexcept {
    SkyboxParameters out{};
    for (std::size_t c = 0; c < 4; ++c) {
        for (std::size_t r = 0; r < 4; ++r) out.viewFromClip[c][r] = sky.viewFromClip.values[c * 4 + r];
    }
    // cubeFromView = rotation(cubeFromWorld) * worldFromView, its upper 3 x 3 (directions: no translation).
    RotationRows(Math::Multiply(Math::MakeRotation(sky.cubeFromWorld), worldFromView), out.cubeFromView);
    out.brightnessTonemapping[0] = sky.brightness;
    out.brightnessTonemapping[1] = static_cast<float>(lighting.tonemapping);
    out.grading = ToGpu(lighting.grading);
    return out;
}

// ---- The copy pass (render-pipeline D declaration 2.3 point 2; Compose.hpp's CopyPass): a full-screen fragment shader of
// the Engine's own, the output pass of a camera whose picture is bytes and has no FXAA (Msaa alone; Bevy's upscaling
// blit). Its one input is the camera's picture, read at the pass's own pixel (the picture is as large as the target), its
// texel written as it is; no parameters.
inline constexpr std::string_view kCopyFragmentSource = "copy.frag.hlsl";
inline constexpr std::uint32_t kCopyInputs = 1;

// ---- The linear output pass (D declaration 3.10 point 3; Compose.hpp's OutputPass): a full-screen fragment shader of
// the Engine's own, the output pass of a camera whose pictures are linear light (Hdr). Its one input is the camera's
// current picture, read at the pass's own pixel (the picture is as large as the target); no parameters. It writes the
// picture's colour clamped and sRGB-encoded, taken without its alpha and multiplied by it again, and that alpha.
inline constexpr std::string_view kOutputLinearFragmentSource = "output_linear.frag.hlsl";
inline constexpr std::uint32_t kOutputLinearInputs = 1;

// ---- The TAA pass (render-pipeline D declaration 3.3 points 7 and 9; Taa.hpp's CameraTaaPass): the Engine's full-screen
// shader taa.frag, Bevy's taa.wesl (bevy_anti_alias/src/taa, at 6a911653f). Its inputs: the camera's current picture,
// its history (the current picture again on a reset: not sampled), its prepass's motion (Rg16Float, uv units, Bevy's
// motion vectors) and its depth (the nearest). It writes the destination and the next history (two colour targets, the
// destination first; PassFullscreen::moreTargets). Its parameters: lane 0 1 on a reset (Bevy's RESET variant: the
// picture alone, its history started again), lane 1 1 for a picture of linear light (Bevy's TONEMAP: its colours are
// tonemapped by Reinhard luminance around the blend), lanes 2 and 3 0.
inline constexpr std::string_view kTaaFragmentSource = "taa.frag.hlsl";
inline constexpr std::uint32_t kTaaInputs = 4;
inline constexpr std::uint32_t kTaaTargets = 2;
struct TaaParameters final {
    float lanes[4];
};
static_assert(sizeof(TaaParameters) == 16);
[[nodiscard]] constexpr TaaParameters ToTaaParameters(const bool reset, const bool linear) noexcept {
    return TaaParameters{{reset ? 1.0F : 0.0F, linear ? 1.0F : 0.0F, 0.0F, 0.0F}};
}

// ---- The depth of field passes (render-pipeline G declaration 1.2 points 3 and 4; DepthOfField.hpp's
// CameraDepthOfFieldPasses): the Engine's full-screen shaders of Bevy's dof.wesl and gaussian_blur.wesl
// (bevy_post_process/src, at 6a911653f), one entry point a shader. Their inputs: the camera's current picture (read
// between its texels linearly), for the Bokeh second pass the auxiliary target its first pass wrote, and last the
// camera's depth (the nearest). The Bokeh first pass writes two targets, the destination first (the vertical blur) and
// the auxiliary one (it mixed with the first diagonal). All take DepthOfFieldParameters and blur the four channels of
// the premultiplied picture alike.
inline constexpr std::string_view kDepthOfFieldGaussianFragmentSource = "dof_gaussian.frag.hlsl";
inline constexpr std::uint32_t kDepthOfFieldGaussianInputs = 2;
inline constexpr std::string_view kDepthOfFieldBokehFirstFragmentSource = "dof_bokeh_first.frag.hlsl";
inline constexpr std::uint32_t kDepthOfFieldBokehFirstInputs = 2;
inline constexpr std::uint32_t kDepthOfFieldBokehFirstTargets = 2;
inline constexpr std::string_view kDepthOfFieldBokehSecondFragmentSource = "dof_bokeh_second.frag.hlsl";
inline constexpr std::uint32_t kDepthOfFieldBokehSecondInputs = 3;
struct DepthOfFieldParameters final {
    // ViewDepthOfField's focalDistance, cocScale, maxCircleOfConfusionDiameter, maxDepth (Bevy's DepthOfFieldParams).
    float lens[4];
    // ViewDepthOfField's zScale, zOffset, wScale, wOffset (a depth to the distance, and the clip w at a distance).
    float projection[4];
    // x, y: the Gaussian pass's direction in pixels ((1, 0) horizontal, (0, 1) vertical; 0 for the Bokeh ones); z, w: 0.
    float direction[4];
};
static_assert(sizeof(DepthOfFieldParameters) == 48);

// ---- The motion blur pass (render-pipeline G declaration 2.3 points 5 and 6; MotionBlur.hpp's CameraMotionBlurPass):
// the Engine's full-screen shader of Bevy's motion_blur.wesl (bevy_post_process/src/motion_blur, at 6a911653f). Its
// inputs: the camera's current picture (read between its texels linearly), its motion and its depth (each read at a
// texel's centre). It takes MotionBlurParameters.
inline constexpr std::string_view kMotionBlurFragmentSource = "motion_blur.frag.hlsl";
inline constexpr std::uint32_t kMotionBlurInputs = 3;
struct MotionBlurParameters final {
    // One float4 (Fullscreen.hlsli: float4 lanes only): MotionBlur's shutterAngle; its samples; the camera's frames since
    // its history started modulo 64 (CameraHistory::frame, the noise's frame: its pattern repeats every 64, Bevy's
    // interleaved_gradient_noise); 0. Samples and the frame are whole numbers a float holds exactly.
    float shutterAngle;
    float samples;
    float frame;
    float unused;
};
static_assert(sizeof(MotionBlurParameters) == 16);
[[nodiscard]] constexpr MotionBlurParameters ToMotionBlurParameters(const float shutterAngle, const std::uint32_t samples, const std::uint64_t frame) noexcept {
    return MotionBlurParameters{shutterAngle, static_cast<float>(samples), static_cast<float>(frame % 64U), 0.0F};
}

// ---- The FXAA pass (render-pipeline D declaration 2.3 point 4; Compose.hpp's FxaaPass): a full-screen fragment shader of
// the Engine's own (NVIDIA's FXAA 3.11 as Bevy's fxaa.wesl has it). Its one input is a picture of bytes as large as the
// target, read between its texels linearly; its parameters one float4: lane 0 the edge threshold, lane 1 the edge
// threshold minimum (Bevy's EDGE_THRESHOLD_MAX and EDGE_THRESHOLD_MIN, bevy_anti_alias/src/fxaa/fxaa.wesl:15-44), lane 2
// 1 when the picture is linear light (its luma the square root of the linear one, fxaa.wesl:60-61) and 0 when it is
// bytes (its luma of the bytes as they are), lane 3 zero. It writes the anti-aliased colour and alpha at the pixel.
inline constexpr std::string_view kFxaaFragmentSource = "fxaa.frag.hlsl";
inline constexpr std::uint32_t kFxaaInputs = 1;
struct FxaaParameters final {
    float lanes[4];
};
static_assert(sizeof(FxaaParameters) == 16);
// Fxaa::Sensitivity's values (1 Low to 5 Extreme) to the thresholds of fxaa.wesl; 0 for a value outside them.
[[nodiscard]] constexpr float FxaaEdgeThreshold(const std::uint8_t sensitivity) noexcept {
    constexpr float kThresholds[] = {0.250F, 0.166F, 0.125F, 0.063F, 0.031F};
    return sensitivity >= 1 && sensitivity <= 5 ? kThresholds[sensitivity - 1] : 0.0F;
}
[[nodiscard]] constexpr float FxaaEdgeThresholdMin(const std::uint8_t sensitivity) noexcept {
    constexpr float kThresholds[] = {0.0833F, 0.0625F, 0.0312F, 0.0156F, 0.0078F};
    return sensitivity >= 1 && sensitivity <= 5 ? kThresholds[sensitivity - 1] : 0.0F;
}
[[nodiscard]] constexpr FxaaParameters ToFxaaParameters(const std::uint8_t edgeThreshold, const std::uint8_t edgeThresholdMin,
                                                        const bool linear) noexcept {
    return FxaaParameters{{FxaaEdgeThreshold(edgeThreshold), FxaaEdgeThresholdMin(edgeThresholdMin), linear ? 1.0F : 0.0F, 0.0F}};
}

// ---- The bloom passes (render-pipeline D declaration 1.3 point 2; Bloom.hpp's BloomPasses): two full-screen fragment
// shaders of the Engine's own, Bevy's bloom.wesl (bevy_post_process/src/bloom, at 6a911653f) with its shader defs as
// parameters. Each has one input, read between its texels linearly and clamped at its edges (the backend's sampler, as
// Bevy's bloom sampler): the downsample's the camera's picture (its first pass) or the level above; the upsample's the
// level below. Both take BloomParameters. The downsample writes Bevy's 13-tap filter of its input and alpha 1; the
// upsample writes Bevy's 3x3 tent of its input times the blend factor, and the alpha its parameters give.
inline constexpr std::string_view kBloomDownsampleFragmentSource = "bloom_downsample.frag.hlsl";
inline constexpr std::uint32_t kBloomDownsampleInputs = 1;
inline constexpr std::string_view kBloomUpsampleFragmentSource = "bloom_upsample.frag.hlsl";
inline constexpr std::uint32_t kBloomUpsampleInputs = 1;
struct BloomParameters final {
    // Bevy's threshold_precomputations (settings.rs:236-247): the threshold, the threshold less its knee, twice the knee,
    // 0.25 / (knee + 0.00001); the knee the threshold times its softness clamped to 0..1.
    float threshold[4];
    // Where the downsample reads, as x, y, width, height in its input's uv: the first downsample the camera's viewport
    // over its target (Bevy's viewport, settings.rs:251-254); else 0, 0, 1, 1.
    float viewport[4];
    // x, y: Bloom::scale (the taps' spacing in the input's texels); z: the upsample's blend factor; w: the alpha the
    // upsample writes (the factor for EnergyConserving, 0 for Additive).
    float scaleBlend[4];
    // x: 1 for the first downsample (Bevy's FIRST_DOWNSAMPLE: Karis's average, the clamp); y: 1 when it takes the
    // threshold (USE_THRESHOLD: a threshold above 0, downsampling_pipeline.rs:156); z, w: 0.
    float flags[4];
};
static_assert(sizeof(BloomParameters) == 64);

// ---- The SSAO passes (C declaration 5.3 point 4; Prepass.hpp's SsaoPasses): three compute shaders of the Engine's own,
// Bevy's bevy_pbr/src/ssao ported (shaders/Ssao.hlsli), each run in groups of 8 x 8 threads and taking SsaoParameters
// at uniform slot 0. Their inputs (sampled, each by its target's filter) and outputs (storage) in order:
// - kSsaoPreprocessDepthSource: the camera's depth -> the depth chain's levels 0 to kSsaoDepthLevels - 1 (a group
//   covers kSsaoDepthGroupPixels x kSsaoDepthGroupPixels pixels of level 0);
// - kSsaoSource: the depth chain, the camera's normals -> the noisy occlusion, the depth differences (a thread a pixel);
// - kSsaoSpatialDenoiseSource: the noisy occlusion, the depth differences -> the camera's occlusion (a thread a pixel).
inline constexpr std::string_view kSsaoPreprocessDepthSource = "ssao_preprocess_depth.comp.hlsl";
inline constexpr std::string_view kSsaoSource = "ssao.comp.hlsl";
inline constexpr std::string_view kSsaoSpatialDenoiseSource = "ssao_spatial_denoise.comp.hlsl";
inline constexpr std::uint32_t kSsaoDepthLevels = 5;
inline constexpr std::uint32_t kSsaoDepthGroupPixels = 16;
inline constexpr std::uint32_t kSsaoGroupPixels = 8;
struct SsaoParameters final {
    // Clip to view space and world to view space, as Matrix4 stores them.
    float viewFromClip[16];
    float viewFromWorld[16];
    // x, y: the viewport's top-left pixel in the camera's target; z, w: its size.
    float viewport[4];
    // x, y: the viewport's size over the depth chain's; z, w: 0.
    float depthUvScale[4];
    // x: the radius; y: the constant object thickness; z: the camera's clipFromView[0][0]; w: the view-space
    // depth of its far plane without a nearClipPlane (what a pixel nothing is drawn on lies at).
    float settings[4];
    // x: the slices; y: the samples per slice side; z, w: 0.
    std::uint32_t counts[4];
};
static_assert(sizeof(SsaoParameters) == 192);

// A built-in material fragment shader's dithered variant by the plain one's name (ShaderName); empty: the name is none
// of the six (a shader of the game's own, or not a material's), which has no dithered variant here.
[[nodiscard]] constexpr std::string_view DitheredFragmentOf(const std::string_view name) noexcept {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 8> kDithered{{
        {kMesh3DFragmentSource, kMesh3DDitherFragmentSource},
        {kMesh3DLinearFragmentSource, kMesh3DLinearDitherFragmentSource},
        {kScreenTextureFragmentSource, kScreenTextureDitherFragmentSource},
        {kScreenTextureLinearFragmentSource, kScreenTextureLinearDitherFragmentSource},
        {kStandardFragmentSource, kStandardDitherFragmentSource},
        {kStandardLinearFragmentSource, kStandardLinearDitherFragmentSource},
        {kStandardUnlitFragmentSource, kStandardUnlitDitherFragmentSource},
        {kStandardUnlitLinearFragmentSource, kStandardUnlitLinearDitherFragmentSource},
    }};
    for (const auto& [plain, dithered] : kDithered) {
        if (ShaderName(plain) == name) return ShaderName(dithered);
    }
    return {};
}

} // namespace GYO::Engine::Render::ShaderAbi
