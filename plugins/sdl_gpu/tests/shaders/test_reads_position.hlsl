// A full-screen pass's fragment shader of the tests that reads SV_Position alone, not the uv: Direct3D 12 links the
// stages by register, so the uv DXC drops must be put back (v8-arch-gyo2-d3d12-pipeline, sdl_gpu.linkage). Its one
// input at the pixel, as render's copy pass reads it.
#include "Fullscreen.hlsli"

Texture2D<float4> source : register(t0, space2);
SamplerState sourceSampler : register(s0, space2);

float4 main(FullscreenVarying input) : SV_Target0
{
    float width;
    float height;
    source.GetDimensions(width, height);
    return source.Sample(sourceSampler, input.position.xy / float2(width, height));
}
