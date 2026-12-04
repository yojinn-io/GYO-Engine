#ifndef GYO_RENDER_MESH3D_INCLUDED
#define GYO_RENDER_MESH3D_INCLUDED
// The 3D pass's shader ABI (docs/architecture/target/v2/render.zh-Hant.md, section 8; the C++ side is
// include/engine/render/ShaderAbi.hpp, Design Invariant RD-4). Register spaces follow SDL_GPU's HLSL convention:
// vertex uniforms in space1, fragment textures and samplers in space2.

// Vertex uniform slot 0: the pass's clip from world, Matrix4's floats in order, used as mul(float4(p, 1), M).
cbuffer Mesh3DView : register(b0, space1)
{
    row_major float4x4 clipFromWorld;
};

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
#endif
