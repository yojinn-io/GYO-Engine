// Ported from Bevy (bevy_anti_alias/src/taa/taa.wesl; 6a911653f), modified. MIT License:
// engine/modules/render/licenses/Bevy-LICENSE-MIT.txt. In it, the YCoCg and clipping functions are Playdead's (MIT:
// engine/modules/render/licenses/Playdead-temporal-LICENSE.txt).
#pragma once

// The tests' CPU reference of the TAA pass (render's shaders/taa.frag.hlsl, Bevy's taa.wesl step for step) over still
// frames: each frame's picture drawn with one sample a pixel at its jittered centre, blended with the history the frame
// before wrote, the history clipped to the 3x3 neighbourhood's YCoCg mean and deviation, its confidence growing by 10 a
// frame. Its targets hold what sdl_gpu's would: a camera without Hdr bytes (its history's confidence 1 at most), a Hdr
// camera's half floats. With no motion the pass's five Catmull-Rom taps land on the pixel's own texel (weights 0, 1, 0,
// 0), so the history is that texel's. sdl_gpu.taa compares the GPU's pixels with it frame by frame (render-pipeline D
// declaration 3.4, D3-5; 3.11).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace GYO::Plugins::SDLGPU::TaaReference {

using Colour = std::array<float, 4>;
using Point = std::array<float, 2>;

// A target's texels, RGBA, rows from the top.
struct Image final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<Colour> texels;

    [[nodiscard]] const Colour& Texel(const int x, const int y) const {
        // Clamped to the edge (SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE); nearest, at a texel's centre.
        const int cx = std::clamp(x, 0, static_cast<int>(width) - 1);
        const int cy = std::clamp(y, 0, static_cast<int>(height) - 1);
        return texels[static_cast<std::size_t>(cy) * width + static_cast<std::size_t>(cx)];
    }
};

// A value as a Unorm8 target stores it.
inline float Unorm8(const float v) { return std::round(std::clamp(v, 0.0F, 1.0F) * 255.0F) / 255.0F; }

// A value as a Float16 target stores it (11 significant bits, rounded to the nearest; subnormals below 2^-14).
inline float Half(const float v) {
    if (v == 0.0F || !std::isfinite(v)) return v;
    int exponent = 0;
    static_cast<void>(std::frexp(v, &exponent));
    const int step = std::max(exponent - 11, -24);
    return std::ldexp(std::round(std::ldexp(v, -step)), step);
}

// The picture of a triangle of these corners (pixels, rows from the top) in colour over clear: one sample a pixel at
// its centre, a sample on an edge inside when the edge is a top or a left one (Direct3D's, Vulkan's and Metal's rule).
inline Image Rasterize(const std::uint32_t width, const std::uint32_t height, std::array<Point, 3> corners, const Colour& colour, const Colour& clear) {
    const auto edge = [](const Point& a, const Point& b, const float x, const float y) { return (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]); };
    // Clockwise on the screen (rows down): every edge function positive inside.
    if (edge(corners[0], corners[1], corners[2][0], corners[2][1]) < 0.0F) std::swap(corners[1], corners[2]);
    // Clockwise, a top edge runs to the right along a row and a left edge runs up.
    const auto topLeft = [](const Point& a, const Point& b) { return (a[1] == b[1] && b[0] > a[0]) || b[1] < a[1]; };
    Image image{width, height, {}};
    image.texels.reserve(static_cast<std::size_t>(width) * height);
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const float px = static_cast<float>(x) + 0.5F;
            const float py = static_cast<float>(y) + 0.5F;
            bool inside = true;
            for (std::size_t i = 0; i < 3; ++i) {
                const Point& a = corners[i];
                const Point& b = corners[(i + 1) % 3];
                const float e = edge(a, b, px, py);
                inside = inside && (e > 0.0F || (e == 0.0F && topLeft(a, b)));
            }
            image.texels.push_back(inside ? colour : clear);
        }
    }
    return image;
}

// A camera's TAA over still frames: its history between them.
class Taa final {
public:
    // hdr: the camera's pictures are linear light (blended tonemapped, Bevy's TONEMAP), its targets half floats.
    Taa(const std::uint32_t width, const std::uint32_t height, const bool hdr) : hdr_(hdr), history_{width, height, {}} {}

