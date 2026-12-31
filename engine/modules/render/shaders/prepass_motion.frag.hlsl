// Ported from Bevy (bevy_pbr/src/render/pbr_prepass_functions.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// A TAA camera's prepass, fragment stage (render-pipeline D declaration 3.3 point 8): each pixel's motion, where it is
// this frame less where it was the frame before in uv units (Bevy's prepass motion vector, pbr_prepass_functions.wesl's
// calculate_motion_vector: (clip.xy / clip.w - previous.xy / previous.w) * (0.5, -0.5)), both by the camera's
// unjittered views (fragment uniform slot 0: render's PassDepth::motionClipFromWorld, previousClipFromWorld), to its
// Rg16Float target. With a normal target (GYO_PREPASS_NORMALS_ON) the normal is SV_Target0 (PrepassNormalOf) and the
// motion SV_Target1, the order the backend binds the targets in. Its variants: dithered (GYO_VISIBILITY_RANGE_DITHER_ON)
// and static (GYO_PREPASS_MOTION_STATIC_ON, for a material's own vertex stage, which gives no position of the frame
// before: the pixel taken as standing still in the world, so it moves with the camera alone).
#include "Prepass.hlsli"

cbuffer PrepassMotion : register(b0, space3)
{
    row_major float4x4 motionClipFromWorld;
    row_major float4x4 previousClipFromWorld;
};

struct PrepassMotionOutput
{
#ifdef GYO_PREPASS_NORMALS_ON
    float4 normal : SV_Target0;
    float2 motion : SV_Target1;
#else
    float2 motion : SV_Target0;
#endif
};

float2 MotionOf(float3 worldPosition, float3 previousWorldPosition)
{
    const float4 clip = mul(float4(worldPosition, 1.0f), motionClipFromWorld);
    const float4 previous = mul(float4(previousWorldPosition, 1.0f), previousClipFromWorld);
    return (clip.xy / clip.w - previous.xy / previous.w) * float2(0.5f, -0.5f);
}

#ifdef GYO_PREPASS_MOTION_STATIC_ON
PrepassMotionOutput main(Mesh3DVarying mesh, bool front : SV_IsFrontFace)
{
    const float3 previousWorldPosition = mesh.worldPosition;
#else
PrepassMotionOutput main(MotionVarying input, bool front : SV_IsFrontFace)
{
    const Mesh3DVarying mesh = input.mesh;
    const float3 previousWorldPosition = input.previousWorldPosition;
#endif
    GYO_VISIBILITY_RANGE_DITHER(mesh);
    PrepassMotionOutput output;
#ifdef GYO_PREPASS_NORMALS_ON
    output.normal = PrepassNormalOf(mesh, front);
#endif
    output.motion = MotionOf(mesh.worldPosition, previousWorldPosition);
    return output;
}
