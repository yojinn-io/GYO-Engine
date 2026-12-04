#ifndef GYO_RENDER_VIEW_TEXTURES_INCLUDED
#define GYO_RENDER_VIEW_TEXTURES_INCLUDED
// The view's textures a lit material samples after its own (C declaration 1.2 point 1; the C++ side is
// include/engine/render/ShaderAbi.hpp's kViewTextures, Design Invariant RD-4). A shader says which it reads: it defines
// GYO_MATERIAL_TEXTURES (its own texture count, a number from 0 to 11) and a flag for each it reads, then includes this
// before Lighting.hlsli (and Shadows.hlsli, Pbr.hlsli after them):
//   GYO_VIEW_SHADOWS            slot 0, the directional (and, C2, spot) lights' shadows
//   GYO_VIEW_POINT_SHADOWS      slot 1, the point lights' shadows (C2)
//   GYO_VIEW_ENVIRONMENT        slots 2 and 3, the environment's diffuse and specular light (C3)
//   GYO_VIEW_AMBIENT_OCCLUSION  slot 4, the ambient occlusion (C4)
// This declares those slots, under their names (ShaderAbi.hpp's kViewTextureNames), at the registers after the
// material's textures in slot order with no gap, and defines GYO_LIGHTING_VIEW_REGISTER and
// GYO_LIGHTING_POINTS_REGISTER right after them (HLSL's preprocessor can compare numbers but cannot write t[n + 1], so
// it picks each register from a list). The shader tool records the slots the compiled shader reads, by their names; it
// refuses a shader that declares a slot and does not read it (the shader compiler drops it, and the lights' buffers
// would then sit past a gap). The backend binds the view's texture, or its fallback where the view has none: an array of
// one layer and a cube array cleared to far, black cubes, a white texture.
#include "../include/engine/render/LightingLimits.h"

#ifndef GYO_MATERIAL_TEXTURES
#error "a shader that samples the view's textures defines GYO_MATERIAL_TEXTURES (its own texture count) before it includes ViewTextures.hlsli"
#endif

// Each flag as a number: 1 when the shader reads the slot (or slots).
#ifdef GYO_VIEW_SHADOWS
#define GYO_VIEW_SHADOWS_READ 1
#else
#define GYO_VIEW_SHADOWS_READ 0
#endif
#ifdef GYO_VIEW_POINT_SHADOWS
#define GYO_VIEW_POINT_SHADOWS_READ 1
#else
#define GYO_VIEW_POINT_SHADOWS_READ 0
#endif
#ifdef GYO_VIEW_ENVIRONMENT
#define GYO_VIEW_ENVIRONMENT_READ 1
#else
#define GYO_VIEW_ENVIRONMENT_READ 0
#endif
#ifdef GYO_VIEW_AMBIENT_OCCLUSION
#define GYO_VIEW_AMBIENT_OCCLUSION_READ 1
#else
#define GYO_VIEW_AMBIENT_OCCLUSION_READ 0
#endif