    // The picture the pass writes for this frame's picture (as its target stores it); its history kept for the next.
    Image Frame(const Image& picture, const bool reset) {
        Image out{picture.width, picture.height, {}};
        Image next{picture.width, picture.height, {}};
        for (std::uint32_t y = 0; y < picture.height; ++y) {
            for (std::uint32_t x = 0; x < picture.width; ++x) {
                const int ix = static_cast<int>(x);
                const int iy = static_cast<int>(y);
                const Colour& original = picture.Texel(ix, iy);
                Rgb current = Tonemapped({original[0], original[1], original[2]});
                float confidence = 1.0F / kMinHistoryBlendRate;
                if (!reset) {
                    const Colour& stored = history_.Texel(ix, iy);
                    Rgb mean{};
                    Rgb moment2{};
                    for (int dy = -1; dy <= 1; ++dy) {
                        for (int dx = -1; dx <= 1; ++dx) {
                            const Colour& t = picture.Texel(ix + dx, iy + dy);
                            const Rgb s = ToYCoCg(Tonemapped({t[0], t[1], t[2]}));
                            for (std::size_t k = 0; k < 3; ++k) {
                                mean[k] += s[k];
                                moment2[k] += s[k] * s[k];
                            }
                        }
                    }
                    Rgb low{};
                    Rgb high{};
                    for (std::size_t k = 0; k < 3; ++k) {
                        mean[k] /= 9.0F;
                        const float deviation = std::sqrt(std::max(moment2[k] / 9.0F - mean[k] * mean[k], 0.0F));
                        low[k] = mean[k] - deviation;
                        high[k] = mean[k] + deviation;
                    }
                    const Rgb clipped = ToRgb(Clip(ToYCoCg({stored[0], stored[1], stored[2]}), low, high));
                    confidence = stored[3] + 10.0F;  // still: no motion
                    const float factor = std::clamp(1.0F / confidence, kMinHistoryBlendRate, kDefaultHistoryBlendRate);
                    for (std::size_t k = 0; k < 3; ++k) current[k] = clipped[k] + (current[k] - clipped[k]) * factor;
                }
                next.texels.push_back({Store(current[0]), Store(current[1]), Store(current[2]), Store(confidence)});
                const Rgb written = hdr_ ? ReverseTonemap(current) : current;
                out.texels.push_back({Store(written[0]), Store(written[1]), Store(written[2]), Store(original[3])});
            }
        }
        history_ = std::move(next);
        return out;
    }

private:
    using Rgb = std::array<float, 3>;
    static constexpr float kDefaultHistoryBlendRate = 0.1F;
    static constexpr float kMinHistoryBlendRate = 0.015F;

    static float Max3(const Rgb& c) { return std::max(c[0], std::max(c[1], c[2])); }
    [[nodiscard]] Rgb Tonemapped(const Rgb& c) const {
        if (!hdr_) return c;
        const float d = Max3(c) + 1.0F;
        return {c[0] / d, c[1] / d, c[2] / d};
    }
    static Rgb ReverseTonemap(const Rgb& c) {
        const float d = 1.0F - Max3(c);
        return {c[0] / d, c[1] / d, c[2] / d};
    }
    static Rgb ToYCoCg(const Rgb& c) {
        return {c[0] / 4.0F + c[1] / 2.0F + c[2] / 4.0F, c[0] / 2.0F - c[2] / 2.0F, -c[0] / 4.0F + c[1] / 2.0F - c[2] / 4.0F};
    }
    static Rgb ToRgb(const Rgb& c) {
        return {std::clamp(c[0] + c[1] - c[2], 0.0F, 1.0F), std::clamp(c[0] + c[2], 0.0F, 1.0F), std::clamp(c[0] - c[1] - c[2], 0.0F, 1.0F)};
    }
    // Towards the box's centre until inside it.
    static Rgb Clip(const Rgb& c, const Rgb& low, const Rgb& high) {
        Rgb centre{};
        Rgb v{};
        float most = 0.0F;
        for (std::size_t k = 0; k < 3; ++k) {
            centre[k] = 0.5F * (high[k] + low[k]);
            const float extent = 0.5F * (high[k] - low[k]) + 0.00000001F;
            v[k] = c[k] - centre[k];
            most = std::max(most, std::fabs(v[k] / extent));
        }
        if (most <= 1.0F) return c;
        return {centre[0] + v[0] / most, centre[1] + v[1] / most, centre[2] + v[2] / most};
    }
    [[nodiscard]] float Store(const float v) const { return hdr_ ? Half(v) : Unorm8(v); }

    bool hdr_;
    Image history_;
};

} // namespace GYO::Plugins::SDLGPU::TaaReference
