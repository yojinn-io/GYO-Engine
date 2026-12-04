#pragma once

// The C++ side of the passes' shader ABI (docs/architecture/target/v2/render.zh-Hant.md, section 4; Design Invariant
// RD-4). The HLSL side is shaders/Pass2D.hlsli, Mesh3D.hlsli, Fullscreen.hlsli, Tonemapping.hlsli and
// TonemappingMethods.h, Lighting.hlsli, Pbr.hlsli and LightingLimits.h; a backend binds what is written here. Both
// sides change together.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "engine/render/LightingLimits.h"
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

// Vertex input, buffer slot 1, one Instance3D per instance (big-map declaration section 16). A backend binds the pass's
// instances and a draw names its range by its first instance (first_instance), which instance-rate inputs follow on
// every GPU API; the shader reads its instance through these inputs alone and never through an instance id (whose base
// differs between GPU APIs). The world is four float4s at locations 2 to 5: Matrix4's four columns in storage order,
// which HLSL's float4x4 constructor takes as its rows (mul(float4(p, 1), M), as the uniforms).
inline constexpr std::uint32_t kMesh3DInstanceSlot = 1;
inline constexpr std::uint32_t kMesh3DInstanceStride = sizeof(Instance3D);
inline constexpr std::uint32_t kMesh3DWorldLocation = 2;      // float4 x kMesh3DWorldColumns, column c at location 2 + c
inline constexpr std::uint32_t kMesh3DWorldColumns = 4;
inline constexpr std::uint32_t kMesh3DColorLocation = 6;      // 4 bytes, normalized to 0..1
inline constexpr std::uint32_t kMesh3DWorldOffset = offsetof(Instance3D, world);
inline constexpr std::uint32_t kMesh3DColorOffset = offsetof(Instance3D, color);
static_assert(kMesh3DWorldOffset == 0 && kMesh3DColorOffset == 64 && kMesh3DInstanceStride == 68);

// Vertex uniform slot 0: the pass's clipFromWorld, Matrix4's 16 floats in order (the HLSL side declares row_major
// float4x4 and computes mul(mul(float4(p, 1), world), clipFromWorld), engine/core/math's Matrix4.hpp).
inline constexpr std::uint32_t kMesh3DViewUniformSlot = 0;
struct Mesh3DViewUniform final {
    float values[16];
};
static_assert(sizeof(Mesh3DViewUniform) == 64);
[[nodiscard]] inline Mesh3DViewUniform ToUniform(const Math::Matrix4& clipFromWorld) noexcept {
    Mesh3DViewUniform u{};
    for (std::size_t i = 0; i < 16; ++i) u.values[i] = clipFromWorld.values[i];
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

// ---- The lights a lit material reads (render-pipeline declaration 19.3 point 6; Design Invariant RD-17; the C++ side
// of shaders/Lighting.hlsli). Two fragment storage buffers after the material's sampled textures (SDL_GPU puts storage
// buffers after the sampled textures in t[n], space2: SDL_gpu.h:2696-2697), so their registers are t[the material's
// texture count + slot]: slot kLightingViewSlot the view, one GpuView (the camera's position, exposure and tonemapping
// curve, and the lights' header: the ambient light, the counts, the directional lights; the user's Q-B4-4, one buffer
// for the view where Bevy binds its ViewUniform and its Lights apart), slot kLightingPointsSlot the point and spot
// lights (GpuPointLight, points first). A shader
// declares none (it is not lit), the first, or both (LightingStorageBuffersAccepted): a backend binds what it declares
// and asserts the rest (a Programmer Error). The one rule for every lit shader, the Engine's and a game's.
inline constexpr std::uint32_t kLightingViewSlot = 0;
inline constexpr std::uint32_t kLightingPointsSlot = 1;
// The lights one view holds at most (Bevy's MAX_DIRECTIONAL_LIGHTS, bevy_pbr/src/render/light.rs:236; its clusterable
// objects have no such limit with storage buffers, 204 without, bevy_pbr/src/cluster/mod.rs:31): the rest are left
// out and counted (MeshRenderStatus::LightsDropped).
inline constexpr std::uint32_t kMaxDirectionalLights = GYO_MAX_DIRECTIONAL_LIGHTS;
inline constexpr std::uint32_t kMaxPointLights = GYO_MAX_POINT_LIGHTS;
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
    if (shader.samplers != textures) return "the shader samples another number of textures than the material has";
    if (!MaterialUniformBuffersAccepted(shader.uniformBuffers, parameterBytes != 0, linear)) {
        return "the shader declares uniforms other than the parameters' (and, on a linear target, the linear colour's)";
    }
    if (parameterBytes % 16 != 0) return "the parameters are not float4 lanes (a multiple of 16 bytes)";
    if (linear && shader.uniformBuffers > MaterialParameterBuffers(parameterBytes != 0) && textures > kMaterialLinearTexturesAtMost) {
        return "more than four textures for the linear colour uniform's lanes (a linear variant that declares it)";
    }
    return nullptr;
}