// The registers after the material's textures: GYO_VIEW_R<k>_T and _S are t and s[GYO_MATERIAL_TEXTURES + k].
#if GYO_MATERIAL_TEXTURES == 0
#define GYO_VIEW_R0_T t0
#define GYO_VIEW_R0_S s0
#define GYO_VIEW_R1_T t1
#define GYO_VIEW_R1_S s1
#define GYO_VIEW_R2_T t2
#define GYO_VIEW_R2_S s2
#define GYO_VIEW_R3_T t3
#define GYO_VIEW_R3_S s3
#define GYO_VIEW_R4_T t4
#define GYO_VIEW_R4_S s4
#define GYO_VIEW_R5_T t5
#define GYO_VIEW_R5_S s5
#define GYO_VIEW_R6_T t6
#define GYO_VIEW_R6_S s6
#elif GYO_MATERIAL_TEXTURES == 1
#define GYO_VIEW_R0_T t1
#define GYO_VIEW_R0_S s1
#define GYO_VIEW_R1_T t2
#define GYO_VIEW_R1_S s2
#define GYO_VIEW_R2_T t3
#define GYO_VIEW_R2_S s3
#define GYO_VIEW_R3_T t4
#define GYO_VIEW_R3_S s4
#define GYO_VIEW_R4_T t5
#define GYO_VIEW_R4_S s5
#define GYO_VIEW_R5_T t6
#define GYO_VIEW_R5_S s6
#define GYO_VIEW_R6_T t7
#define GYO_VIEW_R6_S s7
#elif GYO_MATERIAL_TEXTURES == 2
#define GYO_VIEW_R0_T t2
#define GYO_VIEW_R0_S s2
#define GYO_VIEW_R1_T t3
#define GYO_VIEW_R1_S s3
#define GYO_VIEW_R2_T t4
#define GYO_VIEW_R2_S s4
#define GYO_VIEW_R3_T t5
#define GYO_VIEW_R3_S s5
#define GYO_VIEW_R4_T t6
#define GYO_VIEW_R4_S s6
#define GYO_VIEW_R5_T t7
#define GYO_VIEW_R5_S s7
#define GYO_VIEW_R6_T t8
#define GYO_VIEW_R6_S s8
#elif GYO_MATERIAL_TEXTURES == 3
#define GYO_VIEW_R0_T t3
#define GYO_VIEW_R0_S s3
#define GYO_VIEW_R1_T t4
#define GYO_VIEW_R1_S s4
#define GYO_VIEW_R2_T t5
#define GYO_VIEW_R2_S s5
#define GYO_VIEW_R3_T t6
#define GYO_VIEW_R3_S s6
#define GYO_VIEW_R4_T t7
#define GYO_VIEW_R4_S s7
#define GYO_VIEW_R5_T t8
#define GYO_VIEW_R5_S s8
#define GYO_VIEW_R6_T t9
#define GYO_VIEW_R6_S s9
#elif GYO_MATERIAL_TEXTURES == 4
#define GYO_VIEW_R0_T t4
#define GYO_VIEW_R0_S s4
#define GYO_VIEW_R1_T t5
#define GYO_VIEW_R1_S s5
#define GYO_VIEW_R2_T t6
#define GYO_VIEW_R2_S s6
#define GYO_VIEW_R3_T t7
#define GYO_VIEW_R3_S s7
#define GYO_VIEW_R4_T t8
#define GYO_VIEW_R4_S s8
#define GYO_VIEW_R5_T t9
#define GYO_VIEW_R5_S s9
#define GYO_VIEW_R6_T t10
#define GYO_VIEW_R6_S s10
#elif GYO_MATERIAL_TEXTURES == 5
#define GYO_VIEW_R0_T t5
#define GYO_VIEW_R0_S s5
#define GYO_VIEW_R1_T t6
#define GYO_VIEW_R1_S s6
#define GYO_VIEW_R2_T t7
#define GYO_VIEW_R2_S s7
#define GYO_VIEW_R3_T t8
#define GYO_VIEW_R3_S s8
#define GYO_VIEW_R4_T t9
#define GYO_VIEW_R4_S s9
#define GYO_VIEW_R5_T t10
#define GYO_VIEW_R5_S s10
#define GYO_VIEW_R6_T t11
#define GYO_VIEW_R6_S s11
#elif GYO_MATERIAL_TEXTURES == 6
#define GYO_VIEW_R0_T t6
#define GYO_VIEW_R0_S s6
#define GYO_VIEW_R1_T t7
#define GYO_VIEW_R1_S s7
#define GYO_VIEW_R2_T t8
#define GYO_VIEW_R2_S s8
#define GYO_VIEW_R3_T t9
#define GYO_VIEW_R3_S s9
#define GYO_VIEW_R4_T t10
#define GYO_VIEW_R4_S s10
#define GYO_VIEW_R5_T t11
#define GYO_VIEW_R5_S s11
#define GYO_VIEW_R6_T t12
#define GYO_VIEW_R6_S s12
#elif GYO_MATERIAL_TEXTURES == 7
#define GYO_VIEW_R0_T t7
#define GYO_VIEW_R0_S s7
#define GYO_VIEW_R1_T t8
#define GYO_VIEW_R1_S s8
#define GYO_VIEW_R2_T t9
#define GYO_VIEW_R2_S s9
#define GYO_VIEW_R3_T t10
#define GYO_VIEW_R3_S s10
#define GYO_VIEW_R4_T t11
#define GYO_VIEW_R4_S s11
#define GYO_VIEW_R5_T t12
#define GYO_VIEW_R5_S s12
#define GYO_VIEW_R6_T t13
#define GYO_VIEW_R6_S s13
#elif GYO_MATERIAL_TEXTURES == 8
#define GYO_VIEW_R0_T t8
#define GYO_VIEW_R0_S s8
#define GYO_VIEW_R1_T t9
#define GYO_VIEW_R1_S s9
#define GYO_VIEW_R2_T t10
#define GYO_VIEW_R2_S s10
#define GYO_VIEW_R3_T t11
#define GYO_VIEW_R3_S s11
#define GYO_VIEW_R4_T t12
#define GYO_VIEW_R4_S s12
#define GYO_VIEW_R5_T t13
#define GYO_VIEW_R5_S s13
#define GYO_VIEW_R6_T t14
#define GYO_VIEW_R6_S s14
#elif GYO_MATERIAL_TEXTURES == 9
#define GYO_VIEW_R0_T t9
#define GYO_VIEW_R0_S s9
#define GYO_VIEW_R1_T t10
#define GYO_VIEW_R1_S s10
#define GYO_VIEW_R2_T t11
#define GYO_VIEW_R2_S s11
#define GYO_VIEW_R3_T t12
#define GYO_VIEW_R3_S s12
#define GYO_VIEW_R4_T t13
#define GYO_VIEW_R4_S s13
#define GYO_VIEW_R5_T t14
#define GYO_VIEW_R5_S s14
#define GYO_VIEW_R6_T t15
#define GYO_VIEW_R6_S s15
#elif GYO_MATERIAL_TEXTURES == 10
#define GYO_VIEW_R0_T t10
#define GYO_VIEW_R0_S s10
#define GYO_VIEW_R1_T t11
#define GYO_VIEW_R1_S s11
#define GYO_VIEW_R2_T t12
#define GYO_VIEW_R2_S s12
#define GYO_VIEW_R3_T t13
#define GYO_VIEW_R3_S s13
#define GYO_VIEW_R4_T t14
#define GYO_VIEW_R4_S s14
#define GYO_VIEW_R5_T t15
#define GYO_VIEW_R5_S s15
#define GYO_VIEW_R6_T t16
#define GYO_VIEW_R6_S s16
#elif GYO_MATERIAL_TEXTURES == 11
#define GYO_VIEW_R0_T t11
#define GYO_VIEW_R0_S s11
#define GYO_VIEW_R1_T t12
#define GYO_VIEW_R1_S s12
#define GYO_VIEW_R2_T t13
#define GYO_VIEW_R2_S s13
#define GYO_VIEW_R3_T t14
#define GYO_VIEW_R3_S s14
#define GYO_VIEW_R4_T t15
#define GYO_VIEW_R4_S s15
#define GYO_VIEW_R5_T t16
#define GYO_VIEW_R5_S s16
#define GYO_VIEW_R6_T t17
#define GYO_VIEW_R6_S s17
#else
#error "GYO_MATERIAL_TEXTURES is not a number from 0 to 11 (a stage samples 16 textures at most)"
#endif

