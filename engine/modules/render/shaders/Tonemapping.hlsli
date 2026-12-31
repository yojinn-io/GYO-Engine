// Ported from Bevy (bevy_core_pipeline/src/tonemapping.wesl; bevy_render/src/color_operations.wesl, maths.wesl;
// 6a911653f), modified. MIT License: licenses/Bevy-LICENSE-MIT.txt. In it, the ACES fit is Stephen Hill's, from MJP's
// BakingLab (MIT: licenses/BakingLab-LICENSE.txt), and PBR Neutral is Khronos' pbrNeutral.glsl, modified (Copyright
// 2024 The Khronos Group, Inc.; Apache License 2.0: licenses/Khronos-ToneMapping-LICENSE.txt). SectionalColorGrading:
// the same order, conditions and constants as Blender's compositor (COM_ColorCorrectionOperation.cc, GPL-2.0-or-later),
// which Bevy's comment names as the source of its formulas; Bevy publishes it under the MIT License. Its licence is not
// confirmed; the function is to be replaced by our own. The somewhat boring display transform is Tomasz Stachowiak's:
// no licence of its own found, not confirmed.
#ifndef GYO_RENDER_TONEMAPPING_INCLUDED
#define GYO_RENDER_TONEMAPPING_INCLUDED
// The tonemapping curves (render-pipeline declaration section 16): Bevy's, bevy_core_pipeline/src/tonemapping.wesl at
// 6a911653f. The C++ side is the tests' reference (tests/common/render/TonemappingReference.hpp) and ShaderAbi.hpp
// (Design Invariant RD-4). The tonemapping pass includes it; so will a lit material that tonemaps in its own shader on
// a camera without Hdr (Bevy's TONEMAP_IN_SHADER, B4).

// Tonemapping::Method's values: one list for both sides (the path is from this directory, the include directory).
#include "../include/engine/render/TonemappingMethods.h"
#include "ColorGrading.hlsli"

#define GYO_TONEMAP_PI 3.14159265358979f
#define GYO_TONEMAP_FRAC_PI_3 1.04719755119660f

// Rec. 709 luminance (tonemapping.wesl:236-238).
float TonemappingLuminance(float3 c)
{
    return dot(c, float3(0.2126f, 0.7152f, 0.0722f));
}

// tonemapping.wesl:240-249; black stays black (Bevy's divides 0 by 0 there).
float3 TonemapReinhardLuminance(float3 c)
{
    const float before = TonemappingLuminance(c);
    if (before <= 0.0f)
    {
        return float3(0.0f, 0.0f, 0.0f);
    }
    const float after = before / (1.0f + before);
    return c * (after / before);
}

// tonemapping.wesl:106-140: row vector times the matrices of the columns given there.
float3 TonemapAcesFitted(float3 c)
{
    const float3 rrt = float3(dot(c, float3(0.59719f, 0.35458f, 0.04823f)), dot(c, float3(0.07600f, 0.90834f, 0.01566f)),
                              dot(c, float3(0.02840f, 0.13383f, 0.83777f)));
    const float3 fitted = (rrt * (rrt + 0.0245786f) - 0.000090537f) / (rrt * (0.983729f * rrt + 0.4329510f) + 0.238081f);
    const float3 odt = float3(dot(fitted, float3(1.60475f, -0.53108f, -0.07367f)), dot(fitted, float3(-0.10208f, 1.10813f, -0.00605f)),
                              dot(fitted, float3(-0.00327f, -0.07276f, 1.07602f)));
    return saturate(odt);
}

// tonemapping.wesl:48-56 (the branch in use) and 39-80.
float3 BoringCurve(float3 v)
{
    return 1.0f - exp(-v);
}

