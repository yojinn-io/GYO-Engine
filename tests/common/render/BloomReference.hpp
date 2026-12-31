// Ported from Bevy (bevy_post_process/src/bloom/bloom.wesl, mod.rs; 6a911653f), modified. MIT License:
// engine/modules/render/licenses/Bevy-LICENSE-MIT.txt.
// The filters' origin, and that its licence is not confirmed: as in render's bloom_downsample.frag.hlsl.
#pragma once

// The tests' CPU reference of the bloom (render-pipeline D declaration 1.4, D1-1 and D1-4): Bevy's bloom at 6a911653f in
// double precision, written from bevy_post_process/src/bloom/mod.rs:326-337 (the chain), :208-270 (the passes),
// :486-501 (compute_blend_factor), settings.rs:236-247 (the threshold's knee), bloom.wesl (the filters) and
// upsampling_pipeline.rs:75-121 (the blends), apart from render's Bloom.cpp and its shaders. Sampling is the GPU's
// bilinear filter clamped at the edges, at each pixel's centre. render.data checks render's numbers against it
// (BloomTests.cpp); sdl_gpu.bloom compares what the GPU drew with it (PostProcessTests.cpp). Header only, test code.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/render/Drawables.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Test::Bloom {

// Rust's u32::ilog2(x).max(2) - 1 (mod.rs:326).
inline std::uint32_t MipCount(const std::uint32_t maxMipDimension) noexcept {
    std::uint32_t log = 0;
    while ((maxMipDimension >> (log + 1)) != 0) ++log;
    return std::max<std::uint32_t>(log, 2) - 1;
}

// Level mip's size for a viewport of width x height (mod.rs:327-337, f32 as Bevy; each level half, at least 1).
inline std::array<std::uint32_t, 2> MipSize(const std::uint32_t width, const std::uint32_t height, const std::uint32_t maxMipDimension,
                                            const std::uint32_t mip) noexcept {
    const float ratio = height != 0 ? static_cast<float>(maxMipDimension) / static_cast<float>(height) : 0.0F;
    const auto side = [&](const std::uint32_t v) { return std::max<std::uint32_t>(static_cast<std::uint32_t>(std::round(static_cast<float>(v) * ratio)), 1); };
    return {std::max<std::uint32_t>(side(width) >> mip, 1), std::max<std::uint32_t>(side(height) >> mip, 1)};
}

// compute_blend_factor (mod.rs:486-501), in double precision.
inline double BlendFactor(const Engine::Render::Bloom& bloom, const double mip, const double maxMip) noexcept {
    double lfBoost = (1.0 - std::pow(1.0 - mip / maxMip, 1.0 / (1.0 - static_cast<double>(bloom.lowFrequencyBoostCurvature)))) * bloom.lowFrequencyBoost;
    const double hp = static_cast<double>(bloom.highPassFrequency);
    const double highPassLq = 1.0 - std::clamp((mip / maxMip - hp) / hp, 0.0, 1.0);
    lfBoost *= bloom.compositeMode == Engine::Render::Bloom::CompositeMode::EnergyConserving ? 1.0 - static_cast<double>(bloom.intensity) : 1.0;
    return (static_cast<double>(bloom.intensity) + lfBoost) * highPassLq;
}

// The threshold's precomputations (settings.rs:236-247).
inline std::array<double, 4> Threshold(const Engine::Render::Bloom::Prefilter& prefilter) noexcept {
    const double threshold = prefilter.threshold;
    const double knee = threshold * std::clamp(static_cast<double>(prefilter.thresholdSoftness), 0.0, 1.0);
    return {threshold, threshold - knee, 2.0 * knee, 0.25 / (knee + 0.00001)};
}

using Rgb = std::array<double, 3>;

// A picture of linear light: rgb and alpha per pixel, row 0 on top.
struct Image {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<Rgb> rgb;
    std::vector<double> alpha;

