// The 3D pass, vertex stage: local to world by the instance's world, world to clip by the pass's; uv and the
// instance's colour pass through; the normal by the world's inverse-transpose (its cofactor matrix, render's
// TransformNormal), the tangent by the world (render's TransformTangent), both normalized here (Bevy's
// mesh_normal_local_to_world and mesh_tangent_local_to_world, bevy_pbr/src/render/mesh_functions.wesl:65-114).
#include "Mesh3D.hlsli"

Mesh3DVarying main(Mesh3DVertex input)
{
    // Matrix4's four columns in storage order; float4x4's constructor takes them as its rows, the layout of mul(v, M).
    const float4x4 world = float4x4(input.world0, input.world1, input.world2, input.world3);
    const float4 worldPosition = mul(float4(input.position, 1.0f), world);
    // The 3x3's columns (the local axes in the world) and its cofactor matrix's columns.
    const float3 c0 = input.world0.xyz;
    const float3 c1 = input.world1.xyz;
    const float3 c2 = input.world2.xyz;
    const float3 c12 = cross(c1, c2);
    const float mirror = dot(c0, c12) < 0.0f ? -1.0f : 1.0f;
    const float3 normal = (c12 * input.normal.x + cross(c2, c0) * input.normal.y + cross(c0, c1) * input.normal.z) * mirror;
    const float3 tangent = c0 * input.tangent.x + c1 * input.tangent.y + c2 * input.tangent.z;
    Mesh3DVarying output;
    output.position = mul(worldPosition, clipFromWorld);
    output.uv = input.uv;
    output.color = input.color;
    output.worldPosition = worldPosition.xyz;
    output.worldNormal = dot(normal, normal) > 0.0f ? normalize(normal) : normal;
    output.worldTangent = float4(dot(tangent, tangent) > 0.0f ? normalize(tangent) : tangent, input.tangent.w * mirror);
    output.instanceFlags = input.flags;
    return output;
}
