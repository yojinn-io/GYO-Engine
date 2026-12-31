// Ported from Bevy (bevy_post_process/src/bloom/bloom.wesl; 6a911653f), modified. Bevy publishes it under the MIT License
// (licenses/Bevy-LICENSE-MIT.txt), but its comment says the first downsample matches LearnOpenGL's article
// (learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom). That site's general terms put its code under CC BY-NC 4.0;
// whether they apply here is not confirmed. SampleInput13Tap and KarisAverage are to be replaced by our own.
// The bloom's downsample, fragment stage (render-pipeline D declaration 1.3 point 2; ShaderAbi.hpp's kBloomDownsample*):
// Bevy's downsample_first and downsample (bevy_post_process/src/bloom/bloom.wesl at 6a911653f, :48-170), FIRST_DOWNSAMPLE
// and USE_THRESHOLD read from the parameters. One way for the 13 taps: Bevy's UNIFORM_SCALE path takes them at constant
// texel offsets (:66-79), which are its other path's offsets when the scale is 1 (:90-105), so the result is the same.
#include "Bloom.hlsli"

// https://catlikecoding.com/unity/tutorials/advanced-rendering/bloom/#3.4 (bloom.wesl:22-32).
float3 SoftThreshold(float3 colour)
{
    const float brightness = max(colour.r, max(colour.g, colour.b));
    float softness = brightness - threshold.y;
    softness = clamp(softness, 0.0f, threshold.z);
    softness = softness * softness * threshold.w;
    float contribution = max(brightness - threshold.x, softness);
    contribution /= max(brightness, 0.00001f);
    return colour * contribution;
}

// Rec. 709's luminance, in linear light (bloom.wesl:34-38).
float BloomLuminance(float3 v)
{
    return dot(v, float3(0.2126f, 0.7152f, 0.0722f));
}

// http://graphicrants.blogspot.com/2013/12/tone-mapping.html (bloom.wesl:40-46).
float KarisAverage(float3 colour)
{
    const float luma = BloomLuminance(colour) / 4.0f;
    return 1.0f / (1.0f + luma);
}

// [COD] slide 153 (bloom.wesl:48-140).
float3 SampleInput13Tap(float2 uv, bool first)
{
    const float2 ps = BloomTexel();
    const float2 pl = 2.0f * ps;
    const float2 ns = -1.0f * ps;
    const float2 nl = -2.0f * ps;
    const float3 a = BloomSample(uv + float2(nl.x, pl.y));
    const float3 b = BloomSample(uv + float2(0.0f, pl.y));
    const float3 c = BloomSample(uv + float2(pl.x, pl.y));
    const float3 d = BloomSample(uv + float2(nl.x, 0.0f));
    const float3 e = BloomSample(uv);
    const float3 f = BloomSample(uv + float2(pl.x, 0.0f));
    const float3 g = BloomSample(uv + float2(nl.x, nl.y));
    const float3 h = BloomSample(uv + float2(0.0f, nl.y));
    const float3 i = BloomSample(uv + float2(pl.x, nl.y));
    const float3 j = BloomSample(uv + float2(ns.x, ps.y));
    const float3 k = BloomSample(uv + float2(ps.x, ps.y));
    const float3 l = BloomSample(uv + float2(ns.x, ns.y));
    const float3 m = BloomSample(uv + float2(ps.x, ns.y));
    if (first)
    {
        // [COD] slide 168: Karis's average of each group, against fireflies.
        float3 group0 = (a + b + d + e) * (0.125f / 4.0f);
        float3 group1 = (b + c + e + f) * (0.125f / 4.0f);
        float3 group2 = (d + e + g + h) * (0.125f / 4.0f);
        float3 group3 = (e + f + h + i) * (0.125f / 4.0f);
        float3 group4 = (j + k + l + m) * (0.5f / 4.0f);
        group0 *= KarisAverage(group0);
        group1 *= KarisAverage(group1);
        group2 *= KarisAverage(group2);
        group3 *= KarisAverage(group3);
        group4 *= KarisAverage(group4);
        return group0 + group1 + group2 + group3 + group4;
    }
    float3 result = (a + c + g + i) * 0.03125f;
    result += (b + d + f + h) * 0.0625f;
    result += (e + j + k + l + m) * 0.125f;
    return result;
}

float4 main(FullscreenVarying input) : SV_Target0
{
    if (flags.x < 0.5f)
    {
        return float4(SampleInput13Tap(input.uv, false), 1.0f);
    }
    // downsample_first (bloom.wesl:162-180): the camera's viewport of its picture; the bounds keep a 0 from spreading
    // black boxes and the largest values from turning into NaN.
    float3 result = SampleInput13Tap(readRect.xy + input.uv * readRect.zw, true);
    result = clamp(result, (float3)0.0001f, (float3)3.40282347e+37f);
    if (flags.y > 0.5f)
    {
        result = SoftThreshold(result);
    }
    return float4(result, 1.0f);
}
