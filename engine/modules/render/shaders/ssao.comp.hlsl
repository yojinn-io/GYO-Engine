// Ported from Bevy (bevy_pbr/src/ssao/ssao.wesl, mod.rs; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. Bevy's is after Intel's XeGTAO (MIT: licenses/XeGTAO-LICENSE.txt) and CDRIN's SSRT3
// (MIT: licenses/SSRT3-LICENSE.txt).
// SSAO's second pass (Bevy's ssao.wesl): for each pixel of the viewport, the share of the hemisphere over it that the
// depth around it does not hide (Visibility Bitmask AO), in slices around the view direction with samples on each side,
// the noise of each pixel fixed (no TAA: Bevy's TEMPORAL_JITTER off); and the differences of its depth from its four
// neighbours' for the denoise to keep edges by. Input 0: the depth chain (levels 0 to 4, sampled linearly); input 1: the
// camera's normal prepass. Output 0: the noisy occlusion (R16Float, the viewport's size); output 1: the depth
// differences (Rgba8Unorm, left, right, top, bottom).
#include "Ssao.hlsli"

Texture2D<float> depthChain : register(t0, space0);
Texture2D<float4> normals : register(t1, space0);
SamplerState depthChainSampler : register(s0, space0);
SamplerState normalsSampler : register(s1, space0);
[[vk::image_format("r16f")]] RWTexture2D<float> noisyOcclusion : register(u0, space1);
[[vk::image_format("rgba8")]] RWTexture2D<float4> depthDifferences : register(u1, space1);

// The index of a cell of a 64 x 64 Hilbert curve (Bevy's hilbert_index, bevy_pbr/src/ssao/mod.rs:777-801, whose table
// it reads at the pixel as hilbert_index(y, x)).
// Bevy has it from XeGTAO (Source/Rendering/Shaders/XeGTAO.h, published under the MIT License), and both name
// www.shadertoy.com/view/3tB3z3 as its origin. The licence of that original is not confirmed; this function is to be
// replaced by our own.
uint HilbertIndex(uint x, uint y)
{
    uint index = 0u;
    for (uint level = 32u; level > 0u; level /= 2u)
    {
        const uint regionX = (x & level) > 0u ? 1u : 0u;
        const uint regionY = (y & level) > 0u ? 1u : 0u;
        index += level * level * ((3u * regionX) ^ regionY);
        if (regionY == 0u)
        {
            if (regionX == 1u)
            {
                x = 63u - x;
                y = 63u - y;
            }
            const uint swapped = x;
            x = y;
            y = swapped;
        }
    }
    return index;
}

// Bevy's load_noise (ssao.wesl:37-45): the pixel's Hilbert index through the R2 sequence.
float2 LoadNoise(int2 pixel)
{
    const uint2 cell = uint2(pixel) % 64u;
    const uint index = HilbertIndex(cell.y, cell.x);
    return frac(0.5f + float(index) * float2(0.75487766624669276005f, 0.5698402909980532659114f));
}

float ChainDepthAt(int2 pixel)
{
    return depthChain.Load(int3(clamp(pixel, int2(0, 0), int2(viewport.zw) - 1), 0));
}

// Bevy's calculate_neighboring_depth_differences (ssao.wesl:48-78), on view-space depth (as XeGTAO's
// XeGTAO_CalculateEdges): the pixel's depth, its differences from its neighbours' written as edges (1: none).
float NeighbouringDepthDifferences(int2 pixel)
{
    const float depthCenter = ChainDepthAt(pixel);
    const float depthLeft = ChainDepthAt(pixel + int2(-1, 0));
    const float depthRight = ChainDepthAt(pixel + int2(1, 0));
    const float depthTop = ChainDepthAt(pixel + int2(0, -1));
    const float depthBottom = ChainDepthAt(pixel + int2(0, 1));
    float4 edgeInfo = float4(depthLeft, depthRight, depthTop, depthBottom) - depthCenter;
    const float slopeLeftRight = (edgeInfo.y - edgeInfo.x) * 0.5f;
    const float slopeTopBottom = (edgeInfo.w - edgeInfo.z) * 0.5f;
    const float4 edgeInfoSlopeAdjusted = edgeInfo + float4(slopeLeftRight, -slopeLeftRight, slopeTopBottom, -slopeTopBottom);
    edgeInfo = min(abs(edgeInfo), abs(edgeInfoSlopeAdjusted));
    const float bias = 0.25f;
    const float scale = depthCenter * 0.011f;
    edgeInfo = saturate((1.0f + bias) - edgeInfo / scale);
    depthDifferences[pixel] = edgeInfo;
    return depthCenter;
}

// The pixel's normal in view space (the prepass's world normal, n * 0.5 + 0.5).
float3 LoadNormalViewSpace(int2 pixel)
{
    float2 size;
    normals.GetDimensions(size.x, size.y);
    // At the texel's centre, by the nearest (the normal target's filter): the texel itself.
    const float3 worldNormal = normals.SampleLevel(normalsSampler, (float2(pixel) + viewport.xy + 0.5f) / size, 0.0f).xyz * 2.0f - 1.0f;
    return mul(float4(worldNormal, 0.0f), viewFromWorld).xyz;
}

float3 LoadAndReconstructViewSpacePosition(float2 uv, float sampleMipLevel)
{
    const float viewZ = depthChain.SampleLevel(depthChainSampler, uv * depthUvScale.xy, sampleMipLevel);
    return SsaoViewPositionAt(uv, viewZ);
}

