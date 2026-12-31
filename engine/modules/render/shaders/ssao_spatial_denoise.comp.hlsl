// Ported from Bevy (bevy_pbr/src/ssao/spatial_denoise.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. Bevy's is after Intel's XeGTAO (MIT: licenses/XeGTAO-LICENSE.txt).
// SSAO's third pass (Bevy's spatial_denoise.wesl): a 3 x 3 edge-preserving blur of the noisy occlusion, each neighbour
// weighed by the depth differences between it and the pixel, written to the camera's occlusion at the viewport's place.
// Input 0: the noisy occlusion; input 1: the depth differences. Output 0: the camera's occlusion (R16Float, its target's
// size).
#include "Ssao.hlsli"

Texture2D<float> noisyOcclusion : register(t0, space0);
Texture2D<float4> depthDifferences : register(t1, space0);
SamplerState noisyOcclusionSampler : register(s0, space0);
SamplerState depthDifferencesSampler : register(s1, space0);
[[vk::image_format("r16f")]] RWTexture2D<float> occlusion : register(u0, space1);

int2 Clamped(int2 pixel)
{
    return clamp(pixel, int2(0, 0), int2(viewport.zw) - 1);
}
// Each at the texel's centre, by the nearest (both targets' filter): the texel itself. Read through the samplers (a shader
// compiler drops a sampler nothing reads, and the pass binds one per input).
float4 EdgesAt(int2 pixel)
{
    return depthDifferences.SampleLevel(depthDifferencesSampler, (float2(Clamped(pixel)) + 0.5f) / viewport.zw, 0.0f);
}
float VisibilityAt(int2 pixel)
{
    return noisyOcclusion.SampleLevel(noisyOcclusionSampler, (float2(Clamped(pixel)) + 0.5f) / viewport.zw, 0.0f);
}

[numthreads(8, 8, 1)]
void main(uint3 globalId : SV_DispatchThreadID)
{
    const int2 pixel = int2(globalId.xy);
    if (any(pixel >= int2(viewport.zw))) return;

    const float4 leftEdges = EdgesAt(pixel + int2(-1, 0));
    const float4 rightEdges = EdgesAt(pixel + int2(1, 0));
    const float4 topEdges = EdgesAt(pixel + int2(0, -1));
    const float4 bottomEdges = EdgesAt(pixel + int2(0, 1));
    float4 centerEdges = EdgesAt(pixel);
    centerEdges *= float4(leftEdges.y, rightEdges.x, topEdges.w, bottomEdges.z);

    const float centerWeight = 1.2f;
    const float leftWeight = centerEdges.x;
    const float rightWeight = centerEdges.y;
    const float topWeight = centerEdges.z;
    const float bottomWeight = centerEdges.w;
    const float topLeftWeight = 0.425f * (topWeight * topEdges.x + leftWeight * leftEdges.z);
    const float topRightWeight = 0.425f * (topWeight * topEdges.y + rightWeight * rightEdges.z);
    const float bottomLeftWeight = 0.425f * (bottomWeight * bottomEdges.x + leftWeight * leftEdges.w);
    const float bottomRightWeight = 0.425f * (bottomWeight * bottomEdges.y + rightWeight * rightEdges.w);

    float sum = VisibilityAt(pixel) * centerWeight;
    sum += VisibilityAt(pixel + int2(-1, 0)) * leftWeight;
    sum += VisibilityAt(pixel + int2(1, 0)) * rightWeight;
    sum += VisibilityAt(pixel + int2(0, -1)) * topWeight;
    sum += VisibilityAt(pixel + int2(0, 1)) * bottomWeight;
    sum += VisibilityAt(pixel + int2(-1, -1)) * topLeftWeight;
    sum += VisibilityAt(pixel + int2(1, -1)) * topRightWeight;
    sum += VisibilityAt(pixel + int2(-1, 1)) * bottomLeftWeight;
    sum += VisibilityAt(pixel + int2(1, 1)) * bottomRightWeight;

    const float sumWeight = centerWeight + leftWeight + rightWeight + topWeight + bottomWeight + topLeftWeight + topRightWeight +
                            bottomLeftWeight + bottomRightWeight;
    occlusion[pixel + int2(viewport.xy)] = sum / sumWeight;
}
