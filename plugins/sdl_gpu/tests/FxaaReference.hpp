// Ported from Bevy (bevy_anti_alias/src/fxaa/fxaa.wesl; 6a911653f), modified. MIT License:
// engine/modules/render/licenses/Bevy-LICENSE-MIT.txt. Its own origins and their licences (NVIDIA's FXAA, Rendu, Fyrox):
// the head of render's shaders/fxaa.frag.hlsl.
#pragma once

// The tests' CPU reference of the FXAA pass (render's shaders/fxaa.frag.hlsl, step for step): over a picture of bytes or
// of linear light, sampled as sdl_gpu samples it (linear between texels, clamped to the edge), its thresholds as
// ShaderAbi's FxaaParameters gives them, its luma the square root of a linear picture's (Bevy's fxaa.wesl:60-61). sdl_gpu.fxaa
// compares the GPU's pixels with it (render-pipeline D declaration 2.4, D2-6; 3.10, D3-8).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace GYO::Plugins::SDLGPU::FxaaReference {

struct Image final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixels;  // RGBA bytes, rows from the top
    // A picture of linear light instead (RGBA, rows from the top), when not empty.
    std::vector<float> light;

    [[nodiscard]] bool Linear() const { return !light.empty(); }
    [[nodiscard]] std::array<float, 4> Texel(const int x, const int y) const {
        const int cx = std::clamp(x, 0, static_cast<int>(width) - 1);
        const int cy = std::clamp(y, 0, static_cast<int>(height) - 1);
        const std::size_t i = (static_cast<std::size_t>(cy) * width + static_cast<std::size_t>(cx)) * 4;
        if (Linear()) return {light[i], light[i + 1], light[i + 2], light[i + 3]};
        return {pixels[i] / 255.0F, pixels[i + 1] / 255.0F, pixels[i + 2] / 255.0F, pixels[i + 3] / 255.0F};
    }
    // Linear between the four nearest texels, clamped to the edge (SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE).
    [[nodiscard]] std::array<float, 4> Sample(const float u, const float v) const {
        const float x = u * static_cast<float>(width) - 0.5F;
        const float y = v * static_cast<float>(height) - 0.5F;
        const float x0 = std::floor(x);
        const float y0 = std::floor(y);
        const float fx = x - x0;
        const float fy = y - y0;
        const auto a = Texel(static_cast<int>(x0), static_cast<int>(y0));
        const auto b = Texel(static_cast<int>(x0) + 1, static_cast<int>(y0));
        const auto c = Texel(static_cast<int>(x0), static_cast<int>(y0) + 1);
        const auto d = Texel(static_cast<int>(x0) + 1, static_cast<int>(y0) + 1);
        std::array<float, 4> out{};
        for (std::size_t k = 0; k < 4; ++k) {
            const float top = a[k] + (b[k] - a[k]) * fx;
            const float bottom = c[k] + (d[k] - c[k]) * fx;
            out[k] = top + (bottom - top) * fy;
        }
        return out;
    }
};

inline float Luma(const std::array<float, 4>& c, const bool linear = false) {
    const float luma = c[0] * 0.299F + c[1] * 0.587F + c[2] * 0.114F;
    return linear ? std::sqrt(std::max(luma, 0.0F)) : luma;
}

inline float Quality(const int q) {
    if (q == 5) return 1.5F;
    if (q >= 6 && q <= 9) return 2.0F;
    if (q == 10) return 4.0F;
    if (q == 11) return 8.0F;
    return 1.0F;
}

