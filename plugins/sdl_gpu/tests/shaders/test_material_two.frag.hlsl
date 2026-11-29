// A material's fragment shader of the tests (sdl_gpu.material): two textures, the first plus half the second, times
// the instance's colour; no parameters. The order tells the textures apart (red then blue is not blue then red).
#include "Mesh3D.hlsli"

Texture2D<float4> secondTexture : register(t1, space2);
SamplerState secondSampler : register(s1, space2);

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float3 first = meshTexture.Sample(meshSampler, input.uv).rgb;
    const float3 second = secondTexture.Sample(secondSampler, input.uv).rgb;
    return float4(saturate(first + second * 0.5f), 1.0f) * input.color;
}
