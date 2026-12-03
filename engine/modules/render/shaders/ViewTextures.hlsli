#ifndef GYO_RENDER_VIEW_TEXTURES_INCLUDED
#define GYO_RENDER_VIEW_TEXTURES_INCLUDED
// The shader samples the view's textures: Pbr.hlsli's PbrLight then shadows and occludes with them (Shadows.hlsli's
// functions, which such a shader includes before Pbr.hlsli).
#define GYO_SAMPLES_VIEW_TEXTURES 1
// The view's textures a lit material samples after its own (C declaration 1.2 point 1; the C++ side is
// include/engine/render/ShaderAbi.hpp's kViewTextures, Design Invariant RD-4): five textures and samplers at the slots
// after the material's, then the lights' two buffers. A shader that samples them defines GYO_MATERIAL_TEXTURES (its own
// texture count, a number from 0 to 11) and includes this before Lighting.hlsli: this picks every register (HLSL's
// preprocessor can compare numbers but cannot write t[n + 1]) and defines GYO_LIGHTING_VIEW_REGISTER and
// GYO_LIGHTING_POINTS_REGISTER after them. A shader declares all five or none, and reads all five it declares (the
// shader compiler drops what is not read, and the counts are the ABI); the backend binds its fallbacks where the view
// has none: an array of one layer and a cube array cleared to far, black cubes, a white texture.
#include "../include/engine/render/LightingLimits.h"

#ifndef GYO_MATERIAL_TEXTURES
#error "a shader that samples the view's textures defines GYO_MATERIAL_TEXTURES (its own texture count) before it includes ViewTextures.hlsli"
#endif

#if GYO_MATERIAL_TEXTURES == 0
#define GYO_VIEW_SHADOWS_T t0
#define GYO_VIEW_SHADOWS_S s0
#define GYO_VIEW_POINT_SHADOWS_T t1
#define GYO_VIEW_POINT_SHADOWS_S s1
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t2
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s2
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t3
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s3
#define GYO_VIEW_AMBIENT_OCCLUSION_T t4
#define GYO_VIEW_AMBIENT_OCCLUSION_S s4
#define GYO_LIGHTING_VIEW_REGISTER t5
#define GYO_LIGHTING_POINTS_REGISTER t6
#elif GYO_MATERIAL_TEXTURES == 1
#define GYO_VIEW_SHADOWS_T t1
#define GYO_VIEW_SHADOWS_S s1
#define GYO_VIEW_POINT_SHADOWS_T t2
#define GYO_VIEW_POINT_SHADOWS_S s2
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t3
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s3
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t4
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s4
#define GYO_VIEW_AMBIENT_OCCLUSION_T t5
#define GYO_VIEW_AMBIENT_OCCLUSION_S s5
#define GYO_LIGHTING_VIEW_REGISTER t6
#define GYO_LIGHTING_POINTS_REGISTER t7
#elif GYO_MATERIAL_TEXTURES == 2
#define GYO_VIEW_SHADOWS_T t2
#define GYO_VIEW_SHADOWS_S s2
#define GYO_VIEW_POINT_SHADOWS_T t3
#define GYO_VIEW_POINT_SHADOWS_S s3
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t4
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s4
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t5
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s5
#define GYO_VIEW_AMBIENT_OCCLUSION_T t6
#define GYO_VIEW_AMBIENT_OCCLUSION_S s6
#define GYO_LIGHTING_VIEW_REGISTER t7
#define GYO_LIGHTING_POINTS_REGISTER t8
#elif GYO_MATERIAL_TEXTURES == 3
#define GYO_VIEW_SHADOWS_T t3
#define GYO_VIEW_SHADOWS_S s3
#define GYO_VIEW_POINT_SHADOWS_T t4
#define GYO_VIEW_POINT_SHADOWS_S s4
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t5
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s5
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t6
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s6
#define GYO_VIEW_AMBIENT_OCCLUSION_T t7
#define GYO_VIEW_AMBIENT_OCCLUSION_S s7
#define GYO_LIGHTING_VIEW_REGISTER t8
#define GYO_LIGHTING_POINTS_REGISTER t9
#elif GYO_MATERIAL_TEXTURES == 4
#define GYO_VIEW_SHADOWS_T t4
#define GYO_VIEW_SHADOWS_S s4
#define GYO_VIEW_POINT_SHADOWS_T t5
#define GYO_VIEW_POINT_SHADOWS_S s5
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t6
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s6
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t7
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s7
#define GYO_VIEW_AMBIENT_OCCLUSION_T t8
#define GYO_VIEW_AMBIENT_OCCLUSION_S s8
#define GYO_LIGHTING_VIEW_REGISTER t9
#define GYO_LIGHTING_POINTS_REGISTER t10
#elif GYO_MATERIAL_TEXTURES == 5
#define GYO_VIEW_SHADOWS_T t5
#define GYO_VIEW_SHADOWS_S s5
#define GYO_VIEW_POINT_SHADOWS_T t6
#define GYO_VIEW_POINT_SHADOWS_S s6
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t7
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s7
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t8
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s8
#define GYO_VIEW_AMBIENT_OCCLUSION_T t9
#define GYO_VIEW_AMBIENT_OCCLUSION_S s9
#define GYO_LIGHTING_VIEW_REGISTER t10
#define GYO_LIGHTING_POINTS_REGISTER t11
#elif GYO_MATERIAL_TEXTURES == 6
#define GYO_VIEW_SHADOWS_T t6
#define GYO_VIEW_SHADOWS_S s6
#define GYO_VIEW_POINT_SHADOWS_T t7
#define GYO_VIEW_POINT_SHADOWS_S s7
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t8
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s8
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t9
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s9
#define GYO_VIEW_AMBIENT_OCCLUSION_T t10
#define GYO_VIEW_AMBIENT_OCCLUSION_S s10
#define GYO_LIGHTING_VIEW_REGISTER t11
#define GYO_LIGHTING_POINTS_REGISTER t12
#elif GYO_MATERIAL_TEXTURES == 7
#define GYO_VIEW_SHADOWS_T t7
#define GYO_VIEW_SHADOWS_S s7
#define GYO_VIEW_POINT_SHADOWS_T t8
#define GYO_VIEW_POINT_SHADOWS_S s8
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t9
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s9
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t10
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s10
#define GYO_VIEW_AMBIENT_OCCLUSION_T t11
#define GYO_VIEW_AMBIENT_OCCLUSION_S s11
#define GYO_LIGHTING_VIEW_REGISTER t12
#define GYO_LIGHTING_POINTS_REGISTER t13
#elif GYO_MATERIAL_TEXTURES == 8
#define GYO_VIEW_SHADOWS_T t8
#define GYO_VIEW_SHADOWS_S s8
#define GYO_VIEW_POINT_SHADOWS_T t9
#define GYO_VIEW_POINT_SHADOWS_S s9
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t10
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s10
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t11
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s11
#define GYO_VIEW_AMBIENT_OCCLUSION_T t12
#define GYO_VIEW_AMBIENT_OCCLUSION_S s12
#define GYO_LIGHTING_VIEW_REGISTER t13
#define GYO_LIGHTING_POINTS_REGISTER t14
#elif GYO_MATERIAL_TEXTURES == 9
#define GYO_VIEW_SHADOWS_T t9
#define GYO_VIEW_SHADOWS_S s9
#define GYO_VIEW_POINT_SHADOWS_T t10
#define GYO_VIEW_POINT_SHADOWS_S s10
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t11
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s11
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t12
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s12
#define GYO_VIEW_AMBIENT_OCCLUSION_T t13
#define GYO_VIEW_AMBIENT_OCCLUSION_S s13
#define GYO_LIGHTING_VIEW_REGISTER t14
#define GYO_LIGHTING_POINTS_REGISTER t15
#elif GYO_MATERIAL_TEXTURES == 10
#define GYO_VIEW_SHADOWS_T t10
#define GYO_VIEW_SHADOWS_S s10
#define GYO_VIEW_POINT_SHADOWS_T t11
#define GYO_VIEW_POINT_SHADOWS_S s11
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t12
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s12
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t13
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s13
#define GYO_VIEW_AMBIENT_OCCLUSION_T t14
#define GYO_VIEW_AMBIENT_OCCLUSION_S s14
#define GYO_LIGHTING_VIEW_REGISTER t15
#define GYO_LIGHTING_POINTS_REGISTER t16
#elif GYO_MATERIAL_TEXTURES == 11
#define GYO_VIEW_SHADOWS_T t11
#define GYO_VIEW_SHADOWS_S s11
#define GYO_VIEW_POINT_SHADOWS_T t12
#define GYO_VIEW_POINT_SHADOWS_S s12
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_T t13
#define GYO_VIEW_ENVIRONMENT_DIFFUSE_S s13
#define GYO_VIEW_ENVIRONMENT_SPECULAR_T t14
#define GYO_VIEW_ENVIRONMENT_SPECULAR_S s14
#define GYO_VIEW_AMBIENT_OCCLUSION_T t15
#define GYO_VIEW_AMBIENT_OCCLUSION_S s15
#define GYO_LIGHTING_VIEW_REGISTER t16
#define GYO_LIGHTING_POINTS_REGISTER t17
#else
#error "GYO_MATERIAL_TEXTURES is not a number from 0 to 11 (a stage samples 16 textures at most)"
#endif

