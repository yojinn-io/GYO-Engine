// A material's fragment shader of the tests (sdl_gpu.material, render-pipeline declarations 17 and 18): two textures,
// the first plus half the second, times the instance's colour; no parameters. The order tells the textures apart (red
// then blue is not blue then red). Variant linear (GYO_TARGET_LINEAR): each texel as linear light by its own lane of the
// Engine's linear colour uniform (b0: no parameters), the instance's colour decoded.
#include "Mesh3D.hlsli"
#if GYO_TARGET_LINEAR
#include "LinearColour.hlsli"
#endif

Texture2D<float4> secondTexture : register(t1, space2);
SamplerState secondSampler : register(s1, space2);

float4 main(Mesh3DVarying input) : SV_Target0
{
#if GYO_TARGET_LINEAR
    const float3 first = LinearTexel(meshTexture.Sample(meshSampler, input.uv), 0).rgb;
    const float3 second = LinearTexel(secondTexture.Sample(secondSampler, input.uv), 1).rgb;
    return float4(first + second * 0.5f, 1.0f) * LinearBytes(input.color);
#else
    const float3 first = meshTexture.Sample(meshSampler, input.uv).rgb;
    const float3 second = secondTexture.Sample(secondSampler, input.uv).rgb;
    return float4(first + second * 0.5f, 1.0f) * input.color;
#endif
}
