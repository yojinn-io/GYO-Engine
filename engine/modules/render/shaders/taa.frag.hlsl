// Ported from Bevy (bevy_anti_alias/src/taa/taa.wesl; 6a911653f), modified. MIT License: licenses/Bevy-LICENSE-MIT.txt.
// In it, the YCoCg and clipping functions are Playdead's (MIT: licenses/Playdead-temporal-LICENSE.txt) and the
// Catmull-Rom filter is after MJP's (MIT: licenses/MJP-gists-LICENSE.txt). Tonemap and ReverseTonemap are the formulas of
// AMD's article "Optimized Reversible Tonemapper for Resolve" (gpuopen.com): its licence is not confirmed.
// The TAA pass, fragment stage (render-pipeline D declaration 3.3 point 6; ShaderAbi.hpp's kTaa*): a camera's picture
// this frame blended with its history, ported from Bevy's bevy_anti_alias/src/taa/taa.wesl step for step (its
// references: Karis 2014, "High Quality Temporal Supersampling"; Playdead's TemporalReprojection.shader, MIT, for the
// YCoCg functions; Catmull-Rom by MJP). Writes the camera's next picture (SV_Target0) and its next history
// (SV_Target1, the confidence in its alpha). Two differences:
// - Depth: GYO's clip depth is 0 at the near plane (math's MakePerspective), Bevy's reversed one 1, so the closest of
//   the five depths is the least here, the greatest there.
// - A picture of bytes (a camera without Hdr) holds sRGB-encoded texels read as stored, so it is blended as encoded
//   (Bevy's sRGB view target is read as linear light); its history of bytes holds a confidence of 1 at most, as
//   Bevy's of the same format, so its blend rate stays the default.
// Inputs: t0 the picture (nearest), t1 the history the frame before wrote (linear; the picture again on a reset, not
// sampled), t2 the camera's motion (Rg16Float, uv units this frame less the frame before), t3 its depth. Parameters:
// x 1 on a reset (Bevy's RESET variant), y 1 for a picture of linear light (Bevy's TONEMAP: blended tonemapped and
// tonemapped back), z, w 0.
#include "Fullscreen.hlsli"

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);
Texture2D<float4> history : register(t1, space2);
SamplerState historySampler : register(s1, space2);
Texture2D<float4> motion : register(t2, space2);
SamplerState motionSampler : register(s2, space2);
Texture2D<float> depth : register(t3, space2);
SamplerState depthSampler : register(s3, space2);

cbuffer TaaParameters : register(b0, space3)
{
    float4 lanes;
};

struct TaaOutput
{
    float4 picture : SV_Target0;
    float4 history : SV_Target1;
};

// How much of this frame's sample a pixel takes: with no confidence in its history, and at the least.
static const float kDefaultHistoryBlendRate = 0.1f;
static const float kMinHistoryBlendRate = 0.015f;

float Max3(float3 x)
{
    return max(x.r, max(x.g, x.b));
}

float3 Tonemap(float3 colour)
{
    return colour / (Max3(colour) + 1.0f);
}

float3 ReverseTonemap(float3 colour)
{
    return colour / (1.0f - Max3(colour));
}

float3 RgbToYCoCg(float3 rgb)
{
    const float y = (rgb.r / 4.0f) + (rgb.g / 2.0f) + (rgb.b / 4.0f);
    const float co = (rgb.r / 2.0f) - (rgb.b / 2.0f);
    const float cg = (-rgb.r / 4.0f) + (rgb.g / 2.0f) - (rgb.b / 4.0f);
    return float3(y, co, cg);
}

float3 YCoCgToRgb(float3 ycocg)
{
    const float r = ycocg.x + ycocg.y - ycocg.z;
    const float g = ycocg.x + ycocg.z;
    const float b = ycocg.x - ycocg.y - ycocg.z;
    return saturate(float3(r, g, b));
}

float3 ClipTowardsAabbCentre(float3 historyColour, float3 aabbMin, float3 aabbMax)
{
    const float3 pClip = 0.5f * (aabbMax + aabbMin);
    const float3 eClip = 0.5f * (aabbMax - aabbMin) + 0.00000001f;
    const float3 vClip = historyColour - pClip;
    const float maUnit = Max3(abs(vClip / eClip));
    return maUnit > 1.0f ? pClip + (vClip / maUnit) : historyColour;
}

float3 SampleHistory(float u, float v)
{
    return history.SampleLevel(historySampler, float2(u, v), 0.0f).rgb;
}

float3 SamplePicture(float2 uv)
{
    float3 colour = picture.SampleLevel(pictureSampler, uv, 0.0f).rgb;
    if (lanes.y > 0.5f) colour = Tonemap(colour);
    return RgbToYCoCg(colour);
}

