// Ported from Bevy (bevy_anti_alias/src/fxaa/fxaa.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. Bevy's is after Rendu's and Fyrox's (MIT: licenses/Rendu-LICENSE.txt,
// licenses/Fyrox-LICENSE.txt) of NVIDIA's FXAA 3.11 (licenses/NVIDIA-FXAA-LICENSE.txt).
// The FXAA pass, fragment stage (render-pipeline D declaration 2.3 point 4; ShaderAbi.hpp's kFxaa*): NVIDIA's FXAA 3.11
// over a picture of bytes as large as the target, ported from Bevy's bevy_anti_alias/src/fxaa/fxaa.wesl (itself from
// Simon Rodriguez's cleaned version in Rendu, resources/common/shaders/screens/fxaa.frag, with mrDIMAS's tweaks in
// Fyrox), step for step but for two differences. One (marked below) is a step of the edge search Bevy takes back where
// Rendu takes it on. The other: a picture of bytes has sRGB-encoded texels read as stored, so the luma is taken of them
// as they are (FXAA 3.11 asks for a non-linear luma); a picture of linear light (a Hdr camera's, after its
// tonemapping) has its luma's square root taken, as Bevy does for its linear values (fxaa.wesl:60-61). Which, the
// parameters' lane 2 says (D declaration 3.10 point 2).
//
// MIT License
//
// Copyright (c) 2017 Simon Rodriguez
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit
// persons to whom the Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
// Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//
// NVIDIA's original FXAA 3.11 license (es3-kepler\FXAA/FXAA3_11.h, SDK Version v3.00):
//
// Copyright (c) 2014-2015, NVIDIA CORPORATION. All rights reserved.
//
// Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
// following conditions are met:
//  * Redistributions of source code must retain the above copyright notice, this list of conditions and the following
//    disclaimer.
//  * Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
//    following disclaimer in the documentation and/or other materials provided with the distribution.
//  * Neither the name of NVIDIA CORPORATION nor the names of its contributors may be used to endorse or promote products
//    derived from this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT
// SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
// PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
// LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//
//                    NVIDIA FXAA 3.11 by TIMOTHY LOTTES
#include "Fullscreen.hlsli"

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

cbuffer FxaaParameters : register(b0, space3)
{
    // x: the edge threshold (EDGE_THRESHOLD_MAX); y: its minimum (EDGE_THRESHOLD_MIN); z: 1 for a picture of linear
    // light, 0 for one of bytes; w: 0.
    float4 thresholds;
};

static const int kIterations = 12;
static const float kSubpixelQuality = 0.75f;

float Quality(int q)
{
    if (q == 5) return 1.5f;
    if (q >= 6 && q <= 9) return 2.0f;
    if (q == 10) return 4.0f;
    if (q == 11) return 8.0f;
    return 1.0f;
}

float Luma(float3 rgb)
{
    const float luma = dot(rgb, float3(0.299f, 0.587f, 0.114f));
    return thresholds.z > 0.5f ? sqrt(max(luma, 0.0f)) : luma;
}

float LumaAt(float2 uv)
{
    return Luma(picture.SampleLevel(pictureSampler, uv, 0.0f).rgb);
}

float LumaAt(float2 uv, int2 offset)
{
    return Luma(picture.SampleLevel(pictureSampler, uv, 0.0f, offset).rgb);
}

