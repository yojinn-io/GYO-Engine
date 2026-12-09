// The normal prepass, fragment stage (C declaration 5.3 point 3; Bevy's pbr_prepass.wesl:140-142 writes the world
// normal as n * 0.5 + 0.5 to its Rgb10a2Unorm target): the drawn surface's world-space normal, the geometry's (the
// vertex stage's interpolated normal, normalized: RC-C4-2, no normal map), turned round on a face seen from behind (Bevy's
// prepare_world_normal for a double-sided material; a single-sided one's back face is culled before it gets here).
#include "Mesh3D.hlsli"

float4 main(Mesh3DVarying input, bool front : SV_IsFrontFace) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    float3 normal = dot(input.worldNormal, input.worldNormal) > 0.0f ? normalize(input.worldNormal) : float3(0.0f, 0.0f, 0.0f);
    if (!front) normal = -normal;
    return float4(normal * 0.5f + 0.5f, 1.0f);
}
