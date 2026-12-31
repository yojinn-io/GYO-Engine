// Ported from Bevy (bevy_core_pipeline/src/skybox/skybox.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
#ifndef GYO_RENDER_SKYBOX_INCLUDED
#define GYO_RENDER_SKYBOX_INCLUDED
// The sky's fragment stage (C declaration 4.3 point 3; Design Invariant RD-30; the C++ side is ShaderAbi.hpp's
// SkyboxParameters): its cube at t0 / s0 in space2 (linear, between levels too), its parameters at b0 in space3. Each
// pixel shows the cube along the camera's direction through it (Bevy's skybox.wesl:20-45, 75-82): the pixel's point on
// the near plane (GYO's clip depth 0) taken back to view space, from the camera at the origin, turned into the cube's
// space; not mirrored in z (Bevy's world is right-handed, GYO's left-handed as a cube's space is, C declaration 4.3 point
// 5).
#include "Fullscreen.hlsli"
#include "Color.hlsli"

TextureCube<float4> skyCube : register(t0, space2);
SamplerState skyCubeSampler : register(s0, space2);

#include "ColorGrading.hlsli"

cbuffer SkyboxParameters : register(b0, space3)
{
    // The camera's clip to view space, by its columns.
    float4 viewFromClip[4];
    // The rows of the cube's direction of a view direction (cubeFromWorld times the camera's view to world; w 0).
    float4 cubeFromView[3];
    // x the brightness (times the exposure), y the camera's tonemapping method (TonemappingMethods.h); z, w 0.
    float4 brightnessTonemapping;
    // The camera's colour grading (a target of bytes grades before the curve, as a lit material does).
    GpuColorGrading grading;
};

// The sky's light at this pixel (linear, before any curve).
float3 SkyboxLight(FullscreenVarying input)
{
    const float2 ndc = input.uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f);
    const float4 view = viewFromClip[0] * ndc.x + viewFromClip[1] * ndc.y + viewFromClip[3];
    const float3 direction = view.xyz / view.w;
    const float3 cube = float3(dot(cubeFromView[0].xyz, direction), dot(cubeFromView[1].xyz, direction), dot(cubeFromView[2].xyz, direction));
    return skyCube.Sample(skyCubeSampler, cube).rgb * brightnessTonemapping.x;
}
#endif
