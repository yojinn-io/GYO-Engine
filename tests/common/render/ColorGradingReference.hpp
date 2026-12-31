// Ported from Bevy (bevy_core_pipeline/src/tonemapping.wesl; bevy_render/src/view/mod.rs, color_operations.wesl;
// 6a911653f), modified. MIT License: engine/modules/render/licenses/Bevy-LICENSE-MIT.txt.
// Sectional's origin, and that its licence is not confirmed: as SectionalColorGrading's in render's Tonemapping.hlsli.
#pragma once

// The tests' CPU reference of the colour grading (render-pipeline D declaration 1.3 point 4): Bevy's tone_mapping with
// its ColorGrading at 6a911653f, in double precision, written from bevy_core_pipeline/src/tonemapping.wesl:155-158 and
// 313-428, bevy_render/src/color_operations.wesl:397-432 and the white balance of bevy_render/src/view/mod.rs:72-101 and
// 818-858 (line numbers below), apart from render's ViewColorGradingOf and shaders/Tonemapping.hlsli. The curves are the
// tonemapping reference's (TonemappingReference.hpp). render.data checks render's packing against it
// (ColorGradingTests.cpp); sdl_gpu.hdr and sdl_gpu.material compare what the GPU drew with it. Header only, test code.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "TonemappingReference.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Test::ColorGrading {

struct V3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};
using Matrix = std::array<std::array<double, 3>, 3>;  // [row][column]

namespace detail {

inline V3 Add(const V3 a, const V3 b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 Scale(const V3 a, const double k) noexcept { return {a.x * k, a.y * k, a.z * k}; }
inline V3 Max0(const V3 a) noexcept { return {std::max(a.x, 0.0), std::max(a.y, 0.0), std::max(a.z, 0.0)}; }
inline double Luminance(const V3 c) noexcept { return 0.2126 * c.x + 0.7152 * c.y + 0.0722 * c.z; }
inline double Powsafe(const double v, const double p) noexcept { return std::pow(std::abs(v), p) * (v > 0.0 ? 1.0 : v < 0.0 ? -1.0 : 0.0); }
constexpr double kPi = std::numbers::pi;

// color_operations.wesl:409-432 (a grey's hue 0).
inline V3 RgbToHsv(const V3 c) noexcept {
    const double xMax = std::max({c.x, c.y, c.z});
    const double xMin = std::min({c.x, c.y, c.z});
    const double chroma = xMax - xMin;
    V3 sw{c.x, c.y, 4.0};
    if (xMax == c.x) {
        sw = {c.y, c.z, 0.0};
    } else if (xMax == c.y) {
        sw = {c.z, c.x, 2.0};
    }
    double h = 0.0;
    if (chroma > 0.0) {
        const double t = ((sw.x - sw.y) / chroma + sw.z) / 6.0;
        h = kPi / 3.0 * (t - std::floor(t)) * 6.0;
    }
    return {h, xMax > 0.0 ? chroma / xMax : 0.0, xMax};
}

// color_operations.wesl:397-401.
inline V3 HsvToRgb(const V3 hsv) noexcept {
    const auto channel = [&](const double n) {
        const double k = std::fmod(n + hsv.x / (kPi / 3.0), 6.0);
        return hsv.z - hsv.z * hsv.y * std::max(0.0, std::min(k, std::min(4.0 - k, 1.0)));
    };
    return {channel(5.0), channel(3.0), channel(1.0)};
}

// tonemapping.wesl:313-371.
inline V3 Sectional(V3 c, const Engine::Render::ColorGrading& g) noexcept {
    constexpr double kMargin = 0.1;
    const double level = (c.x + c.y + c.z) / 3.0;
    const double lo = g.global.midtonesRange.x;
    const double hi = g.global.midtonesRange.y;
    V3 w{};
    if (level < lo - kMargin) {
        w.x = 1.0;
    } else if (level < lo + kMargin) {
        w.y = (level - lo) * (0.5 / kMargin) + 0.5;
        w.z = 1.0 - w.y;
    } else if (level < hi - kMargin) {
        w.y = 1.0;
    } else if (level < hi + kMargin) {
        w.z = (level - hi) * (0.5 / kMargin) + 0.5;
        w.y = 1.0 - w.z;
    } else {
        w.z = 1.0;
    }
    const auto mix = [&](auto field) { return w.x * (g.shadows.*field) + w.y * (g.midtones.*field) + w.z * (g.highlights.*field); };
    using S = Engine::Render::ColorGrading::Section;
    const double saturation = mix(&S::saturation);
    const double contrast = mix(&S::contrast);
    const double gamma = mix(&S::gamma);
    const double gain = mix(&S::gain);
    const double lift = mix(&S::lift);
    const double luma = Luminance(c);
    c = {luma + saturation * (c.x - luma), luma + saturation * (c.y - luma), luma + saturation * (c.z - luma)};
    c = {0.5 + (c.x - 0.5) * contrast, 0.5 + (c.y - 0.5) * contrast, 0.5 + (c.z - 0.5) * contrast};
    c = {Powsafe(c.x * gain + lift, 1.0 / gamma), Powsafe(c.y * gain + lift, 1.0 / gamma), Powsafe(c.z * gain + lift, 1.0 / gamma)};
    return Max0(Scale(c, std::exp2(static_cast<double>(g.global.exposure))));
}

inline std::uint8_t ToByte(const double unit) noexcept { return static_cast<std::uint8_t>(std::lround(std::clamp(unit, 0.0, 1.0) * 255.0)); }

} // namespace detail

// The white balance's matrix (view/mod.rs:829-858): RGB to LMS, the white point's LMS scaled to D65's, LMS to RGB; glam's
// matrices given as columns (:72-89).
inline Matrix WhiteBalance(const double temperature, const double tint) noexcept {
    const double rgbToLms[3][3] = {{0.311692, 0.0905138, 0.00764433}, {0.652085, 0.901341, 0.0486554}, {0.0362225, 0.00814478, 0.943700}};
    const double lmsToRgb[3][3] = {{4.06305, -0.40791, -0.0118812}, {-2.93241, 1.40437, -0.0486532}, {-0.130646, 0.00353630, 1.0605344}};
    const double d65[3] = {0.975538, 1.01648, 1.08475};
    const double x = 0.31272 - temperature;
    const double y = 0.32903 + tint;
    const double white[3] = {0.701634 + (-0.051461 + 0.452749 * x) / y, 1.15856 + (0.045854 - 0.296122 * x) / y, -0.904175 + (0.953127 - 0.955206 * x) / y};
    // A = RGB_TO_LMS as rows, then scaled, then LMS_TO_RGB as rows: (L · D · R)[i][j].
    Matrix r{};
    Matrix l{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            r[i][j] = rgbToLms[j][i];
            l[i][j] = lmsToRgb[j][i];
        }
    }
    Matrix out{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            for (int k = 0; k < 3; ++k) out[i][j] += l[i][k] * (d65[k] / white[k]) * r[k][j];
        }
    }
    return out;
}

