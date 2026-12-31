// Ported from Bevy (bevy_pbr/src/render/fog.wesl, pbr_functions.wesl; 6a911653f), modified. MIT License:
// engine/modules/render/licenses/Bevy-LICENSE-MIT.txt.
#pragma once

// The tests' CPU reference of the distance fog (render-pipeline D declaration 1.3 point 3): Bevy's apply_fog
// (bevy_pbr/src/render/pbr_functions.wesl:865-919) and its formulas (bevy_pbr/src/render/fog.wesl:12-77) at 6a911653f,
// in double precision, from a DistanceFog as the author gives it (its bytes decoded here, apart from render's ViewFogOf
// and shaders/Fog.hlsli). render.data checks render's packing against it (FogTests.cpp); sdl_gpu.fog compares what the
// GPU drew with it. Header only, test code.

#include <algorithm>
#include <cmath>
#include <variant>
#include <vector>

#include "ColorGradingReference.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Drawables.hpp"

namespace GYO::Test::Fog {

using ColorGrading::V3;

// A directional light as the fog's scattering sees it: the unit direction towards it, its colour (linear) times its
// illuminance, and its shadow at the point (1 lit, 0 in its shadow; the test's, as the light's shadow map gives it:
// Bevy's fetch_directional_shadow in apply_fog, pbr_functions.wesl:900-905).
struct Light {
    V3 towardLight;
    V3 colour;
    double shadow = 1.0;
};

namespace detail {

inline double Decode(const std::uint8_t b) noexcept { return Engine::Math::DecodeSrgb(static_cast<float>(b) / 255.0F); }

} // namespace detail

// The light at a point distance from the camera along the unit direction viewToWorld, with the fog: the colour towards
// each directional light added by its alignment and times its shadow (pbr_functions.wesl:888-907), times exposure; then the
// falloff's formula. Alpha is the caller's.
inline V3 Apply(const Engine::Render::DistanceFog& fog, const V3 light, const double distance, const V3 viewToWorld,
                const std::vector<Light>& lights = {}, const double exposure = 1.0) noexcept {
    V3 colour{detail::Decode(fog.color.r), detail::Decode(fog.color.g), detail::Decode(fog.color.b)};
    double alpha = fog.color.a / 255.0;
    const double towardAlpha = fog.directionalLightColor.a / 255.0;
    if (towardAlpha > 0.0) {
        V3 scattering{};
        for (const Light& l : lights) {
            const double align = std::max(viewToWorld.x * l.towardLight.x + viewToWorld.y * l.towardLight.y + viewToWorld.z * l.towardLight.z, 0.0);
            const double k = std::pow(align, static_cast<double>(fog.directionalLightExponent)) * exposure * l.shadow;
            scattering = {scattering.x + k * l.colour.x, scattering.y + k * l.colour.y, scattering.z + k * l.colour.z};
        }
        // fog.wesl:12-25.
        colour = {colour.x + scattering.x * detail::Decode(fog.directionalLightColor.r) * towardAlpha,
                  colour.y + scattering.y * detail::Decode(fog.directionalLightColor.g) * towardAlpha,
                  colour.z + scattering.z * detail::Decode(fog.directionalLightColor.b) * towardAlpha};
    }
    const auto mix = [&](const double a) {
        return V3{light.x + (colour.x - light.x) * a, light.y + (colour.y - light.y) * a, light.z + (colour.z - light.z) * a};
    };
    using F = Engine::Render::DistanceFog;
    if (const auto* f = std::get_if<F::Linear>(&fog.falloff)) {
        return mix(alpha * (1.0 - std::clamp((f->end - distance) / (static_cast<double>(f->end) - f->start), 0.0, 1.0)));
    }
    if (const auto* f = std::get_if<F::Exponential>(&fog.falloff)) return mix(alpha * (1.0 - 1.0 / std::exp(distance * f->density)));
    if (const auto* f = std::get_if<F::ExponentialSquared>(&fog.falloff)) {
        const double d = distance * f->density;
        return mix(alpha * (1.0 - 1.0 / std::exp(d * d)));
    }
    const auto& a = std::get<F::Atmospheric>(fog.falloff);
    const auto channel = [&](const double l, const double c, const double be, const double bi) {
        const double extinction = 1.0 - 1.0 / std::exp(distance * be);
        const double inscattering = 1.0 - 1.0 / std::exp(distance * bi);
        return l * (1.0 - extinction * alpha) + c * inscattering * alpha;
    };
    return {channel(light.x, colour.x, a.extinction.x, a.inscattering.x), channel(light.y, colour.y, a.extinction.y, a.inscattering.y),
            channel(light.z, colour.z, a.extinction.z, a.inscattering.z)};
}

} // namespace GYO::Test::Fog
