// Ported from Bevy (bevy_post_process/src/bloom/bloom.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
#ifndef GYO_RENDER_BLOOM_INCLUDED
#define GYO_RENDER_BLOOM_INCLUDED
// The bloom passes' shared ABI (render-pipeline D declaration 1.3 point 2; ShaderAbi.hpp's kBloom* and BloomParameters):
// one input, read between its texels linearly and clamped at its edges, and the parameters. From Bevy's bloom.wesl
// (bevy_post_process/src/bloom/bloom.wesl at 6a911653f, :9-19), its shader defs as parameters.
#include "Fullscreen.hlsli"

Texture2D<float4> bloomInput : register(t0, space2);
SamplerState bloomSampler : register(s0, space2);

cbuffer BloomParameters : register(b0, space3)
{
    // The threshold, the threshold less its knee, twice the knee, 0.25 / (knee + 0.00001).
    float4 threshold;
    // Where the downsample reads in its input's uv: x, y, width, height.
    float4 readRect;
    // x, y: the taps' spacing in the input's texels (Bloom::scale); z: the upsample's blend factor; w: its alpha.
    float4 scaleBlend;
    // x: the first downsample; y: it takes the threshold.
    float4 flags;
};

float3 BloomSample(float2 uv)
{
    return bloomInput.SampleLevel(bloomSampler, uv, 0.0f).rgb;
}

// One texel of the input times the scale, in its uv.
float2 BloomTexel()
{
    float width;
    float height;
    bloomInput.GetDimensions(width, height);
    return scaleBlend.xy / float2(width, height);
}
#endif