float3 TonemapSomewhatBoringDisplayTransform(float3 c)
{
    const float3 ycbcr = float3(dot(c, float3(0.2126f, 0.7152f, 0.0722f)), dot(c, float3(-0.1146f, -0.3854f, 0.5f)),
                                dot(c, float3(0.5f, -0.4542f, -0.0458f)));
    const float bt = BoringCurve(length(ycbcr.yz) * 2.4f).x;
    float desat = max((bt - 0.7f) * 0.8f, 0.0f);
    desat *= desat;
    const float3 desatColour = lerp(c, ycbcr.xxx, desat);
    const float tmLuma = BoringCurve(ycbcr.xxx).x;
    const float3 tm0 = c * max(0.0f, tmLuma / max(1e-5f, TonemappingLuminance(c)));
    const float3 tm1 = BoringCurve(desatColour);
    return lerp(tm0, tm1, bt * bt) * 0.97f;
}

// tonemapping.wesl:258-301.
float3 TonemapKhronosPbrNeutral(float3 c)
{
    const float startCompression = 0.8f - 0.04f;
    const float desaturation = 0.15f;
    const float x = min(c.r, min(c.g, c.b));
    const float offset = x < 0.08f ? x - 6.25f * x * x : 0.04f;
    const float3 offsetColour = c - offset;
    const float peak = max(offsetColour.r, max(offsetColour.g, offsetColour.b));
    if (peak < startCompression)
    {
        return offsetColour;
    }
    const float d = 1.0f - startCompression;
    const float newPeak = 1.0f - d * d / (peak + d - startCompression);
    const float3 colour = offsetColour * (newPeak / peak);
    const float g = 1.0f - 1.0f / (desaturation * (peak - newPeak) + 1.0f);
    return lerp(colour, float3(newPeak, newPeak, newPeak), g);
}

// The method's curve on linear light, negative channels taken as 0 first (the curve part of Bevy's tone_mapping,
// tonemapping.wesl:404-421; ToneMapping below grades around it). Linear and None: no curve. Not clamped.
float3 Tonemap(uint method, float3 linearLight)
{
    const float3 c = max(linearLight, 0.0f);
    switch (method)
    {
    case GYO_TONEMAP_REINHARD:
        return c / (1.0f + c);
    case GYO_TONEMAP_REINHARD_LUMINANCE:
        return TonemapReinhardLuminance(c);
    case GYO_TONEMAP_ACES_FITTED:
        return TonemapAcesFitted(c);
    case GYO_TONEMAP_SOMEWHAT_BORING_DISPLAY_TRANSFORM:
        return TonemapSomewhatBoringDisplayTransform(c);
    case GYO_TONEMAP_KHRONOS_PBR_NEUTRAL:
        return TonemapKhronosPbrNeutral(c);
    case GYO_TONEMAP_LINEAR:
    case GYO_TONEMAP_NONE:
    default:
        return c;
    }
}

// bevy_render/src/maths.wesl:139-141.
float3 Powsafe(float3 c, float power)
{
    return pow(abs(c), power) * sign(c);
}

// bevy_render/src/color_operations.wesl:409-432: hue in [0, 2pi), saturation and value in [0, 1]. A grey's hue is 0
// (Bevy's divides 0 by 0 there).
float3 RgbToHsv(float3 rgb)
{
    const float xMax = max(rgb.r, max(rgb.g, rgb.b));
    const float xMin = min(rgb.r, min(rgb.g, rgb.b));
    const float c = xMax - xMin;
    float3 swizzle = float3(rgb.rg, 4.0f);
    if (xMax == rgb.r)
    {
        swizzle = float3(rgb.gb, 0.0f);
    }
    else if (xMax == rgb.g)
    {
        swizzle = float3(rgb.br, 2.0f);
    }
    const float h = c > 0.0f ? GYO_TONEMAP_FRAC_PI_3 * frac(((swizzle.x - swizzle.y) / c + swizzle.z) / 6.0f) * 6.0f : 0.0f;
    const float s = xMax > 0.0f ? c / xMax : 0.0f;
    return float3(h, s, xMax);
}

