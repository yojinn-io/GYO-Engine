// Ported from Bevy (bevy_pbr/src/ssao/preprocess_depth.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. Bevy's is after Intel's XeGTAO (MIT: licenses/XeGTAO-LICENSE.txt).
// SSAO's first pass (Bevy's preprocess_depth.wesl): the camera's depth over its viewport into a chain of five levels,
// each thread group 16 x 16 pixels of level 0. Level 0 holds each pixel's view-space depth (Ssao.hlsli); each next
// level a weighted average of four of the level above (McGuire et al., Scalable Ambient Obscurance, section 2.2), shared
// across the group. Input 0: the camera's depth (the prepass's Depth target). Outputs 0 to 4: levels 0 to 4 of the
// depth chain (R16Float).
#include "Ssao.hlsli"

Texture2D<float> inputDepth : register(t0, space0);
SamplerState inputDepthSampler : register(s0, space0);
[[vk::image_format("r16f")]] RWTexture2D<float> depthMip0 : register(u0, space1);
[[vk::image_format("r16f")]] RWTexture2D<float> depthMip1 : register(u1, space1);
[[vk::image_format("r16f")]] RWTexture2D<float> depthMip2 : register(u2, space1);
[[vk::image_format("r16f")]] RWTexture2D<float> depthMip3 : register(u3, space1);
[[vk::image_format("r16f")]] RWTexture2D<float> depthMip4 : register(u4, space1);

// Bevy's weighted_average (preprocess_depth.wesl:29-46): the four depths, those far behind the nearest weighed less.
float WeightedAverage(float depth0, float depth1, float depth2, float depth3)
{
    const float depthRangeScaleFactor = 0.75f;
    const float effectRadius = depthRangeScaleFactor * 0.5f * 1.457f;
    const float falloffRange = 0.615f * effectRadius;
    const float falloffFrom = effectRadius * (1.0f - 0.615f);
    const float falloffMul = -1.0f / falloffRange;
    const float falloffAdd = falloffFrom / falloffRange + 1.0f;
    const float minDepth = min(min(depth0, depth1), min(depth2, depth3));
    const float weight0 = saturate((depth0 - minDepth) * falloffMul + falloffAdd);
    const float weight1 = saturate((depth1 - minDepth) * falloffMul + falloffAdd);
    const float weight2 = saturate((depth2 - minDepth) * falloffMul + falloffAdd);
    const float weight3 = saturate((depth3 - minDepth) * falloffMul + falloffAdd);
    const float weightTotal = weight0 + weight1 + weight2 + weight3;
    return (weight0 * depth0 + weight1 * depth1 + weight2 * depth2 + weight3 * depth3) / weightTotal;
}

// The view-space depth of the viewport's pixel (clamped to the viewport: the chain's padding repeats its edge). Each
// input is read through its sampler (a shader compiler drops a sampler nothing reads, and the pass binds one per input).
float ViewDepthAt(int2 pixel)
{
    const int2 clamped = clamp(pixel, int2(0, 0), int2(viewport.zw) - 1);
    float2 depthSize;
    inputDepth.GetDimensions(depthSize.x, depthSize.y);
    // At the texel's centre, by the nearest (a Depth target's sampler): the texel itself.
    const float depth = inputDepth.SampleLevel(inputDepthSampler, (float2(clamped) + viewport.xy + 0.5f) / depthSize, 0.0f);
    return SsaoViewDepthOf((float2(clamped) + 0.5f) / viewport.zw, depth);
}

groupshared float previousMipDepth[8][8];

[numthreads(8, 8, 1)]
void main(uint3 globalId : SV_DispatchThreadID, uint3 localId : SV_GroupThreadID)
{
    const int2 base = int2(globalId.xy);

    // Level 0: four pixels of the viewport for each thread.
    const int2 p0 = base * 2;
    const float depthW = ViewDepthAt(p0);
    const float depthZ = ViewDepthAt(p0 + int2(1, 0));
    const float depthX = ViewDepthAt(p0 + int2(0, 1));
    const float depthY = ViewDepthAt(p0 + int2(1, 1));
    depthMip0[p0] = depthW;
    depthMip0[p0 + int2(1, 0)] = depthZ;
    depthMip0[p0 + int2(0, 1)] = depthX;
    depthMip0[p0 + int2(1, 1)] = depthY;

    // Level 1: one for each thread.
    const float depthMip1Value = WeightedAverage(depthW, depthZ, depthX, depthY);
    depthMip1[base] = depthMip1Value;
    previousMipDepth[localId.x][localId.y] = depthMip1Value;

    GroupMemoryBarrierWithGroupSync();

    // Level 2: one for each 2 x 2 threads.
    if (all(localId.xy % 2u == 0u))
    {
        const float d = WeightedAverage(previousMipDepth[localId.x][localId.y], previousMipDepth[localId.x + 1u][localId.y],
                                        previousMipDepth[localId.x][localId.y + 1u], previousMipDepth[localId.x + 1u][localId.y + 1u]);
        depthMip2[base / 2] = d;
        previousMipDepth[localId.x][localId.y] = d;
    }

    GroupMemoryBarrierWithGroupSync();

    // Level 3: one for each 4 x 4 threads.
    if (all(localId.xy % 4u == 0u))
    {
        const float d = WeightedAverage(previousMipDepth[localId.x][localId.y], previousMipDepth[localId.x + 2u][localId.y],
                                        previousMipDepth[localId.x][localId.y + 2u], previousMipDepth[localId.x + 2u][localId.y + 2u]);
        depthMip3[base / 4] = d;
        previousMipDepth[localId.x][localId.y] = d;
    }

    GroupMemoryBarrierWithGroupSync();

    // Level 4: one for the group.
    if (all(localId.xy % 8u == 0u))
    {
        const float d = WeightedAverage(previousMipDepth[localId.x][localId.y], previousMipDepth[localId.x + 4u][localId.y],
                                        previousMipDepth[localId.x][localId.y + 4u], previousMipDepth[localId.x + 4u][localId.y + 4u]);
        depthMip4[base / 8] = d;
    }
}
