// A material's fragment shader of the tests (sdl_gpu.material, render-pipeline declaration 17): its one texture times
// the instance's colour times its parameters' one float4, bytes as they are (a target of bytes).
#include "Mesh3D.hlsli"

cbuffer Tint : register(b0, space3)
{
    float4 tint;
};

float4 main(Mesh3DVarying input) : SV_Target0
{
    return meshTexture.Sample(meshSampler, input.uv) * input.color * tint;
}