// float4 lanes, as the HLSL structs (StructuredBuffer elements: 16-byte lanes on every backend).
struct GpuDirectionalLight final {
    float towardLight[4];
    float colour[4];
};
static_assert(sizeof(GpuDirectionalLight) == 32);
struct GpuView final {
    // x, y, z the camera's position, w its exposure.
    float cameraPositionExposure[4];
    // x, y, z the ambient light; w 0.
    float ambient[4];
    // x the directional lights, y the point and spot lights, z the tonemapping method, w 0.
    std::uint32_t counts[4];
    GpuDirectionalLight directional[kMaxDirectionalLights];
};
static_assert(sizeof(GpuView) == 48 + 32 * kMaxDirectionalLights);
struct GpuPointLight final {
    // x, y, z the position, w 1 / range^2.
    float positionInverseSquareRange[4];
    float colour[4];
    // x, y, z the direction it shines along, w the cone's scale.
    float spotDirectionScale[4];
    // x the cone's offset; y, z, w 0.
    float spotOffset[4];
};
static_assert(sizeof(GpuPointLight) == 64);
// A view's lighting as its first buffer holds it (at most kMaxDirectionalLights directional lights: the view holds no
// more, ViewLighting).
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
    for (std::size_t i = 0; i < directional; ++i) {
        const ViewDirectionalLight& d = lighting.directional[i];
        out.directional[i] = GpuDirectionalLight{{d.towardLight.x, d.towardLight.y, d.towardLight.z, 0.0F}, {d.colour.x, d.colour.y, d.colour.z, 0.0F}};
    }
    return out;
}
[[nodiscard]] inline GpuPointLight ToGpu(const ViewPointLight& light) noexcept {
    return GpuPointLight{{light.position.x, light.position.y, light.position.z, light.inverseSquareRange},
                         {light.colour.x, light.colour.y, light.colour.z, 0.0F},
                         {light.spotDirection.x, light.spotDirection.y, light.spotDirection.z, light.spotScale},
                         {light.spotOffset, 0.0F, 0.0F, 0.0F}};
}

// ---- The built-in PBR material (render-pipeline declaration 19.3 point 4; Design Invariant RD-18; StandardMaterial.hpp):
// its fragment shaders, lit (encoded: tonemapped and encoded in the shader, linear: linear light for the tonemapping
// pass) and unlit (StandardMaterial::unlit), its four textures in this order at sampler slots 0 to 3, its parameters
// at fragment uniform slot 0. Lit, it reads both lighting buffers (t4, t5); unlit, none, and its base colour texture
// alone. None declares LinearColourUniform: its textures' formats say how they sample.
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
    // culling: the back face's normal turned round); w 0.
    float flags[4];
};
static_assert(sizeof(StandardMaterialParameters) == 64);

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
    if (shader.samplers != inputs) return "the shader samples another number of inputs than the pass has";
    if ((parameterBytes != 0) != (shader.uniformBuffers != 0) || shader.uniformBuffers > kFullscreenFragmentUniformBuffersAtMost) {
        return "the shader declares uniforms other than the pass's parameters'";
    }
    if (parameterBytes % 16 != 0) return "the parameters are not float4 lanes (a multiple of 16 bytes)";
    return nullptr;
}

// ---- A game's shader (render-pipeline declaration 18; ShaderData.hpp has its file's layout). One source compiled once
// for each variant: the linear one with kLinearVariantDefine defined as 1. Its parameters are the one cbuffer at b0,
// space3 other than the Engine's linear colour uniform (LinearColour.hlsli's cbuffer kLinearColourBlock).
inline constexpr std::string_view kLinearVariantDefine = "GYO_TARGET_LINEAR";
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
// picture is as large as the target); its parameters one float4, lane 0 the method's value (TonemappingMethods.h, the
// one list both sides take), lanes 1 to 3 zero. It writes the curve's result, clamped and sRGB-encoded, and the
// picture's alpha.
inline constexpr std::string_view kTonemappingFragmentSource = "tonemapping.frag.hlsl";
inline constexpr std::uint32_t kTonemappingInputs = 1;
struct TonemappingParameters final {
    float lanes[4];
};
static_assert(sizeof(TonemappingParameters) == 16);
[[nodiscard]] constexpr TonemappingParameters ToParameters(const std::uint8_t method) noexcept {
    return TonemappingParameters{{static_cast<float>(method), 0.0F, 0.0F, 0.0F}};
}

} // namespace GYO::Engine::Render::ShaderAbi
