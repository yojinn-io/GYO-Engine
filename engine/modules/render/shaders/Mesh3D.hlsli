#ifndef GYO_RENDER_MESH3D_INCLUDED
#define GYO_RENDER_MESH3D_INCLUDED
// The 3D pass's shader ABI (docs/architecture/target/v2/render.zh-Hant.md, section 8; the C++ side is
// include/engine/render/ShaderAbi.hpp, Design Invariant RD-4). Register spaces follow SDL_GPU's HLSL convention:
// vertex textures and storage buffers in space0, vertex uniforms in space1, fragment textures and samplers in space2,
// fragment uniforms in space3.

// Vertex uniform slot 0: the pass's view, each Matrix4's floats in order, used as mul(float4(p, 1), M): world to clip,
// view to world (the camera's axes, rows 0 to 2, and position, row 3), and the position a level of detail's distance is
// measured from (xyz).
cbuffer Mesh3DView : register(b0, space1)
{
    row_major float4x4 clipFromWorld;
    row_major float4x4 worldFromView;
    float4 lodPosition;
};

// Vertex storage buffer slot 0: the pass's visibility ranges (x, y the start's two ends, z, w the end's; F2 fills them),
// for a material's vertex stage that reads them.
StructuredBuffer<float4> visibilityRanges : register(t0, space0);

// A material's parameters' register in the stage being compiled: vertex uniform slot 1 in its vertex stage (the shader
// tool defines GYO_STAGE_VERTEX there), fragment uniform slot 0 in its fragment stage; the same bytes in both. A game
// shader declares cbuffer Parameters : GYO_MATERIAL_PARAMETERS_REGISTER { ... }.
#ifdef GYO_STAGE_VERTEX
#define GYO_MATERIAL_PARAMETERS_REGISTER register(b1, space1)
#else
#define GYO_MATERIAL_PARAMETERS_REGISTER register(b0, space3)
#endif

// Fragment sampler slot 0: the draw's texture (the white texture for none).
Texture2D<float4> meshTexture : register(t0, space2);
SamplerState meshSampler : register(s0, space2);

// Vertex input locations 0, 1 (render's Vertex3D: position, uv), per vertex; locations 2 to 6 (render's Instance3D: the
// world's four columns as Matrix4 stores them, the colour), per instance; locations 7, 8 (Vertex3D: normal, tangent),
// per vertex; location 9 (Instance3D: its flags, LightingLimits.h's GYO_INSTANCE_*), per instance. The compiler numbers
// the inputs in the order they are declared: new ones come last.
struct Mesh3DVertex
{
    float3 position : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float4 world0 : TEXCOORD2;
    float4 world1 : TEXCOORD3;
    float4 world2 : TEXCOORD4;
    float4 world3 : TEXCOORD5;
    float4 color : TEXCOORD6;
    float3 normal : TEXCOORD7;
    float4 tangent : TEXCOORD8;
    uint flags : TEXCOORD9;
};

// What every material's fragment stage takes (ShaderAbi.hpp, RD-4); new values come last. An unlit material reads
// the first three.
struct Mesh3DVarying
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    // One value for the whole instance: not interpolated.
    nointerpolation float4 color : TEXCOORD1;
    // The world position (for the view and the point lights).
    float3 worldPosition : TEXCOORD2;
    // The world normal, by the instance world's inverse-transpose, unit length at the vertices (not normalized again
    // per pixel: MikkTSpace's way, Bevy's calculate_tbn_mikktspace).
    float3 worldNormal : TEXCOORD3;
    // The world tangent (x, y, z, unit length at the vertices) and its sign (w), turned round by a mirroring world; all
    // zero for a vertex without a tangent.
    float4 worldTangent : TEXCOORD4;
    // The instance's flags (LightingLimits.h's GYO_INSTANCE_*): one value for the whole instance.
    nointerpolation uint instanceFlags : TEXCOORD5;
};

// A vertex's place in the world by its instance's world, and a world position's place in the pass's clip space: the
// one formula of every Engine vertex stage of a mesh pass (mesh3d.vert's, depth.vert's), marked precise so the compiler
// keeps its order and fuses nothing (C declaration 5.3 point 3): a depth prepass and the 3D pass after it compute the
// same depth bit for bit, the 3D pass keeping the prepass's depth and testing LESS_OR_EQUAL against it.
float4 Mesh3DWorldPosition(Mesh3DVertex input)
{
    // Matrix4's four columns in storage order; float4x4's constructor takes them as its rows, the layout of mul(v, M).
    precise const float4x4 world = float4x4(input.world0, input.world1, input.world2, input.world3);
    precise const float4 worldPosition = mul(float4(input.position, 1.0f), world);
    return worldPosition;
}
float4 Mesh3DClipPosition(float4 worldPosition)
{
    precise const float4 clipPosition = mul(worldPosition, clipFromWorld);
    return clipPosition;
}

// The Engine's vertex stage (mesh3d.vert's): local to world by the instance's world, world to clip by the pass's; uv,
// the instance's colour and flags pass through; the normal by the world's inverse-transpose (its cofactor matrix,
// render's TransformNormal), the tangent by the world (render's TransformTangent), both normalized here (Bevy's
// mesh_normal_local_to_world and mesh_tangent_local_to_world, bevy_pbr/src/render/mesh_functions.wesl:65-114). A
// material's own vertex stage may change its input and call it.
Mesh3DVarying Mesh3DVaryingOf(Mesh3DVertex input)
{
    const float4 worldPosition = Mesh3DWorldPosition(input);
    // The 3x3's columns (the local axes in the world) and its cofactor matrix's columns.
    const float3 c0 = input.world0.xyz;
    const float3 c1 = input.world1.xyz;
    const float3 c2 = input.world2.xyz;
    const float3 c12 = cross(c1, c2);
    const float mirror = dot(c0, c12) < 0.0f ? -1.0f : 1.0f;
    const float3 normal = (c12 * input.normal.x + cross(c2, c0) * input.normal.y + cross(c0, c1) * input.normal.z) * mirror;
    const float3 tangent = c0 * input.tangent.x + c1 * input.tangent.y + c2 * input.tangent.z;
    Mesh3DVarying output;
    output.position = Mesh3DClipPosition(worldPosition);
    output.uv = input.uv;
    output.color = input.color;
    output.worldPosition = worldPosition.xyz;
    output.worldNormal = dot(normal, normal) > 0.0f ? normalize(normal) : normal;
    output.worldTangent = float4(dot(tangent, tangent) > 0.0f ? normalize(tangent) : tangent, input.tangent.w * mirror);
    output.instanceFlags = input.flags;
    return output;
}
#endif