// color_operations.wesl:397-401 (WGSL's % on floats is HLSL's fmod).
float3 HsvToRgb(float3 hsv)
{
    const float3 k = fmod(float3(5.0f, 3.0f, 1.0f) + hsv.x / GYO_TONEMAP_FRAC_PI_3, 6.0f);
    return hsv.z - hsv.z * hsv.y * max(float3(0.0f, 0.0f, 0.0f), min(k, min(4.0f - k, float3(1.0f, 1.0f, 1.0f))));
}

// tonemapping.wesl:155-158.
float3 TonemappingSaturation(float3 colour, float amount)
{
    const float luma = TonemappingLuminance(colour);
    return lerp(float3(luma, luma, luma), colour, amount);
}

// tonemapping.wesl:313-371: the shadows', midtones' and highlights' grading by the colour's level (the mean of its
// channels), blended over a margin of 0.1 about the midtones' range; then the exposure.
float3 SectionalColorGrading(float3 colour, GpuColorGrading grading)
{
    const float margin = 0.1f;
    const float marginDiv = 0.5f / margin;
    const float level = (colour.r + colour.g + colour.b) / 3.0f;
    const float2 range = grading.midtonesRange.xy;
    float3 levels = float3(0.0f, 0.0f, 0.0f);
    if (level < range.x - margin)
    {
        levels.x = 1.0f;
    }
    else if (level < range.x + margin)
    {
        levels.y = (level - range.x) * marginDiv + 0.5f;
        levels.z = 1.0f - levels.y;
    }
    else if (level < range.y - margin)
    {
        levels.y = 1.0f;
    }
    else if (level < range.y + margin)
    {
        levels.z = (level - range.y) * marginDiv + 0.5f;
        levels.y = 1.0f - levels.z;
    }
    else
    {
        levels.z = 1.0f;
    }
    const float contrast = dot(levels, grading.contrast.xyz);
    const float saturation = dot(levels, grading.saturation.xyz);
    const float gamma = dot(levels, grading.gamma.xyz);
    const float gain = dot(levels, grading.gain.xyz);
    const float lift = dot(levels, grading.lift.xyz);
    const float luma = TonemappingLuminance(colour);
    colour = luma + saturation * (colour - luma);
    colour = 0.5f + (colour - 0.5f) * contrast;
    colour = Powsafe(colour * gain + lift, 1.0f / gamma);
    colour = colour * exp2(grading.exposureHueSaturationParts.x);
    return max(colour, 0.0f);
}

// The camera's tonemapping on linear light (Bevy's tone_mapping, tonemapping.wesl:373-428): negative channels taken as
// 0; the hue rotated, the white balance, the sections (or only the exposure), each when it runs; the curve; the
// saturation after it. None grades nothing (Bevy's None runs no tonemapping). Not clamped.
float3 ToneMapping(uint method, float3 linearLight, GpuColorGrading grading)
{
    float3 c = max(linearLight, 0.0f);
    if (method == GYO_TONEMAP_NONE)
    {
        return c;
    }
    const uint parts = (uint)grading.exposureHueSaturationParts.w;
    if ((parts & 1u) != 0u)
    {
        float3 hsv = RgbToHsv(c);
        hsv.x = fmod(hsv.x + grading.exposureHueSaturationParts.y, 2.0f * GYO_TONEMAP_PI);
        c = HsvToRgb(hsv);
    }
    if ((parts & 2u) != 0u)
    {
        c = max(float3(dot(grading.balance[0].xyz, c), dot(grading.balance[1].xyz, c), dot(grading.balance[2].xyz, c)), 0.0f);
    }
    if ((parts & 4u) != 0u)
    {
        c = SectionalColorGrading(c, grading);
    }
    else
    {
        c = c * exp2(grading.exposureHueSaturationParts.x);
    }
    c = Tonemap(method, c);
    return TonemappingSaturation(c, grading.exposureHueSaturationParts.z);
}
#endif
