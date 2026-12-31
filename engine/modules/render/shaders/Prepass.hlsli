// Ported from Bevy (bevy_pbr/src/render/pbr_prepass.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
#ifndef GYO_RENDER_PREPASS_INCLUDED
#define GYO_RENDER_PREPASS_INCLUDED
// The prepass's fragment values (C declaration 5.3 point 3; render-pipeline D declaration 3.3 point 8; the C++ side is
// include/engine/render/ShaderAbi.hpp's kPrepass*).
#include "Mesh3D.hlsli"

// The normal a normal prepass writes (Bevy's pbr_prepass.wesl:140-142 writes the world normal as n * 0.5 + 0.5 to its
// Rgb10a2Unorm target): the drawn surface's world-space normal, the geometry's (the vertex stage's interpolated normal,
// normalized: RC-C4-2, no normal map), turned round on a face seen from behind (Bevy's prepare_world_normal for a
// double-sided material; a single-sided one's back face is culled before it gets here).
float4 PrepassNormalOf(Mesh3DVarying input, bool front)
{
    float3 normal = dot(input.worldNormal, input.worldNormal) > 0.0f ? normalize(input.worldNormal) : float3(0.0f, 0.0f, 0.0f);
    if (!front) normal = -normal;
    return float4(normal * 0.5f + 0.5f, 1.0f);
}

// What the Engine's motion vertex stage (prepass_motion.vert) gives a TAA camera's prepass: the 3D pass's
// Mesh3DVarying, then where the vertex was the frame before in the world (by the instance's world and the vertex's
// position the frame before, vertex input locations 11 to 15). Its semantic follows Mesh3DVarying's last (TEXCOORD7,
// instanceScale): the two stages are linked by semantic on DXIL.
struct MotionVarying
{
    Mesh3DVarying mesh;
    float3 previousWorldPosition : TEXCOORD8;
};
#endif