TaaOutput main(FullscreenVarying input)
{
    float width;
    float height;
    picture.GetDimensions(width, height);
    const float2 textureSize = float2(width, height);
    const float2 texelSize = 1.0f / textureSize;
    const float2 uv = input.position.xy * texelSize;
    const bool linearLight = lanes.y > 0.5f;

    const float4 originalColour = picture.SampleLevel(pictureSampler, uv, 0.0f);
    float3 currentColour = originalColour.rgb;
    if (linearLight) currentColour = Tonemap(currentColour);

    float historyConfidence = 1.0f / kMinHistoryBlendRate;
    if (lanes.x < 0.5f) {
        // The closest of five depths gives the motion (edges of moving things alias less).
        const float2 offset = texelSize * 2.0f;
        const float2 uvTl = uv + float2(-offset.x, offset.y);
        const float2 uvTr = uv + float2(offset.x, offset.y);
        const float2 uvBl = uv + float2(-offset.x, -offset.y);
        const float2 uvBr = uv + float2(offset.x, -offset.y);
        float2 closestUv = uv;
        float closestDepth = depth.SampleLevel(depthSampler, uv, 0.0f);
        const float dTl = depth.SampleLevel(depthSampler, uvTl, 0.0f);
        const float dTr = depth.SampleLevel(depthSampler, uvTr, 0.0f);
        const float dBl = depth.SampleLevel(depthSampler, uvBl, 0.0f);
        const float dBr = depth.SampleLevel(depthSampler, uvBr, 0.0f);
        if (dTl < closestDepth) {
            closestUv = uvTl;
            closestDepth = dTl;
        }
        if (dTr < closestDepth) {
            closestUv = uvTr;
            closestDepth = dTr;
        }
        if (dBl < closestDepth) {
            closestUv = uvBl;
            closestDepth = dBl;
        }
        if (dBr < closestDepth) closestUv = uvBr;
        const float2 closestMotion = motion.SampleLevel(motionSampler, closestUv, 0.0f).rg;

        // The history where this pixel was, by five Catmull-Rom taps (the corners left out).
        const float2 historyUv = uv - closestMotion;
        const float2 samplePosition = historyUv * textureSize;
        const float2 texelCentre = floor(samplePosition - 0.5f) + 0.5f;
        const float2 f = samplePosition - texelCentre;
        const float2 w0 = f * (-0.5f + f * (1.0f - 0.5f * f));
        const float2 w1 = 1.0f + f * f * (-2.5f + 1.5f * f);
        const float2 w2 = f * (0.5f + f * (2.0f - 1.5f * f));
        const float2 w3 = f * f * (-0.5f + 0.5f * f);
        const float2 w12 = w1 + w2;
        const float2 texel0 = (texelCentre - 1.0f) * texelSize;
        const float2 texel3 = (texelCentre + 2.0f) * texelSize;
        const float2 texel12 = (texelCentre + (w2 / w12)) * texelSize;
        float3 historyColour = SampleHistory(texel12.x, texel0.y) * w12.x * w0.y;
        historyColour += SampleHistory(texel0.x, texel12.y) * w0.x * w12.y;
        historyColour += SampleHistory(texel12.x, texel12.y) * w12.x * w12.y;
        historyColour += SampleHistory(texel3.x, texel12.y) * w3.x * w12.y;
        historyColour += SampleHistory(texel12.x, texel3.y) * w12.x * w3.y;

        // The history clipped to the 3x3 neighbourhood's YCoCg variance (less ghosting).
        const float3 sTl = SamplePicture(uv + float2(-texelSize.x, texelSize.y));
        const float3 sTm = SamplePicture(uv + float2(0.0f, texelSize.y));
        const float3 sTr = SamplePicture(uv + float2(texelSize.x, texelSize.y));
        const float3 sMl = SamplePicture(uv + float2(-texelSize.x, 0.0f));
        const float3 sMm = RgbToYCoCg(currentColour);
        const float3 sMr = SamplePicture(uv + float2(texelSize.x, 0.0f));
        const float3 sBl = SamplePicture(uv + float2(-texelSize.x, -texelSize.y));
        const float3 sBm = SamplePicture(uv + float2(0.0f, -texelSize.y));
        const float3 sBr = SamplePicture(uv + float2(texelSize.x, -texelSize.y));
        const float3 moment1 = sTl + sTm + sTr + sMl + sMm + sMr + sBl + sBm + sBr;
        const float3 moment2 = sTl * sTl + sTm * sTm + sTr * sTr + sMl * sMl + sMm * sMm + sMr * sMr + sBl * sBl + sBm * sBm + sBr * sBr;
        const float3 mean = moment1 / 9.0f;
        const float3 variance = moment2 / 9.0f - mean * mean;
        const float3 deviation = sqrt(max(variance, float3(0.0f, 0.0f, 0.0f)));
        historyColour = YCoCgToRgb(ClipTowardsAabbCentre(RgbToYCoCg(historyColour), mean - deviation, mean + deviation));

        // The confidence in the history grows while the pixel stands still, and starts again when it moves.
        historyConfidence = history.SampleLevel(historySampler, uv, 0.0f).a;
        const float2 pixelMotion = abs(closestMotion) * textureSize;
        historyConfidence = (pixelMotion.x < 0.01f && pixelMotion.y < 0.01f) ? historyConfidence + 10.0f : 1.0f;
        float currentFactor = clamp(1.0f / historyConfidence, kMinHistoryBlendRate, kDefaultHistoryBlendRate);
        // No history where the motion points off the picture.
        if (any(saturate(historyUv) != historyUv)) {
            currentFactor = 1.0f;
            historyConfidence = 1.0f;
        }
        currentColour = lerp(historyColour, currentColour, currentFactor);
    }

    TaaOutput output;
    output.history = float4(currentColour, historyConfidence);
    if (linearLight) currentColour = ReverseTonemap(currentColour);
    output.picture = float4(currentColour, originalColour.a);
    return output;
}
