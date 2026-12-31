// Ported from Bevy (bevy_pbr/src/render/mesh_functions.wesl, pbr_functions.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. Only the visibility range's dither is.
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

// Vertex storage buffer slot 0: the pass's visibility ranges (x, y the start margin's two ends, z, w the end margin's;
// render's MeshGeometry::visibilityRanges), read by a dithered vertex stage (VisibilityRangeDitherLevel).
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
// per vertex; location 9 (Instance3D: its flags, LightingLimits.h's GYO_INSTANCE_*) and 10 (Instance3D: its visibility
// range, an index of visibilityRanges), per instance. The compiler numbers the inputs in the order they are declared:
// new ones come last.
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
    uint visibilityRange : TEXCOORD10;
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
    // The instance's level of detail's dither level, -16 to 16 (VisibilityRangeDitherLevel): written by a dithered
    // vertex stage (GYO_VISIBILITY_RANGE_DITHER_LEVEL), 0 (drawn whole) by every other; one value for the instance.
    nointerpolation int visibilityRangeDither : TEXCOORD6;
    // The instance world's three axes' lengths (its scale along its local x, y, z; E declaration E.6.2 point 6): a
    // forward decal's parallax divides its tangent by them (ForwardDecal.hlsli). One value for the whole instance.
    nointerpolation float3 instanceScale : TEXCOORD7;
};

// ---- The crossfade between levels of detail (F declaration 2.3 points 1 to 4; Design Invariants VS-1, VS-4).

// The instance's dither level by its visibility range (visibilityRanges[rangeIndex]) and the distance from the pass's
// level of detail position to its origin (the instance world's fourth column; Bevy's, whatever use_aabb): -16 to 0 in
// the start margin (fading in), 0 between the margins, 0 to 16 in the end margin (fading out); outside them -16 before
// and 16 after (CheckVisibility culls the instance there: the two ends of what it sees are where the level is -16 and
// 16, VS-1). Bevy's get_visibility_range_dither_level (bevy_pbr/src/render/mesh_functions.wesl:126-150), but a margin
// of zero width switches at once, where CheckVisibility does, without a division: -16 before its start, 16 from its end
// (Bevy divides by zero and lets WGSL's float to int conversion saturate to the same levels, but at the point itself,
// 0 / 0; HLSL's int of an infinity is undefined); and the index is not checked against the table's length (the Engine
// makes both in one place, Queue3d).
int VisibilityRangeDitherLevel(uint rangeIndex, float3 instanceOrigin)
{
    const float4 range = visibilityRanges[rangeIndex];
    const float distance = length(lodPosition.xyz - instanceOrigin);
    if (distance >= range.z)
    {
        if (range.w <= range.z) return 16;
        return int(clamp(round((distance - range.z) / (range.w - range.z) * 16.0f), 0.0f, 16.0f));
    }
    if (range.y <= range.x) return distance < range.x ? -16 : 0;
    return -16 + int(clamp(round((distance - range.x) / (range.y - range.x) * 16.0f), 0.0f, 16.0f));
}

// The 4x4 ordered dither's thresholds, 0 to 15, one byte each, row by row (Bevy's DITHER_THRESHOLD_MAP,
// bevy_pbr/src/render/pbr_functions.wesl:57-62).
static const uint4 kVisibilityRangeDitherThresholds = uint4(0x0a020800u, 0x060e040cu, 0x09010b03u, 0x050d070fu);

// Discards the pixel at position (SV_Position) by its instance's dither level: at level n (fading out) the n pixels of
// each 4x4 of threshold 16 - n and over, at level -n (fading in) the n of threshold under n; none at 0, all at -16 and
// 16. Two levels n and n - 16 of one place draw complementary pixels. Bevy's visibility_range_dither
// (pbr_functions.wesl:78-95).
void VisibilityRangeDither(float4 position, int level)
{
    if (level == 0) return;
    if (level <= -16 || level >= 16) discard;
    const uint2 at = uint2(floor(position.xy)) % 4u;
    const int threshold = int((kVisibilityRangeDitherThresholds[at.y] >> (at.x * 8u)) & 0xffu);
    if ((level >= 0 && level + threshold >= 16) || (level < 0 && 1 + level + threshold <= 0)) discard;
}

// What a dithered variant (GYO_VISIBILITY_RANGE_DITHER_ON, ShaderVariantDefines.h) writes and reads; nothing in every
// other. A vertex stage that makes its Mesh3DVarying without Mesh3DVaryingOf writes its visibilityRangeDither by the first, after the
// rest (input: its Mesh3DVertex); every fragment stage reads it by the second, first (input: its Mesh3DVarying). A
// shader that does neither draws its instances whole in the margins.
#ifdef GYO_VISIBILITY_RANGE_DITHER_ON
#define GYO_VISIBILITY_RANGE_DITHER_LEVEL(output, input) (output).visibilityRangeDither = VisibilityRangeDitherLevel((input).visibilityRange, (input).world3.xyz)
#define GYO_VISIBILITY_RANGE_DITHER(input) VisibilityRangeDither((input).position, (input).visibilityRangeDither)
#else
#define GYO_VISIBILITY_RANGE_DITHER_LEVEL(output, input)
#define GYO_VISIBILITY_RANGE_DITHER(input)
#endif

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
// the instance's colour and flags pass through; its dither level in a dithered variant (GYO_VISIBILITY_RANGE_DITHER_LEVEL),
// else 0; the normal by the world's inverse-transpose (its cofactor matrix,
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
    output.visibilityRangeDither = 0;
    GYO_VISIBILITY_RANGE_DITHER_LEVEL(output, input);
    output.instanceScale = float3(length(c0), length(c1), length(c2));
    return output;
}
#endif
