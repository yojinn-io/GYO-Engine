// test_material_two's variant on a linear target: each texel as linear light by its own lane of the Engine's linear
// colour uniform (b0: no parameters), the instance's colour decoded.
#include "Mesh3D.hlsli"
#include "LinearColour.hlsli"

Texture2D<float4> secondTexture : register(t1, space2);
SamplerState secondSampler : register(s1, space2);

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float3 first = LinearTexel(meshTexture.Sample(meshSampler, input.uv), 0).rgb;
    const float3 second = LinearTexel(secondTexture.Sample(secondSampler, input.uv), 1).rgb;
    return float4(first + second * 0.5f, 1.0f) * LinearBytes(input.color);
}