using Method = Engine::Render::Tonemapping::Method;

// Bevy's tone_mapping (tonemapping.wesl:373-428) with the grading: each part only when it runs (hue other than 0, a
// temperature or tint, a section other than the default; mod.rs:340-356), the curve, the saturation after it. None:
// the light as it is (negative channels 0), no grading. Not clamped.
inline V3 Grade(const Method method, const V3 light, const Engine::Render::ColorGrading& g) noexcept {
    V3 c = detail::Max0(light);
    if (method == Method::None) return c;
    if (g.global.hue != 0.0F) {
        V3 hsv = detail::RgbToHsv(c);
        hsv.x = std::fmod(hsv.x + g.global.hue, 2.0 * detail::kPi);
        c = detail::HsvToRgb(hsv);
    }
    if (g.global.temperature != 0.0F || g.global.tint != 0.0F) {
        const Matrix m = WhiteBalance(g.global.temperature, g.global.tint);
        c = detail::Max0({m[0][0] * c.x + m[0][1] * c.y + m[0][2] * c.z, m[1][0] * c.x + m[1][1] * c.y + m[1][2] * c.z,
                          m[2][0] * c.x + m[2][1] * c.y + m[2][2] * c.z});
    }
    const Engine::Render::ColorGrading::Section identity{};
    if (g.shadows != identity || g.midtones != identity || g.highlights != identity) {
        c = detail::Sectional(c, g);
    } else {
        c = detail::Scale(c, std::exp2(static_cast<double>(g.global.exposure)));
    }
    const Engine::Math::Vec3 curved = Tonemapping::Tonemap(method, Engine::Math::Vec3{static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)});
    c = {curved.x, curved.y, curved.z};
    const double luma = detail::Luminance(c);
    const double s = g.global.postSaturation;
    return {luma + (c.x - luma) * s, luma + (c.y - luma) * s, luma + (c.z - luma) * s};
}

// What a tonemapping pass (or a lit material on bytes) writes for the light: graded, each channel sRGB-encoded to the
// nearest byte; alpha to the nearest byte.
inline Engine::Render::Color8 GradeToBytes(const Method method, const V3 light, const Engine::Render::ColorGrading& g, const double alpha = 1.0) noexcept {
    const V3 c = Grade(method, light, g);
    const auto encode = [](const double v) { return Engine::Math::EncodeSrgb(static_cast<float>(std::clamp(v, 0.0, 1.0))); };
    return {detail::ToByte(encode(c.x)), detail::ToByte(encode(c.y)), detail::ToByte(encode(c.z)), detail::ToByte(alpha)};
}

} // namespace GYO::Test::ColorGrading
