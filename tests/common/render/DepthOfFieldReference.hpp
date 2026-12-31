// Ported from Bevy (bevy_post_process/src/dof/dof.wesl, mod.rs; bevy_post_process/src/gaussian_blur.wesl; 6a911653f),
// modified. MIT License: engine/modules/render/licenses/Bevy-LICENSE-MIT.txt.
#pragma once

// The tests' CPU reference of the depth of field (render-pipeline G declaration 1.3, G1-1 and G1-4): Bevy's depth of
// field at 6a911653f, written from bevy_post_process/src/dof/mod.rs:686-750 (the circle of confusion's scale),
// dof.wesl:100-190 (the circle of confusion, the box blurs, the bokeh passes) and gaussian_blur.wesl (the Gaussian blur),
// apart from render's DepthOfField.cpp and its shaders. Its own ways where they could share an error with them: the view's
// height from the field of view or the orthographic area (not the matrix), a depth's distance through the inverse of the
// projection (not its z terms), the sums in double. The circle of confusion is rounded to float before its texel counts
// are taken (ceil, round), as the GPU's is. Sampling is the GPU's bilinear filter clamped at the edges; the four channels
// of a premultiplied picture are blurred alike (GYO's difference from Bevy, which writes alpha 1). render.data checks
// render's numbers against it (DepthOfFieldTests.cpp); sdl_gpu.dof compares what the GPU drew with it. Header only,
// test code.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"

namespace GYO::Test::DepthOfField {

// The view's height at the focal plane (mod.rs:704-711): a perspective camera's 2 * s * tan(fov / 2), an orthographic
// one's its area's height.
inline double PerspectiveViewHeight(const double focalDistance, const double verticalFov) noexcept { return 2.0 * focalDistance * std::tan(0.5 * verticalFov); }

// coc_scale_factor (mod.rs:729-734): the product at least f32::EPSILON.
inline double CocScale(const double sensorHeight, const double apertureFStops, const double viewHeight) noexcept {
    const double product = apertureFStops * viewHeight * (viewHeight - sensorHeight);
    return sensorHeight / std::max(product, static_cast<double>(std::numeric_limits<float>::epsilon()));
}

// The distance in front of the camera of a depth, through the inverse of the projection.
inline double DistanceOf(const Engine::Math::Matrix4& clipFromView, const double depth) {
    const std::optional<Engine::Math::Matrix4> inverse = Engine::Math::Inverse(clipFromView);
    const auto& v = inverse->values;
    const double z = v[10] * depth + v[14];
    const double w = v[11] * depth + v[15];
    return z / w;
}

// A camera's lens as the reference takes it.
struct Lens {
    double focalDistance = 10.0;
    double cocScale = 0.0;
    double maxCoc = 64.0;
    double maxDepth = std::numeric_limits<double>::infinity();
    bool orthographic = false;
    Engine::Math::Matrix4 clipFromView{};
};

// calculate_circle_of_confusion (dof.wesl:100-140) at a pixel of this depth on a picture height pixels high, as a float.
inline float CircleOfConfusion(const Lens& lens, const double depth, const std::uint32_t height) {
    const double distance = std::min(DistanceOf(lens.clipFromView, depth), lens.maxDepth);
    double coc = lens.cocScale * std::abs(distance - lens.focalDistance);
    if (!lens.orthographic) coc *= lens.focalDistance / distance;
    return static_cast<float>(std::clamp(coc * height, 0.0, lens.maxCoc));
}

using Rgba = std::array<double, 4>;

// A premultiplied picture, row 0 on top.
struct Image {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<Rgba> pixels;

