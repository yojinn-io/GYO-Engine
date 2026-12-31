// Ported from Bevy (bevy_post_process/src/bloom/bloom.wesl; 6a911653f), modified. Bevy publishes it under the MIT License
// (licenses/Bevy-LICENSE-MIT.txt) and credits the tent to Call of Duty's slides, but its samples are named and ordered as
// in LearnOpenGL's article (learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom). That site's general terms put its
// code under CC BY-NC 4.0; whether they apply here is not confirmed. SampleInput3x3Tent is to be replaced by our own.
// The bloom's upsample, fragment stage (render-pipeline D declaration 1.3 point 2; ShaderAbi.hpp's kBloomUpsample*):
// Bevy's upsample (bevy_post_process/src/bloom/bloom.wesl at 6a911653f, :142-160, :187-190), its 3x3 tent times the blend
// factor and the alpha its parameters give, for the Premultiplied blend: colour = tent * c + dst * (1 - alpha), which is
// Bevy's blend constants (upsampling_pipeline.rs:75-121) for alpha c (EnergyConserving) and 0 (Additive).
#include "Bloom.hlsli"

// [COD] slide 162.
float3 SampleInput3x3Tent(float2 uv)
{
    const float2 size = BloomTexel();
    const float x = size.x;
    const float y = size.y;
    const float3 a = BloomSample(float2(uv.x - x, uv.y + y));
    const float3 b = BloomSample(float2(uv.x, uv.y + y));
    const float3 c = BloomSample(float2(uv.x + x, uv.y + y));
    const float3 d = BloomSample(float2(uv.x - x, uv.y));
    const float3 e = BloomSample(float2(uv.x, uv.y));
    const float3 f = BloomSample(float2(uv.x + x, uv.y));
    const float3 g = BloomSample(float2(uv.x - x, uv.y - y));
    const float3 h = BloomSample(float2(uv.x, uv.y - y));
    const float3 i = BloomSample(float2(uv.x + x, uv.y - y));
    float3 result = e * 0.25f;
    result += (b + d + f + h) * 0.125f;
    result += (a + c + g + i) * 0.0625f;
    return result;
}

float4 main(FullscreenVarying input) : SV_Target0
{
    return float4(SampleInput3x3Tent(input.uv) * scaleBlend.z, scaleBlend.w);
}