    Image(const std::uint32_t w, const std::uint32_t h) : width(w), height(h), rgb(static_cast<std::size_t>(w) * h, Rgb{}), alpha(static_cast<std::size_t>(w) * h, 0.0) {}
    [[nodiscard]] std::size_t Index(const std::uint32_t x, const std::uint32_t y) const noexcept { return static_cast<std::size_t>(y) * width + x; }
    // The GPU's bilinear sample at uv, clamped at the edges.
    [[nodiscard]] Rgb Sample(const double u, const double v) const noexcept {
        const double x = u * width - 0.5;
        const double y = v * height - 0.5;
        const double x0 = std::floor(x);
        const double y0 = std::floor(y);
        const double fx = x - x0;
        const double fy = y - y0;
        const auto clampX = [&](const double i) { return static_cast<std::uint32_t>(std::clamp(i, 0.0, static_cast<double>(width - 1))); };
        const auto clampY = [&](const double i) { return static_cast<std::uint32_t>(std::clamp(i, 0.0, static_cast<double>(height - 1))); };
        const Rgb& a = rgb[Index(clampX(x0), clampY(y0))];
        const Rgb& b = rgb[Index(clampX(x0 + 1), clampY(y0))];
        const Rgb& c = rgb[Index(clampX(x0), clampY(y0 + 1))];
        const Rgb& d = rgb[Index(clampX(x0 + 1), clampY(y0 + 1))];
        Rgb out{};
        for (int k = 0; k < 3; ++k) out[k] = (a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + d[k] * fx) * fy;
        return out;
    }
};

namespace detail {

inline Rgb Add(const Rgb a, const Rgb b) noexcept { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline Rgb Scale(const Rgb a, const double k) noexcept { return {a[0] * k, a[1] * k, a[2] * k}; }
inline double Karis(const Rgb c) noexcept { return 1.0 / (1.0 + (0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]) / 4.0); }

// bloom.wesl:48-140: the 13 taps at uv, ps the scale over the input's size.
inline Rgb Taps13(const Image& in, const double u, const double v, const double sx, const double sy, const bool first) {
    const double px = sx / in.width;
    const double py = sy / in.height;
    const auto at = [&](const double dx, const double dy) { return in.Sample(u + dx * px, v + dy * py); };
    const Rgb a = at(-2, 2), b = at(0, 2), c = at(2, 2), d = at(-2, 0), e = at(0, 0), f = at(2, 0), g = at(-2, -2), h = at(0, -2), i = at(2, -2);
    const Rgb j = at(-1, 1), k = at(1, 1), l = at(-1, -1), m = at(1, -1);
    if (first) {
        Rgb groups[5] = {Scale(Add(Add(a, b), Add(d, e)), 0.125 / 4), Scale(Add(Add(b, c), Add(e, f)), 0.125 / 4), Scale(Add(Add(d, e), Add(g, h)), 0.125 / 4),
                         Scale(Add(Add(e, f), Add(h, i)), 0.125 / 4), Scale(Add(Add(j, k), Add(l, m)), 0.5 / 4)};
        Rgb sum{};
        for (Rgb& group : groups) sum = Add(sum, Scale(group, Karis(group)));
        return sum;
    }
    Rgb sum = Scale(Add(Add(a, c), Add(g, i)), 0.03125);
    sum = Add(sum, Scale(Add(Add(b, d), Add(f, h)), 0.0625));
    return Add(sum, Scale(Add(Add(Add(e, j), Add(k, l)), m), 0.125));
}

// bloom.wesl:142-160.
inline Rgb Tent(const Image& in, const double u, const double v, const double sx, const double sy) {
    const double x = sx / in.width;
    const double y = sy / in.height;
    const auto at = [&](const double dx, const double dy) { return in.Sample(u + dx * x, v + dy * y); };
    Rgb sum = Scale(at(0, 0), 0.25);
    sum = Add(sum, Scale(Add(Add(at(0, 1), at(-1, 0)), Add(at(1, 0), at(0, -1))), 0.125));
    return Add(sum, Scale(Add(Add(at(-1, 1), at(1, 1)), Add(at(-1, -1), at(1, -1))), 0.0625));
}

// An upsample of in over the rectangle (x0, y0, w, h) of out: the tent times factor, blended with the given alpha as
// Bevy's blend constants do (colour only: alpha kept, upsampling_pipeline.rs:75-121) and as GYO's premultiplied blend
// does (alpha = a + dst.a * (1 - a)).
inline void Upsample(const Image& in, Image& out, const std::uint32_t x0, const std::uint32_t y0, const std::uint32_t w, const std::uint32_t h, const double sx,
                     const double sy, const double factor, const double alpha) {
    for (std::uint32_t y = 0; y < h; ++y) {
        for (std::uint32_t x = 0; x < w; ++x) {
            const Rgb src = Scale(Tent(in, (x + 0.5) / w, (y + 0.5) / h, sx, sy), factor);
            const std::size_t i = out.Index(x0 + x, y0 + y);
            out.rgb[i] = Add(src, Scale(out.rgb[i], 1.0 - alpha));
            out.alpha[i] = alpha + out.alpha[i] * (1.0 - alpha);
        }
    }
}

} // namespace detail