// Slot 0: the directional (and, C2, spot) lights' shadows, compared LESS_OR_EQUAL (1 where the reference is no farther
// than the stored depth).
Texture2DArray<float> viewShadows : register(GYO_VIEW_SHADOWS_T, space2);
SamplerComparisonState viewShadowsSampler : register(GYO_VIEW_SHADOWS_S, space2);
// Slot 1: the point lights' shadows (C2), compared as slot 0.
TextureCubeArray<float> viewPointShadows : register(GYO_VIEW_POINT_SHADOWS_T, space2);
SamplerComparisonState viewPointShadowsSampler : register(GYO_VIEW_POINT_SHADOWS_S, space2);
// Slots 2 and 3: the environment's diffuse and specular light (C3).
TextureCube<float4> viewEnvironmentDiffuse : register(GYO_VIEW_ENVIRONMENT_DIFFUSE_T, space2);
SamplerState viewEnvironmentDiffuseSampler : register(GYO_VIEW_ENVIRONMENT_DIFFUSE_S, space2);
TextureCube<float4> viewEnvironmentSpecular : register(GYO_VIEW_ENVIRONMENT_SPECULAR_T, space2);
SamplerState viewEnvironmentSpecularSampler : register(GYO_VIEW_ENVIRONMENT_SPECULAR_S, space2);
// Slot 4: the ambient occlusion (C4), one value per pixel of the view's target.
Texture2D<float> viewAmbientOcclusion : register(GYO_VIEW_AMBIENT_OCCLUSION_T, space2);
SamplerState viewAmbientOcclusionSampler : register(GYO_VIEW_AMBIENT_OCCLUSION_S, space2);
#endif
