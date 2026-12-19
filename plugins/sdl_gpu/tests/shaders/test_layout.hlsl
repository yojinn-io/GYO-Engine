// A material shader of the tests (sdl_gpu.shader_data) whose parameters lie at offsets other than 0, as HLSL packs a
// cbuffer (colour at 0, time at 16, mode at 20, offset at 24: a float2 fits the rest of the row), and whose members
// take every parameter type render's ShaderParameterType has, so the processor's type values are read back one by one.
// Never drawn.
#include "Mesh3D.hlsli"

cbuffer Parameters : register(b0, space3)
{
    float4 colour;
    float time;
    int mode;
    float2 offset;
    float3 direction;
    int2 cell;
    int3 volume;
    int4 rect;
    uint count;
    uint2 size;
    uint3 grid;
    uint4 mask;
    row_major float4x4 transform;
};

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float sum = time + mode + offset.x + direction.x + cell.x + volume.x + rect.x + count + size.x + grid.x + mask.x + transform[0][0];
    return colour * sum + meshTexture.Sample(meshSampler, input.uv);
}