// The camera's picture after its bloom: viewport the camera's (x, y, width, height in pixels of the picture), the chain
// at Bevy's sizes, the passes in Bevy's order.
inline Image Apply(const Image& picture, const Engine::Render::PixelRect viewport, const Engine::Render::Bloom& bloom) {
    const std::uint32_t count = MipCount(bloom.maxMipDimension);
    const std::array<double, 4> t = Threshold(bloom.prefilter);
    const double sx = bloom.scale.x;
    const double sy = bloom.scale.y;
    std::vector<Image> mips;
    for (std::uint32_t mip = 0; mip < count; ++mip) {
        const auto size = MipSize(viewport.width, viewport.height, bloom.maxMipDimension, mip);
        Image level(size[0], size[1]);
        const Image& in = mip == 0 ? picture : mips.back();
        for (std::uint32_t y = 0; y < level.height; ++y) {
            for (std::uint32_t x = 0; x < level.width; ++x) {
                double u = (x + 0.5) / level.width;
                double v = (y + 0.5) / level.height;
                if (mip == 0) {
                    u = static_cast<double>(viewport.x) / picture.width + u * viewport.width / picture.width;
                    v = static_cast<double>(viewport.y) / picture.height + v * viewport.height / picture.height;
                }
                Rgb c = detail::Taps13(in, u, v, sx, sy, mip == 0);
                if (mip == 0) {
                    for (double& k : c) k = std::clamp(k, 0.0001, 3.40282347e+37);
                    if (bloom.prefilter.threshold > 0.0F) {
                        // bloom.wesl:22-32.
                        const double brightness = std::max({c[0], c[1], c[2]});
                        double softness = std::clamp(brightness - t[1], 0.0, t[2]);
                        softness = softness * softness * t[3];
                        const double contribution = std::max(brightness - t[0], softness) / std::max(brightness, 0.00001);
                        c = detail::Scale(c, contribution);
                    }
                }
                level.rgb[level.Index(x, y)] = c;
                level.alpha[level.Index(x, y)] = 1.0;
            }
        }
        mips.push_back(std::move(level));
    }
    const double maxMip = static_cast<double>(count - 1);
    const bool energy = bloom.compositeMode == Engine::Render::Bloom::CompositeMode::EnergyConserving;
    for (std::uint32_t mip = count - 1; mip >= 1; --mip) {
        const double factor = BlendFactor(bloom, mip, maxMip);
        Image& above = mips[mip - 1];
        detail::Upsample(mips[mip], above, 0, 0, above.width, above.height, sx, sy, factor, energy ? factor : 0.0);
    }
    Image out = picture;
    const double factor = BlendFactor(bloom, 0.0, maxMip);
    detail::Upsample(mips[0], out, viewport.x, viewport.y, viewport.width, viewport.height, sx, sy, factor, energy ? factor : 0.0);
    return out;
}

} // namespace GYO::Test::Bloom
