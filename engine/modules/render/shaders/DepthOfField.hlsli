// Ported from Bevy (bevy_post_process/src/dof/dof.wesl, bevy_post_process/src/gaussian_blur.wesl; 6a911653f), modified.
// MIT License: licenses/Bevy-LICENSE-MIT.txt.
#ifndef GYO_RENDER_DEPTH_OF_FIELD_INCLUDED
#define GYO_RENDER_DEPTH_OF_FIELD_INCLUDED
// The depth of field passes' shared ABI and kernels (render-pipeline G declaration 1.2 point 4; ShaderAbi.hpp's
// kDepthOfField* and DepthOfFieldParameters), ported from Bevy's dof.wesl and gaussian_blur.wesl
// (bevy_post_process/src at 6a911653f) step for step. Each pass's first input is the camera's current picture (t0, read
// between its texels linearly, clamped at its edges); its depth is its last input, which each pass declares. Two
// differences from Bevy:
// - Depth: GYO's clip depth is 0 at the near plane and 1 at a finite far plane (math's MakePerspective), Bevy's reversed
//   with its far plane at infinity: the distance is taken from the projection's z and w terms, so the background
//   (depth 1) is at the far plane, clamped to maxDepth as Bevy's. Bevy's perspective s / d is the clip w at the focal
//   distance over the w at the distance (1 for an orthographic projection): no projection kind is told apart.
// - Weights: a circle just above 0 (a depth a rounding off the focal plane) gives the Gaussian a support of 1 and
//   weights that underflow to 0, whose w1 / (w0 + w1) is 0 / 0 in Bevy's; the loop stops at the first weight of 0 (the
//   weights fall with the distance, so none after it counts).
// - Alpha: a picture is premultiplied and may be transparent (a camera drawn over another), so the four channels are
//   blurred alike; Bevy writes alpha 1.
#include "Fullscreen.hlsli"

Texture2D<float4> dofPicture : register(t0, space2);
SamplerState dofPictureSampler : register(s0, space2);

cbuffer DepthOfFieldParameters : register(b0, space3)
{
    // The focal distance, the circle of confusion's scale, its largest diameter in pixels, the farthest distance.
    float4 lens;
    // The projection's clip z and clip w of a view distance d: clip z = x * d + y, clip w = z * d + w (ShaderAbi's
    // DepthOfFieldParameters::projection).
    float4 projection;
    // x, y: a Gaussian pass's direction in pixels.
    float4 direction;
};

// cos(-30 degrees), sin(-30 degrees), cos(-150 degrees), sin(-150 degrees): the bokeh's diagonals.
static const float2 kDiagonalA = float2(0.8660254037844387f, -0.5f);
static const float2 kDiagonalB = float2(-0.8660254037844387f, -0.5f);

float2 DofPictureSize()
{
    float width;
    float height;
    dofPicture.GetDimensions(width, height);
    return float2(width, height);
}

// The Gaussian's sigma per pixel of the circle and its support per sigma (gaussian_blur.wesl).
static const float kSigmaPerCircle = 0.25f;
static const float kSupportPerSigma = 1.5f;

// The distance in front of the camera of a depth of its picture (the projection's z and w rows solved for view z).
float DofDistance(float depth)
{
    return (projection.y - depth * projection.w) / (depth * projection.z - projection.x);
}

// The projection's clip w at a view distance.
float DofClipW(float distance)
{
    return projection.z * distance + projection.w;
}

// Bevy's calculate_circle_of_confusion (dof.wesl:100-140): the diameter, in pixels of the picture's height, of the blur
// of a pixel of this depth.
float DofCircleOfConfusion(float depth)
{
    const float focus = lens.x;
    const float distance = min(DofDistance(depth), lens.w);
    const float coc = lens.y * abs(distance - focus) * DofClipW(focus) / DofClipW(distance);
    return clamp(coc * DofPictureSize().y, 0.0f, lens.z);
}

// The circle at a pixel of the picture, its depth read from depthTexture (the nearest sample).
float DofCircleAt(Texture2D<float> depthTexture, SamplerState depthSampler, float2 position)
{
    return DofCircleOfConfusion(depthTexture.SampleLevel(depthSampler, position / DofPictureSize(), 0.0f));
}

// Bevy's gaussian_blur (gaussian_blur.wesl): sigma a quarter of the circle, ceil(1.5 sigma) texels on each side, two
// texels a sample by the bilinear filter.
float4 DofGaussianBlur(float2 position, float coc, float2 pixelStep)
{
    const float sigma = coc * kSigmaPerCircle;
    const int support = int(ceil(sigma * kSupportPerSigma));
    const float2 size = DofPictureSize();
    const float2 uv = position / size;
    const float2 offset = pixelStep / size;
    const float expFactor = -1.0f / (2.0f * sigma * sigma);
    float4 sum = dofPicture.SampleLevel(dofPictureSampler, uv, 0.0f);
    float weightSum = 1.0f;
    for (int i = 1; i <= support; i += 2) {
        const float w0 = exp(expFactor * float(i) * float(i));
        const float w1 = exp(expFactor * float(i + 1) * float(i + 1));
        const float weight = w0 + w1;
        if (weight == 0.0f) break;
        const float2 uvOffset = offset * (float(i) + w1 / weight);
        sum += (dofPicture.SampleLevel(dofPictureSampler, uv + uvOffset, 0.0f) + dofPicture.SampleLevel(dofPictureSampler, uv - uvOffset, 0.0f)) * weight;
        weightSum += weight * 2.0f;
    }
    return sum / weightSum;
}

// Bevy's box_blur_a / box_blur_b (dof.wesl:152-190): round(coc / 2) + 1 texels of source from the pixel along
// pixelStep, one side only, averaged.
float4 DofBoxBlur(Texture2D<float4> source, SamplerState sourceSampler, float2 position, float coc, float2 pixelStep)
{
    const int support = int(round(coc * 0.5f));
    float width;
    float height;
    source.GetDimensions(width, height);
    const float2 size = float2(width, height);
    const float2 uv = position / size;
    const float2 offset = pixelStep / size;
    float4 sum = float4(0.0f, 0.0f, 0.0f, 0.0f);
    for (int i = 0; i <= support; i += 1) {
        sum += source.SampleLevel(sourceSampler, uv + offset * float(i), 0.0f);
    }
    return sum / (1.0f + float(support));
}
#endif