// The pass's colour at pixel (px, py) of a target as large as image, as the picture holds it (bytes over 255, or light).
inline std::array<float, 4> ColourAt(const Image& image, const std::uint32_t px, const std::uint32_t py, const float threshold, const float thresholdMin) {
    constexpr int kIterations = 12;
    constexpr float kSubpixelQuality = 0.75F;
    const float invW = 1.0F / static_cast<float>(image.width);
    const float invH = 1.0F / static_cast<float>(image.height);
    const float tu = (static_cast<float>(px) + 0.5F) * invW;
    const float tv = (static_cast<float>(py) + 0.5F) * invH;
    const bool linear = image.Linear();
    const auto lumaAt = [&](const float u, const float v) { return Luma(image.Sample(u, v), linear); };
    const auto lumaOff = [&](const int dx, const int dy) { return lumaAt(tu + static_cast<float>(dx) * invW, tv + static_cast<float>(dy) * invH); };
    const std::array<float, 4> center = image.Sample(tu, tv);
    const float lumaCenter = Luma(center, linear);
    const float lumaDown = lumaOff(0, -1);
    const float lumaUp = lumaOff(0, 1);
    const float lumaLeft = lumaOff(-1, 0);
    const float lumaRight = lumaOff(1, 0);
    const float lumaMin = std::min(lumaCenter, std::min(std::min(lumaDown, lumaUp), std::min(lumaLeft, lumaRight)));
    const float lumaMax = std::max(lumaCenter, std::max(std::max(lumaDown, lumaUp), std::max(lumaLeft, lumaRight)));
    const float lumaRange = lumaMax - lumaMin;
    if (lumaRange < std::max(thresholdMin, lumaMax * threshold)) return center;

    const float lumaDownLeft = lumaOff(-1, -1);
    const float lumaUpRight = lumaOff(1, 1);
    const float lumaUpLeft = lumaOff(-1, 1);
    const float lumaDownRight = lumaOff(1, -1);
    const float lumaDownUp = lumaDown + lumaUp;
    const float lumaLeftRight = lumaLeft + lumaRight;
    const float lumaLeftCorners = lumaDownLeft + lumaUpLeft;
    const float lumaDownCorners = lumaDownLeft + lumaDownRight;
    const float lumaRightCorners = lumaDownRight + lumaUpRight;
    const float lumaUpCorners = lumaUpRight + lumaUpLeft;
    const float edgeHorizontal = std::fabs(-2.0F * lumaLeft + lumaLeftCorners) + std::fabs(-2.0F * lumaCenter + lumaDownUp) * 2.0F +
                                 std::fabs(-2.0F * lumaRight + lumaRightCorners);
    const float edgeVertical = std::fabs(-2.0F * lumaUp + lumaUpCorners) + std::fabs(-2.0F * lumaCenter + lumaLeftRight) * 2.0F +
                               std::fabs(-2.0F * lumaDown + lumaDownCorners);
    const bool isHorizontal = edgeHorizontal >= edgeVertical;

    float stepLength = isHorizontal ? invH : invW;
    const float luma1 = isHorizontal ? lumaDown : lumaLeft;
    const float luma2 = isHorizontal ? lumaUp : lumaRight;
    const float gradient1 = luma1 - lumaCenter;
    const float gradient2 = luma2 - lumaCenter;
    const bool is1Steepest = std::fabs(gradient1) >= std::fabs(gradient2);
    const float gradientScaled = 0.25F * std::max(std::fabs(gradient1), std::fabs(gradient2));
    float lumaLocalAverage = 0.0F;
    if (is1Steepest) {
        stepLength = -stepLength;
        lumaLocalAverage = 0.5F * (luma1 + lumaCenter);
    } else {
        lumaLocalAverage = 0.5F * (luma2 + lumaCenter);
    }

    float cu = tu;
    float cv = tv;
    float ou = 0.0F;
    float ov = 0.0F;
    if (isHorizontal) {
        cv += stepLength * 0.5F;
        ou = invW;
    } else {
        cu += stepLength * 0.5F;
        ov = invH;
    }
    float u1 = cu - ou;
    float v1 = cv - ov;
    float u2 = cu + ou;
    float v2 = cv + ov;
    float lumaEnd1 = lumaAt(u1, v1) - lumaLocalAverage;
    float lumaEnd2 = lumaAt(u2, v2) - lumaLocalAverage;
    bool reached1 = std::fabs(lumaEnd1) >= gradientScaled;
    bool reached2 = std::fabs(lumaEnd2) >= gradientScaled;
    bool reachedBoth = reached1 && reached2;
    if (!reached1) {
        u1 -= ou;
        v1 -= ov;
    }
    if (!reached2) {
        u2 += ou;
        v2 += ov;
    }
    if (!reachedBoth) {
        for (int i = 2; i < kIterations; ++i) {
            if (!reached1) lumaEnd1 = lumaAt(u1, v1) - lumaLocalAverage;
            if (!reached2) lumaEnd2 = lumaAt(u2, v2) - lumaLocalAverage;
            reached1 = std::fabs(lumaEnd1) >= gradientScaled;
            reached2 = std::fabs(lumaEnd2) >= gradientScaled;
            reachedBoth = reached1 && reached2;
            if (!reached1) {
                u1 -= ou * Quality(i);
                v1 -= ov * Quality(i);
            }
            if (!reached2) {
                u2 += ou * Quality(i);
                v2 += ov * Quality(i);
            }
            if (reachedBoth) break;
        }
    }

    const float distance1 = isHorizontal ? tu - u1 : tv - v1;
    const float distance2 = isHorizontal ? u2 - tu : v2 - tv;
    const bool isDirection1 = distance1 < distance2;
    const float distanceFinal = std::min(distance1, distance2);
    const float edgeThickness = distance1 + distance2;
    const bool isLumaCenterSmaller = lumaCenter < lumaLocalAverage;
    const bool correctVariation1 = (lumaEnd1 < 0.0F) != isLumaCenterSmaller;
    const bool correctVariation2 = (lumaEnd2 < 0.0F) != isLumaCenterSmaller;
    const bool correctVariation = isDirection1 ? correctVariation1 : correctVariation2;
    const float pixelOffset = -distanceFinal / edgeThickness + 0.5F;
    float finalOffset = correctVariation ? pixelOffset : 0.0F;

    const float lumaAverage = (1.0F / 12.0F) * (2.0F * (lumaDownUp + lumaLeftRight) + lumaLeftCorners + lumaRightCorners);
    const float subPixelOffset1 = std::clamp(std::fabs(lumaAverage - lumaCenter) / lumaRange, 0.0F, 1.0F);
    const float subPixelOffset2 = (-2.0F * subPixelOffset1 + 3.0F) * subPixelOffset1 * subPixelOffset1;
    const float subPixelOffsetFinal = subPixelOffset2 * subPixelOffset2 * kSubpixelQuality;
    finalOffset = std::max(finalOffset, subPixelOffsetFinal);

    float fu = tu;
    float fv = tv;
    if (isHorizontal) {
        fv += finalOffset * stepLength;
    } else {
        fu += finalOffset * stepLength;
    }
    return image.Sample(fu, fv);
}

// The pass's bytes at pixel (px, py) over a picture of bytes.
inline std::array<std::uint8_t, 4> At(const Image& image, const std::uint32_t px, const std::uint32_t py, const float threshold, const float thresholdMin) {
    const std::array<float, 4> c = ColourAt(image, px, py, threshold, thresholdMin);
    std::array<std::uint8_t, 4> out{};
    for (std::size_t k = 0; k < 4; ++k) out[k] = static_cast<std::uint8_t>(std::lround(std::clamp(c[k], 0.0F, 1.0F) * 255.0F));
    return out;
}

} // namespace GYO::Plugins::SDLGPU::FxaaReference