float4 main(FullscreenVarying input) : SV_Target0
{
    float width;
    float height;
    picture.GetDimensions(width, height);
    const float2 inverseScreenSize = 1.0f / float2(width, height);
    const float2 texCoord = input.position.xy * inverseScreenSize;

    const float4 centerSample = picture.SampleLevel(pictureSampler, texCoord, 0.0f);
    const float lumaCenter = Luma(centerSample.rgb);
    const float lumaDown = LumaAt(texCoord, int2(0, -1));
    const float lumaUp = LumaAt(texCoord, int2(0, 1));
    const float lumaLeft = LumaAt(texCoord, int2(-1, 0));
    const float lumaRight = LumaAt(texCoord, int2(1, 0));

    const float lumaMin = min(lumaCenter, min(min(lumaDown, lumaUp), min(lumaLeft, lumaRight)));
    const float lumaMax = max(lumaCenter, max(max(lumaDown, lumaUp), max(lumaLeft, lumaRight)));
    const float lumaRange = lumaMax - lumaMin;
    // Not an edge (too little contrast, or a dark area): as it is.
    if (lumaRange < max(thresholds.y, lumaMax * thresholds.x)) return centerSample;

    const float lumaDownLeft = LumaAt(texCoord, int2(-1, -1));
    const float lumaUpRight = LumaAt(texCoord, int2(1, 1));
    const float lumaUpLeft = LumaAt(texCoord, int2(-1, 1));
    const float lumaDownRight = LumaAt(texCoord, int2(1, -1));

    const float lumaDownUp = lumaDown + lumaUp;
    const float lumaLeftRight = lumaLeft + lumaRight;
    const float lumaLeftCorners = lumaDownLeft + lumaUpLeft;
    const float lumaDownCorners = lumaDownLeft + lumaDownRight;
    const float lumaRightCorners = lumaDownRight + lumaUpRight;
    const float lumaUpCorners = lumaUpRight + lumaUpLeft;

    const float edgeHorizontal = abs(-2.0f * lumaLeft + lumaLeftCorners) + abs(-2.0f * lumaCenter + lumaDownUp) * 2.0f +
                                 abs(-2.0f * lumaRight + lumaRightCorners);
    const float edgeVertical = abs(-2.0f * lumaUp + lumaUpCorners) + abs(-2.0f * lumaCenter + lumaLeftRight) * 2.0f +
                               abs(-2.0f * lumaDown + lumaDownCorners);
    const bool isHorizontal = edgeHorizontal >= edgeVertical;

    float stepLength = isHorizontal ? inverseScreenSize.y : inverseScreenSize.x;
    const float luma1 = isHorizontal ? lumaDown : lumaLeft;
    const float luma2 = isHorizontal ? lumaUp : lumaRight;
    const float gradient1 = luma1 - lumaCenter;
    const float gradient2 = luma2 - lumaCenter;
    const bool is1Steepest = abs(gradient1) >= abs(gradient2);
    const float gradientScaled = 0.25f * max(abs(gradient1), abs(gradient2));

    float lumaLocalAverage = 0.0f;
    if (is1Steepest) {
        stepLength = -stepLength;
        lumaLocalAverage = 0.5f * (luma1 + lumaCenter);
    } else {
        lumaLocalAverage = 0.5f * (luma2 + lumaCenter);
    }

    float2 currentUv = texCoord;
    float2 offset = float2(0.0f, 0.0f);
    if (isHorizontal) {
        currentUv.y += stepLength * 0.5f;
        offset.x = inverseScreenSize.x;
    } else {
        currentUv.x += stepLength * 0.5f;
        offset.y = inverseScreenSize.y;
    }

    float2 uv1 = currentUv - offset;
    float2 uv2 = currentUv + offset;
    float lumaEnd1 = LumaAt(uv1) - lumaLocalAverage;
    float lumaEnd2 = LumaAt(uv2) - lumaLocalAverage;
    bool reached1 = abs(lumaEnd1) >= gradientScaled;
    bool reached2 = abs(lumaEnd2) >= gradientScaled;
    bool reachedBoth = reached1 && reached2;
    // Bevy steps uv2 back here (uv2 - offset, fxaa.wesl); Rendu and Godot's port (tonemap.glsl, do_fxaa) step it on, as
    // every other step of uv2 does: the latter.
    uv1 = reached1 ? uv1 : uv1 - offset;
    uv2 = reached2 ? uv2 : uv2 + offset;

    if (!reachedBoth) {
        for (int i = 2; i < kIterations; ++i) {
            if (!reached1) lumaEnd1 = LumaAt(uv1) - lumaLocalAverage;
            if (!reached2) lumaEnd2 = LumaAt(uv2) - lumaLocalAverage;
            reached1 = abs(lumaEnd1) >= gradientScaled;
            reached2 = abs(lumaEnd2) >= gradientScaled;
            reachedBoth = reached1 && reached2;
            if (!reached1) uv1 -= offset * Quality(i);
            if (!reached2) uv2 += offset * Quality(i);
            if (reachedBoth) break;
        }
    }

    const float distance1 = isHorizontal ? texCoord.x - uv1.x : texCoord.y - uv1.y;
    const float distance2 = isHorizontal ? uv2.x - texCoord.x : uv2.y - texCoord.y;
    const bool isDirection1 = distance1 < distance2;
    const float distanceFinal = min(distance1, distance2);
    const float edgeThickness = distance1 + distance2;
    const bool isLumaCenterSmaller = lumaCenter < lumaLocalAverage;
    const bool correctVariation1 = (lumaEnd1 < 0.0f) != isLumaCenterSmaller;
    const bool correctVariation2 = (lumaEnd2 < 0.0f) != isLumaCenterSmaller;
    const bool correctVariation = isDirection1 ? correctVariation1 : correctVariation2;
    const float pixelOffset = -distanceFinal / edgeThickness + 0.5f;
    float finalOffset = correctVariation ? pixelOffset : 0.0f;

    // Sub-pixel shifting: the weighted average of the 3x3 lumas against the centre's.
    const float lumaAverage = (1.0f / 12.0f) * (2.0f * (lumaDownUp + lumaLeftRight) + lumaLeftCorners + lumaRightCorners);
    const float subPixelOffset1 = saturate(abs(lumaAverage - lumaCenter) / lumaRange);
    const float subPixelOffset2 = (-2.0f * subPixelOffset1 + 3.0f) * subPixelOffset1 * subPixelOffset1;
    const float subPixelOffsetFinal = subPixelOffset2 * subPixelOffset2 * kSubpixelQuality;
    finalOffset = max(finalOffset, subPixelOffsetFinal);

    float2 finalUv = texCoord;
    if (isHorizontal) {
        finalUv.y += finalOffset * stepLength;
    } else {
        finalUv.x += finalOffset * stepLength;
    }
    // All four channels, as the picture's colours are premultiplied: an edge's coverage is filtered with its colour
    // (Q-D2R-1 A; Bevy keeps the centre's alpha, its main texture being opaque).
    return picture.SampleLevel(pictureSampler, finalUv, 0.0f);
}