    Image(const std::uint32_t w, const std::uint32_t h) : width(w), height(h), pixels(static_cast<std::size_t>(w) * h, Rgba{}) {}
    [[nodiscard]] Rgba& At(const std::uint32_t x, const std::uint32_t y) { return pixels[static_cast<std::size_t>(y) * width + x]; }
    [[nodiscard]] const Rgba& At(const std::uint32_t x, const std::uint32_t y) const { return pixels[static_cast<std::size_t>(y) * width + x]; }
    // The GPU's bilinear sample at uv, clamped at the edges.
    [[nodiscard]] Rgba Sample(const double u, const double v) const {
        const double x = u * width - 0.5;
        const double y = v * height - 0.5;
        const double x0 = std::floor(x);
        const double y0 = std::floor(y);
        const double fx = x - x0;
        const double fy = y - y0;
        const auto cx = [&](const double i) { return static_cast<std::uint32_t>(std::clamp(i, 0.0, static_cast<double>(width - 1))); };
        const auto cy = [&](const double i) { return static_cast<std::uint32_t>(std::clamp(i, 0.0, static_cast<double>(height - 1))); };
        const Rgba& a = At(cx(x0), cy(y0));
        const Rgba& b = At(cx(x0 + 1), cy(y0));
        const Rgba& c = At(cx(x0), cy(y0 + 1));
        const Rgba& d = At(cx(x0 + 1), cy(y0 + 1));
        Rgba out{};
        for (std::size_t k = 0; k < 4; ++k) out[k] = (a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + d[k] * fx) * fy;
        return out;
    }
};

// A picture's depths, row 0 on top.
struct Depths {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<double> values;
    [[nodiscard]] double At(const std::uint32_t x, const std::uint32_t y) const { return values[static_cast<std::size_t>(y) * width + x]; }
};

namespace detail {

inline Rgba Add(const Rgba& a, const Rgba& b) noexcept { return {a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]}; }
inline Rgba Scale(const Rgba& a, const double k) noexcept { return {a[0] * k, a[1] * k, a[2] * k, a[3] * k}; }
inline Rgba Mix(const Rgba& a, const Rgba& b, const double t) noexcept { return Add(Scale(a, 1.0 - t), Scale(b, t)); }

// gaussian_blur (gaussian_blur.wesl) at pixel (x, y) of in along (dx, dy).
inline Rgba Gaussian(const Image& in, const std::uint32_t x, const std::uint32_t y, const float coc, const double dx, const double dy) {
    const float sigma = coc * 0.25F;
    const int support = static_cast<int>(std::ceil(sigma * 1.5F));
    const double u = (x + 0.5) / in.width;
    const double v = (y + 0.5) / in.height;
    const double ox = dx / in.width;
    const double oy = dy / in.height;
    // The weights in float, as the GPU's: a circle just above 0 (a depth a rounding off the focal plane) gives a support
    // of 1 and weights that underflow to 0, whose pair adds nothing (the GPU multiplies its samples by 0).
    const float expFactor = -1.0F / (2.0F * sigma * sigma);
    Rgba sum = in.Sample(u, v);
    double weightSum = 1.0;
    for (int i = 1; i <= support; i += 2) {
        const float w0 = std::exp(expFactor * static_cast<float>(i * i));
        const float w1 = std::exp(expFactor * static_cast<float>((i + 1) * (i + 1)));
        const double weight = static_cast<double>(w0) + w1;
        if (weight == 0.0) continue;
        const double t = i + w1 / weight;
        sum = Add(sum, Scale(Add(in.Sample(u + ox * t, v + oy * t), in.Sample(u - ox * t, v - oy * t)), weight));
        weightSum += weight * 2.0;
    }
    return Scale(sum, 1.0 / weightSum);
}

// box_blur_a / box_blur_b (dof.wesl:152-190): one-sided, round(coc / 2) + 1 samples (round half to even, as the GPU's).
inline Rgba Box(const Image& in, const std::uint32_t x, const std::uint32_t y, const float coc, const double dx, const double dy) {
    const int support = static_cast<int>(std::nearbyint(coc * 0.5F));
    const double u = (x + 0.5) / in.width;
    const double v = (y + 0.5) / in.height;
    Rgba sum{};
    for (int i = 0; i <= support; ++i) sum = Add(sum, in.Sample(u + dx / in.width * i, v + dy / in.height * i));
    return Scale(sum, 1.0 / (1.0 + support));
}

// cos and sin of -30 and -150 degrees (dof.wesl's COS_NEG_FRAC_PI_6 and the rest).
constexpr double kCos30 = 0.8660254037844387;

} // namespace detail