// WGSL's insertBits(bitmask, 0xFFFFFFFF, offset, count): the count bits from offset set, both clamped to 32 bits.
uint SetBits(uint bitmask, uint offset, uint count)
{
    const uint o = min(offset, 32u);
    const uint c = min(count, 32u - o);
    const uint bits = c >= 32u ? 0xFFFFFFFFu : ((1u << c) - 1u) << o;
    return bitmask | bits;
}

// Bevy's updateSectors (ssao.wesl:96-106).
uint UpdateSectors(float minHorizon, float maxHorizon, float samplesPerSlice, uint bitmask)
{
    const uint startHorizon = uint(minHorizon * samplesPerSlice);
    const uint angleHorizon = uint(ceil((maxHorizon - minHorizon) * samplesPerSlice));
    return SetBits(bitmask, startHorizon, angleHorizon);
}

// Bevy's processSample (ssao.wesl:108-126).
uint ProcessSample(float3 deltaPosition, float3 viewVec, float samplingDirection, float2 n, float samplesPerSlice, uint bitmask)
{
    const float3 deltaPositionBackFace = deltaPosition - viewVec * settings.y;
    float2 frontBackHorizon = float2(SsaoFastAcos(dot(normalize(deltaPosition), viewVec)),
                                     SsaoFastAcos(dot(normalize(deltaPositionBackFace), viewVec)));
    frontBackHorizon = saturate(mad(float2(samplingDirection, samplingDirection), -frontBackHorizon * (1.0f / kSsaoPi), n));
    frontBackHorizon = samplingDirection >= 0.0f ? frontBackHorizon.yx : frontBackHorizon.xy;
    return UpdateSectors(frontBackHorizon.x, frontBackHorizon.y, samplesPerSlice, bitmask);
}

[numthreads(8, 8, 1)]
void main(uint3 globalId : SV_DispatchThreadID)
{
    const int2 pixel = int2(globalId.xy);
    if (any(pixel >= int2(viewport.zw))) return;
    const float sliceCount = float(counts.x);
    const float samplesPerSliceSide = float(counts.y);
    const float2 uv = (float2(pixel) + 0.5f) / viewport.zw;

    // Moved toward the camera by more than a 16-bit float's step at that depth (Bevy adds 0.00001 to its reverse-Z
    // depth against the same imprecision).
    const float pixelDepth = NeighbouringDepthDifferences(pixel) * 0.999f;
    const float3 pixelPosition = SsaoViewPositionAt(uv, pixelDepth);
    const float3 pixelNormal = LoadNormalViewSpace(pixel);
    const float3 viewVec = normalize(-pixelPosition);

    const float2 noise = LoadNoise(pixel);
    const float safeRadius = max(settings.x, 0.0001f);
    // GYO's view space looks down +z (Bevy's down -z: its -0.5 and z's sign cancel).
    const float sampleScale = (0.5f * safeRadius * settings.z) / abs(pixelPosition.z);

    uint occludedSampleCount = 0u;
    for (float sliceT = 0.0f; sliceT < sliceCount; sliceT += 1.0f)
    {
        const float slice = sliceT + noise.x;
        const float phi = (kSsaoPi / sliceCount) * slice;
        const float2 omega = float2(cos(phi), sin(phi));

        const float3 direction = float3(omega, 0.0f);
        const float3 orthographicDirection = direction - dot(direction, viewVec) * viewVec;
        const float3 axis = cross(direction, viewVec);
        const float3 projectedNormal = pixelNormal - axis * dot(pixelNormal, axis);
        const float projectedNormalLength = length(projectedNormal);

        const float signNorm = sign(dot(orthographicDirection, projectedNormal));
        const float cosNorm = saturate(dot(projectedNormal, viewVec) / projectedNormalLength);
        const float nValue = (kSsaoHalfPi - signNorm * SsaoFastAcos(cosNorm)) * (1.0f / kSsaoPi);
        const float2 n = float2(nValue, nValue);

        uint bitmask = 0u;
        const float2 sampleMul = float2(omega.x, -omega.y) * sampleScale;
        for (float sampleT = 0.0f; sampleT < samplesPerSliceSide; sampleT += 1.0f)
        {
            float sampleNoise = (sliceT + sampleT * samplesPerSliceSide) * 0.6180339887498948482f;
            sampleNoise = frac(noise.y + sampleNoise);
            float s = (sampleT + sampleNoise) / samplesPerSliceSide;
            s *= s;
            const float2 sampleOffset = s * sampleMul;
            // The nearest level (Bevy's linear_clamp_sampler takes its levels by the nearest, ssao/mod.rs:347-351; the
            // backend's linear sampler blends two, so the level is rounded here).
            const float sampleMipLevel = floor(clamp(log2(length(sampleOffset * viewport.zw)) - 3.3f, 0.0f, 5.0f) + 0.5f);
            const float3 samplePosition1 = LoadAndReconstructViewSpacePosition(uv + sampleOffset, sampleMipLevel);
            const float3 samplePosition2 = LoadAndReconstructViewSpacePosition(uv - sampleOffset, sampleMipLevel);
            bitmask = ProcessSample(samplePosition1 - pixelPosition, viewVec, -1.0f, n, samplesPerSliceSide * 2.0f, bitmask);
            bitmask = ProcessSample(samplePosition2 - pixelPosition, viewVec, 1.0f, n, samplesPerSliceSide * 2.0f, bitmask);
        }
        occludedSampleCount += countbits(bitmask);
    }

    float visibility = 1.0f - float(occludedSampleCount) / (sliceCount * 2.0f * samplesPerSliceSide);
    visibility = clamp(visibility, 0.03f, 1.0f);
    noisyOcclusion[pixel] = visibility;
}