// Where each slot read, and the lights' buffers, fall among those registers: after the slots read before them.
#define GYO_VIEW_POINT_SHADOWS_AT (GYO_VIEW_SHADOWS_READ)
#define GYO_VIEW_ENVIRONMENT_AT (GYO_VIEW_POINT_SHADOWS_AT + GYO_VIEW_POINT_SHADOWS_READ)
#define GYO_VIEW_AMBIENT_OCCLUSION_AT (GYO_VIEW_ENVIRONMENT_AT + 2 * GYO_VIEW_ENVIRONMENT_READ)
#define GYO_VIEW_LIGHTS_AT (GYO_VIEW_AMBIENT_OCCLUSION_AT + GYO_VIEW_AMBIENT_OCCLUSION_READ)

// Slot 0: the directional (and, C2, spot) lights' shadows, compared LESS_OR_EQUAL (1 where the reference is no farther
// than the stored depth).
#ifdef GYO_VIEW_SHADOWS
Texture2DArray<float> viewShadows : register(GYO_VIEW_R0_T, space2);
SamplerComparisonState viewShadowsSampler : register(GYO_VIEW_R0_S, space2);
#endif
// Slot 1: the point lights' shadows (C2), compared as slot 0.
#ifdef GYO_VIEW_POINT_SHADOWS
#if GYO_VIEW_POINT_SHADOWS_AT == 0
#define GYO_VIEW_POINT_SHADOWS_T GYO_VIEW_R0_T
#define GYO_VIEW_POINT_SHADOWS_S GYO_VIEW_R0_S
#elif GYO_VIEW_POINT_SHADOWS_AT == 1
#define GYO_VIEW_POINT_SHADOWS_T GYO_VIEW_R1_T
#define GYO_VIEW_POINT_SHADOWS_S GYO_VIEW_R1_S
#endif
TextureCubeArray<float> viewPointShadows : register(GYO_VIEW_POINT_SHADOWS_T, space2);
SamplerComparisonState viewPointShadowsSampler : register(GYO_VIEW_POINT_SHADOWS_S, space2);
#endif
// Slots 2 and 3: the environment's diffuse and specular light (C3).
#ifdef GYO_VIEW_ENVIRONMENT
#if GYO_VIEW_ENVIRONMENT_AT == 0
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T GYO_VIEW_R0_T
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S GYO_VIEW_R0_S
#elif GYO_VIEW_ENVIRONMENT_AT == 1
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T GYO_VIEW_R1_T
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S GYO_VIEW_R1_S
#elif GYO_VIEW_ENVIRONMENT_AT == 2
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T GYO_VIEW_R2_T
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S GYO_VIEW_R2_S
#endif
#if (GYO_VIEW_ENVIRONMENT_AT + 1) == 1
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T GYO_VIEW_R1_T
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S GYO_VIEW_R1_S
#elif (GYO_VIEW_ENVIRONMENT_AT + 1) == 2
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T GYO_VIEW_R2_T
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S GYO_VIEW_R2_S
#elif (GYO_VIEW_ENVIRONMENT_AT + 1) == 3
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T GYO_VIEW_R3_T
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S GYO_VIEW_R3_S
#endif
TextureCube<float4> viewEnvironmentDiffuse : register(GYO_VIEW_ENVIRONMENT_DIFFUSE_T, space2);
SamplerState viewEnvironmentDiffuseSampler : register(GYO_VIEW_ENVIRONMENT_DIFFUSE_S, space2);
TextureCube<float4> viewEnvironmentSpecular : register(GYO_VIEW_ENVIRONMENT_SPECULAR_T, space2);
SamplerState viewEnvironmentSpecularSampler : register(GYO_VIEW_ENVIRONMENT_SPECULAR_S, space2);
#endif
// Slot 4: the ambient occlusion (C4), one value per pixel of the view's target.
#ifdef GYO_VIEW_AMBIENT_OCCLUSION
#if GYO_VIEW_AMBIENT_OCCLUSION_AT == 0
#define GYO_VIEW_AMBIENT_OCCLUSION_T GYO_VIEW_R0_T
#define GYO_VIEW_AMBIENT_OCCLUSION_S GYO_VIEW_R0_S
#elif GYO_VIEW_AMBIENT_OCCLUSION_AT == 1
#define GYO_VIEW_AMBIENT_OCCLUSION_T GYO_VIEW_R1_T
#define GYO_VIEW_AMBIENT_OCCLUSION_S GYO_VIEW_R1_S
#elif GYO_VIEW_AMBIENT_OCCLUSION_AT == 2
#define GYO_VIEW_AMBIENT_OCCLUSION_T GYO_VIEW_R2_T
#define GYO_VIEW_AMBIENT_OCCLUSION_S GYO_VIEW_R2_S
#elif GYO_VIEW_AMBIENT_OCCLUSION_AT == 3
#define GYO_VIEW_AMBIENT_OCCLUSION_T GYO_VIEW_R3_T
#define GYO_VIEW_AMBIENT_OCCLUSION_S GYO_VIEW_R3_S
#elif GYO_VIEW_AMBIENT_OCCLUSION_AT == 4
#define GYO_VIEW_AMBIENT_OCCLUSION_T GYO_VIEW_R4_T
#define GYO_VIEW_AMBIENT_OCCLUSION_S GYO_VIEW_R4_S
#endif
Texture2D<float> viewAmbientOcclusion : register(GYO_VIEW_AMBIENT_OCCLUSION_T, space2);
SamplerState viewAmbientOcclusionSampler : register(GYO_VIEW_AMBIENT_OCCLUSION_S, space2);
#endif
// The lights' two buffers (Lighting.hlsli), right after the slots read.
#if GYO_VIEW_LIGHTS_AT == 0
#define GYO_LIGHTING_VIEW_REGISTER GYO_VIEW_R0_T
#elif GYO_VIEW_LIGHTS_AT == 1
#define GYO_LIGHTING_VIEW_REGISTER GYO_VIEW_R1_T
#elif GYO_VIEW_LIGHTS_AT == 2
#define GYO_LIGHTING_VIEW_REGISTER GYO_VIEW_R2_T
#elif GYO_VIEW_LIGHTS_AT == 3
#define GYO_LIGHTING_VIEW_REGISTER GYO_VIEW_R3_T
#elif GYO_VIEW_LIGHTS_AT == 4
#define GYO_LIGHTING_VIEW_REGISTER GYO_VIEW_R4_T
#elif GYO_VIEW_LIGHTS_AT == 5
#define GYO_LIGHTING_VIEW_REGISTER GYO_VIEW_R5_T
#endif
#if (GYO_VIEW_LIGHTS_AT + 1) == 1
#define GYO_LIGHTING_POINTS_REGISTER GYO_VIEW_R1_T
#elif (GYO_VIEW_LIGHTS_AT + 1) == 2
#define GYO_LIGHTING_POINTS_REGISTER GYO_VIEW_R2_T
#elif (GYO_VIEW_LIGHTS_AT + 1) == 3
#define GYO_LIGHTING_POINTS_REGISTER GYO_VIEW_R3_T
#elif (GYO_VIEW_LIGHTS_AT + 1) == 4
#define GYO_LIGHTING_POINTS_REGISTER GYO_VIEW_R4_T
#elif (GYO_VIEW_LIGHTS_AT + 1) == 5
#define GYO_LIGHTING_POINTS_REGISTER GYO_VIEW_R5_T
#elif (GYO_VIEW_LIGHTS_AT + 1) == 6
#define GYO_LIGHTING_POINTS_REGISTER GYO_VIEW_R6_T
#endif
#endif