// The circle of confusion of every pixel.
inline std::vector<float> Circles(const Lens& lens, const Depths& depths) {
    std::vector<float> out(depths.values.size());
    for (std::uint32_t y = 0; y < depths.height; ++y) {
        for (std::uint32_t x = 0; x < depths.width; ++x) out[static_cast<std::size_t>(y) * depths.width + x] = CircleOfConfusion(lens, depths.At(x, y), depths.height);
    }
    return out;
}

// One Gaussian pass along (dx, dy) (gaussian_horizontal, gaussian_vertical).
inline Image GaussianPass(const Image& in, const std::vector<float>& circles, const double dx, const double dy) {
    Image out(in.width, in.height);
    for (std::uint32_t y = 0; y < in.height; ++y) {
        for (std::uint32_t x = 0; x < in.width; ++x) out.At(x, y) = detail::Gaussian(in, x, y, circles[static_cast<std::size_t>(y) * in.width + x], dx, dy);
    }
    return out;
}

// bokeh_pass_a: the vertical blur, and it mixed half with the first diagonal's.
inline std::pair<Image, Image> BokehFirstPass(const Image& in, const std::vector<float>& circles) {
    Image vertical(in.width, in.height);
    Image mixed(in.width, in.height);
    for (std::uint32_t y = 0; y < in.height; ++y) {
        for (std::uint32_t x = 0; x < in.width; ++x) {
            const float coc = circles[static_cast<std::size_t>(y) * in.width + x];
            const Rgba v = detail::Box(in, x, y, coc, 0.0, 1.0);
            const Rgba d = detail::Box(in, x, y, coc, detail::kCos30, -0.5);
            vertical.At(x, y) = v;
            mixed.At(x, y) = detail::Mix(v, d, 0.5);
        }
    }
    return {std::move(vertical), std::move(mixed)};
}

// bokeh_pass_b: the vertical along the first diagonal mixed half with the auxiliary along the second.
inline Image BokehSecondPass(const Image& vertical, const Image& auxiliary, const std::vector<float>& circles) {
    Image out(vertical.width, vertical.height);
    for (std::uint32_t y = 0; y < out.height; ++y) {
        for (std::uint32_t x = 0; x < out.width; ++x) {
            const float coc = circles[static_cast<std::size_t>(y) * out.width + x];
            out.At(x, y) = detail::Mix(detail::Box(vertical, x, y, coc, detail::kCos30, -0.5), detail::Box(auxiliary, x, y, coc, -detail::kCos30, -0.5), 0.5);
        }
    }
    return out;
}

// What a target of bytes holds of a picture (each channel to the nearest of 255 steps): a picture of bytes between passes.
inline Image AsBytes(const Image& in) {
    Image out = in;
    for (Rgba& p : out.pixels) {
        for (double& c : p) c = std::round(std::clamp(c, 0.0, 1.0) * 255.0) / 255.0;
    }
    return out;
}

// The picture after the camera's depth of field: Gaussian (two passes) or Bokeh (two passes, the auxiliary target), each
// pass's output stored as bytes when bytes.
inline Image Apply(const Image& picture, const Depths& depths, const Lens& lens, const bool bokeh, const bool bytes) {
    const std::vector<float> circles = Circles(lens, depths);
    const auto stored = [&](const Image& i) { return bytes ? AsBytes(i) : i; };
    if (!bokeh) return stored(GaussianPass(stored(GaussianPass(picture, circles, 1.0, 0.0)), circles, 0.0, 1.0));
    auto [vertical, mixed] = BokehFirstPass(picture, circles);
    return stored(BokehSecondPass(stored(vertical), stored(mixed), circles));
}

} // namespace GYO::Test::DepthOfField
