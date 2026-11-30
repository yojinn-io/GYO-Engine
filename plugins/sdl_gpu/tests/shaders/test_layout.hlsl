// A material shader of the tests (sdl_gpu.shader_data) whose parameters lie at offsets other than 0, as HLSL packs a
// cbuffer: colour at 0, time at 16, mode at 20, offset at 24 (a float2 fits the rest of the row). Never drawn.
#include "Mesh3D.hlsli"

cbuffer Parameters : register(b0, space3)
{
    float4 colour;
    float time;
    int mode;
    float2 offset;
};

float4 main(Mesh3DVarying input) : SV_Target0
{
    return colour * (time + mode) + float4(offset, 0.0f, 0.0f) + meshTexture.Sample(meshSampler, input.uv);
}
