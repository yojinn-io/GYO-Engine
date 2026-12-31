// Ported from Bevy (bevy_post_process/src/motion_blur/motion_blur.wesl; 6a911653f), modified. MIT License:
// engine/modules/render/licenses/Bevy-LICENSE-MIT.txt.
#pragma once

// The tests' CPU reference of motion blur (render-pipeline G declaration 2.4, G2-1 and G2-5): Bevy's motion_blur.wesl at
// 6a911653f (bevy_post_process/src/motion_blur) and its interleaved_gradient_noise (bevy_pbr/src/render/utils.wesl:43),
// written step for step apart from render's MotionBlur.cpp and its shader, with GYO's forward depth (the background 1,
// a sample behind when its depth is greater) where Bevy's is reversed. Its own ways where they could share an error with
// the shader: the picture's samples in double; the steps, the speeds and the weights in float, as the GPU takes them
// (a weight is 0 or 1 by a comparison, so a rounding apart would move a whole sample). The motion and depth are read at
// the texel a sample falls in, the picture between its texels (DepthOfFieldReference's Image::Sample). render.data
// checks render's numbers against it (MotionBlurTests.cpp); sdl_gpu.motion_blur compares what the GPU drew with it.
// Header only, test code.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "DepthOfFieldReference.hpp"

namespace GYO::Test::MotionBlur {

using Rgba = DepthOfField::Rgba;
using Image = DepthOfField::Image;
using Depths = DepthOfField::Depths;

// Each pixel's motion in uv units (this frame's place less the frame before's, y down), row 0 on top.
struct Motions {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::array<float, 2>> values;
    [[nodiscard]] std::array<float, 2> At(const std::uint32_t x, const std::uint32_t y) const { return values[static_cast<std::size_t>(y) * width + x]; }
};

// Bevy's interleaved_gradient_noise (utils.wesl:43-46), in float as the shader's.
inline float Noise(const float x, const float y, const std::uint32_t frame) noexcept {
    const auto fract = [](const float v) { return v - std::floor(v); };
    const float shift = 5.588238F * static_cast<float>(frame % 64U);
    return fract(52.9829189F * fract(0.06711056F * (x + shift) + 0.00583715F * (y + shift)));
}

// One pixel of motion_blur.wesl's fragment (:22-141), its integer coordinates x, y.
inline Rgba Pixel(const Image& picture, const Motions& motions, const Depths& depths, const std::uint32_t x, const std::uint32_t y, const float shutterAngle,
                  const std::uint32_t samples, const std::uint32_t frame) {
    const float width = static_cast<float>(picture.width);
    const float height = static_cast<float>(picture.height);
    const float u = (static_cast<float>(x) + 0.5F) / width;
    const float v = (static_cast<float>(y) + 0.5F) / height;
    const Rgba base = picture.Sample(u, v);
    const std::array<float, 2> motion = motions.At(x, y);
    const double thisDepth = depths.At(x, y);
    const float ex = shutterAngle * motion[0];
    const float ey = shutterAngle * motion[1];
    const int n = static_cast<int>(samples);
    const float noise = Noise(static_cast<float>(x), static_cast<float>(y), frame);
    Rgba accumulator{};
    float weightTotal = 0.0F;
    for (int i = -n; i < n; ++i) {
        const float sx = 0.5F * ex * (static_cast<float>(i) + noise) / static_cast<float>(n);
        const float sy = 0.5F * ey * (static_cast<float>(i) + noise) / static_cast<float>(n);
        const float su = u + sx;
        const float sv = v + sy;
        if (su < 0.0F || su > 1.0F || sv < 0.0F || sv > 1.0F) continue;
        const auto tx = std::min(static_cast<std::uint32_t>(su * width), picture.width - 1);
        const auto ty = std::min(static_cast<std::uint32_t>(sv * height), picture.height - 1);
        const Rgba colour = picture.Sample(su, sv);
        const std::array<float, 2> sampleMotion = motions.At(tx, ty);
        const double sampleDepth = depths.At(tx, ty);
        float weight = 1.0F;
        const bool behind = sampleDepth > thisDepth && sampleDepth < 1.0;
        if (sampleDepth != 1.0 && !behind) {
            const float fragSpeed = std::sqrt(sx * sx + sy * sy);
            const float sampleSpeed = std::sqrt(sampleMotion[0] * sampleMotion[0] + sampleMotion[1] * sampleMotion[1]) / 2.0F;
            const float speeds = fragSpeed * sampleSpeed * 2.0F;
            const float similarity = speeds > 0.0F ? std::clamp(std::abs((sx * sampleMotion[0] + sy * sampleMotion[1]) / speeds), 0.0F, 1.0F) : 0.0F;
            if (sampleSpeed * similarity < fragSpeed) weight = 0.0F;
        }
        weightTotal += weight;
        for (std::size_t c = 0; c < 4; ++c) accumulator[c] += weight * colour[c];
    }
    const float mx = motion[0] * width;
    const float my = motion[1] * height;
    if (weightTotal <= 0.0F || mx * mx + my * my < 1.0F) return base;
    for (double& c : accumulator) c /= weightTotal;
    return accumulator;
}

// The whole picture blurred.
inline Image Apply(const Image& picture, const Motions& motions, const Depths& depths, const float shutterAngle, const std::uint32_t samples, const std::uint32_t frame) {
    Image out(picture.width, picture.height);
    for (std::uint32_t y = 0; y < picture.height; ++y) {
        for (std::uint32_t x = 0; x < picture.width; ++x) out.At(x, y) = Pixel(picture, motions, depths, x, y, shutterAngle, samples, frame);
    }
    return out;
}

} // namespace GYO::Test::MotionBlur
