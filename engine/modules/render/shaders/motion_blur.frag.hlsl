// Ported from Bevy (bevy_post_process/src/motion_blur/motion_blur.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// The motion blur pass, fragment stage (render-pipeline G declaration 2.3 point 6; ShaderAbi.hpp's kMotionBlur*): Bevy's
// motion_blur.wesl (bevy_post_process/src/motion_blur, at 6a911653f) step for step: each pixel averages the picture
// along its exposure vector (its motion times the shutter angle), 2 * samples samples jittered by interleaved gradient
// noise, a sample in front of it dropped unless its own motion could have carried it over the pixel (no background
// bleeding over a still foreground). Differences:
// - Depth: GYO's clip depth is 0 at the near plane and 1 at the far one, the clear depth 1 (Bevy's reversed: 0 the
//   background). A sample is behind the pixel when its depth is greater, and the background's is 1.
// - The noise's frame: the camera's frames since its history started (CameraHistory::frame), Bevy's the global count.
// - Motion and depth are read at the texel a sample falls in (Bevy reads the depth so, its motion linearly: GYO's motion
//   target is read between its texels by the nearest, Prepass.cpp).
// - A sample or the pixel not moving (a speed of 0) is not similar in motion (Bevy's 0 / 0 there is undefined).
// - A sample's texel is clamped to the picture (a sample at uv 1 reads the last texel; Bevy's textureLoad there reads
//   past it).
// Inputs: t0 the camera's picture (linear between texels), t1 its motion (Rg16Float, uv units this frame less the frame
// before), t2 its depth.
#include "Fullscreen.hlsli"
#include "Noise.hlsli"

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);
Texture2D<float4> motion : register(t1, space2);
SamplerState motionSampler : register(s1, space2);
Texture2D<float> depth : register(t2, space2);
SamplerState depthSampler : register(s2, space2);

cbuffer MotionBlurParameters : register(b0, space3)
{
    float4 motionBlurLanes;  // shutter angle, samples, frame modulo 64, 0 (ShaderAbi.hpp's MotionBlurParameters)
};

float2 MotionAt(int2 texel, float2 size)
{
    return motion.SampleLevel(motionSampler, (float2(texel) + 0.5f) / size, 0.0f).xy;
}

float DepthAt(int2 texel, float2 size)
{
    return depth.SampleLevel(depthSampler, (float2(texel) + 0.5f) / size, 0.0f);
}

float4 main(FullscreenVarying input) : SV_Target0
{
    float2 size;
    picture.GetDimensions(size.x, size.y);
    const int2 fragCoords = int2(input.position.xy);
    const float2 uv = input.position.xy / size;
    const float4 baseColor = picture.SampleLevel(pictureSampler, uv, 0.0f);
    const float2 thisMotion = MotionAt(fragCoords, size);
    const float thisDepth = DepthAt(fragCoords, size);
    const float shutterAngle = motionBlurLanes.x;
    const float2 exposure = shutterAngle * thisMotion;
    float4 accumulator = float4(0.0f, 0.0f, 0.0f, 0.0f);
    float weightTotal = 0.0f;
    const int n = int(motionBlurLanes.y);
    const float noise = InterleavedGradientNoise(float2(fragCoords), uint(motionBlurLanes.z));
    for (int i = -n; i < n; ++i) {
        const float2 stepVector = 0.5f * exposure * (float(i) + noise) / float(n);
        const float2 sampleUv = uv + stepVector;
        if (sampleUv.x < 0.0f || sampleUv.x > 1.0f || sampleUv.y < 0.0f || sampleUv.y > 1.0f) continue;
        const int2 sampleCoords = min(int2(sampleUv * size), int2(size) - 1);
        const float4 sampleColor = picture.SampleLevel(pictureSampler, sampleUv, 0.0f);
        const float2 sampleMotion = MotionAt(sampleCoords, size);
        const float sampleDepth = DepthAt(sampleCoords, size);
        float weight = 1.0f;
        const bool behind = sampleDepth > thisDepth && sampleDepth < 1.0f;
        if (sampleDepth != 1.0f && !behind) {
            const float fragSpeed = length(stepVector);
            const float sampleSpeed = length(sampleMotion) / 2.0f;
            const float speeds = fragSpeed * sampleSpeed * 2.0f;
            const float similarity = speeds > 0.0f ? saturate(abs(dot(stepVector, sampleMotion) / speeds)) : 0.0f;
            if (sampleSpeed * similarity < fragSpeed) weight = 0.0f;
        }
        weightTotal += weight;
        accumulator += weight * sampleColor;
    }
    const float2 movedPixels = thisMotion * size;
    if (weightTotal <= 0.0f || dot(movedPixels, movedPixels) < 1.0f) return baseColor;
    return accumulator / weightTotal;
}
