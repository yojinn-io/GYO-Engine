// Ported from Bevy (bevy_pbr/src/render/pbr_lighting.wesl, pbr_functions.wesl, pbr_ambient.wesl; 6a911653f), modified.
// MIT License: engine/modules/render/licenses/Bevy-LICENSE-MIT.txt. The BRDF terms are after Google's Filament (Apache
// License 2.0: engine/modules/render/licenses/Filament-LICENSE.txt), modified.
#pragma once

// The tests' CPU reference of StandardMaterial's lighting (render-pipeline declaration 19.3 point 4; Design Invariant
// RD-18): Bevy's formulas (bevy_pbr/src/render/pbr_lighting.wesl, pbr_functions.wesl, pbr_ambient.wesl at 6a911653f),
// the same as render's shaders/Pbr.hlsli and StandardMaterial.hlsli, in double precision. sdl_gpu.lighting compares
// what the GPU drew with these (LightingTests.cpp). Header only, test code: nothing of the Engine calls it.

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine/math/linear/Vec3.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Test::Pbr {

struct D3 final {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};
inline D3 operator+(const D3 a, const D3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline D3 operator-(const D3 a, const D3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline D3 operator*(const D3 a, const double s) { return {a.x * s, a.y * s, a.z * s}; }
inline D3 operator*(const D3 a, const D3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline double Dot(const D3 a, const D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3 Cross(const D3 a, const D3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline D3 Normalize(const D3 a) { return a * (1.0 / std::sqrt(Dot(a, a))); }
inline D3 Of(const Engine::Math::Vec3 v) { return {v.x, v.y, v.z}; }
inline double Saturate(const double v) { return std::clamp(v, 0.0, 1.0); }

constexpr double kPi = 3.14159265358979323846;

inline double DistanceAttenuation(const double distanceSquare, const double inverseRangeSquared) {
    const double factor = distanceSquare * inverseRangeSquared;
    const double smooth = Saturate(1.0 - factor * factor);
    return smooth * smooth / std::max(distanceSquare, 0.0001);
}
inline double DGgx(const double roughness, const double NdotH) {
    const double oneMinus = 1.0 - NdotH * NdotH;
    const double a = NdotH * roughness;
    const double k = roughness / (oneMinus + a * a);
    return k * k / kPi;
}
inline double VSmithGgxCorrelated(const double roughness, const double NdotV, const double NdotL) {
    const double a2 = roughness * roughness;
    const double lambdaV = NdotL * std::sqrt((NdotV - a2 * NdotV) * NdotV + a2);
    const double lambdaL = NdotV * std::sqrt((NdotL - a2 * NdotL) * NdotL + a2);
    return 0.5 / (lambdaV + lambdaL);
}
inline double FSchlick(const double f0, const double f90, const double VdotH) { return f0 + (f90 - f0) * std::pow(1.0 - VdotH, 5.0); }
inline D3 Fresnel(const D3 f0, const double LdotH) {
    const double f90 = Saturate(Dot(f0, {50.0 * 0.33, 50.0 * 0.33, 50.0 * 0.33}));
    return {FSchlick(f0.x, f90, LdotH), FSchlick(f0.y, f90, LdotH), FSchlick(f0.z, f90, LdotH)};
}
struct Fab final {
    double x;
    double y;
};
inline Fab FAb(const double perceptualRoughness, const double NdotV) {
    const double r[4] = {perceptualRoughness * -1.0 + 1.0, perceptualRoughness * -0.0275 + 0.0425, perceptualRoughness * -0.572 + 1.04,
                         perceptualRoughness * 0.022 - 0.04};
    const double a004 = std::min(r[0] * r[0], std::exp2(-9.28 * NdotV)) * r[0] + r[1];
    return {std::max(-1.04 * a004 + r[2], 0.00005), std::max(1.04 * a004 + r[3], 0.00005)};
}
inline D3 EnvBrdfApprox(const D3 F0, const Fab f) { return F0 * f.x + D3{f.y, f.y, f.y}; }
inline double RoughnessOf(const double perceptual) {
    const double c = std::clamp(perceptual, 0.089, 1.0);
    return c * c;
}
inline double FdBurley(const double roughness, const double NdotV, const double NdotL, const double LdotH) {
    const double f90 = 0.5 + 2.0 * roughness * LdotH * LdotH;
    return FSchlick(1.0, f90, NdotL) * FSchlick(1.0, f90, NdotV) / kPi;
}

struct Surface final {
    D3 position;
    D3 N;
    D3 V;
    double NdotV = 0.0;
    double perceptualRoughness = 0.0;
    double roughness = 0.0;
    D3 diffuse;
    D3 F0;
    Fab fab{};
    // The F0 were it all dielectric and all metal, and how metallic it is (the environment light's multiple scattering).
    D3 dielectricF0;
    D3 metallicF0;
    double metallic = 0.0;
};

inline Surface SurfaceOf(const D3 position, const D3 N, const D3 V, const D3 base, const double perceptualRoughness, const double metallic,
                         const double reflectance) {
    Surface s;
    s.position = position;
    s.N = N;
    s.V = V;
    s.NdotV = std::max(Dot(N, V), 0.0001);
    s.perceptualRoughness = perceptualRoughness;
    s.roughness = RoughnessOf(perceptualRoughness);
    s.diffuse = base * (1.0 - metallic);
    const double dielectric = 0.16 * reflectance * reflectance;
    s.F0 = D3{dielectric, dielectric, dielectric} * (1.0 - metallic) + base * metallic;
    s.fab = FAb(perceptualRoughness, s.NdotV);
    s.dielectricF0 = D3{dielectric, dielectric, dielectric};
    s.metallicF0 = base;
    s.metallic = metallic;
    return s;
}

inline D3 FromDirection(const Surface& s, const D3 L) {
    const D3 H = Normalize(L + s.V);
    const double NdotL = Saturate(Dot(s.N, L));
    const double NdotH = Saturate(Dot(s.N, H));
    const double LdotH = Saturate(Dot(L, H));
    const D3 diffuse = s.diffuse * FdBurley(s.roughness, s.NdotV, NdotL, LdotH);
    const double D = DGgx(s.roughness, NdotH);
    const double Vis = VSmithGgxCorrelated(s.roughness, s.NdotV, NdotL);
    const D3 F = Fresnel(s.F0, LdotH);
    D3 specular = F * (D * Vis);
    const double compensation = 1.0 / (s.fab.x + s.fab.y) - 1.0;
    specular = specular * (D3{1.0, 1.0, 1.0} + s.F0 * compensation);
    return (diffuse + specular) * NdotL;
}

inline D3 Ambient(const Surface& s, const D3 ambient, const double occlusion) {
    const D3 diffuseAmbient = EnvBrdfApprox(s.diffuse, FAb(1.0, s.NdotV));
    const D3 specularAmbient = EnvBrdfApprox(s.F0, s.fab);
    const double specularOcclusion = Saturate(Dot(s.F0, {50.0 * 0.33, 50.0 * 0.33, 50.0 * 0.33}));
    return (diffuseAmbient + specularAmbient * specularOcclusion) * ambient * occlusion;
}

// An environment's light at the surface, before the exposure (Pbr.hlsli's PbrEnvironmentLight; Bevy's
// environment_map.wesl:321-333, 343-394): irradiance the diffuse cube's light along the normal, radiance the specular
// cube's at its level along the main direction, both times the intensity.
inline D3 EnvironmentLight(const Surface& s, const D3 irradiance, const D3 radiance, const double diffuseOcclusion, const double specularOcclusion) {
    const double materialOcclusion = Saturate(Dot(s.F0, {50.0 * 0.33, 50.0 * 0.33, 50.0 * 0.33}));
    const double Ems = 1.0 - (s.fab.x + s.fab.y);
    struct Scatter {
        D3 FssEss;
        D3 FmsEms;
        D3 Edss;
    };
    const auto scatter = [&](const D3 F0) {
        const auto lane = [&](const double f0, double& fss, double& fms, double& edss) {
            fss = (f0 * s.fab.x + s.fab.y) * materialOcclusion;
            const double favg = f0 + (1.0 - f0) / 21.0;
            fms = fss * favg / (1.0 - Ems * favg) * Ems;
            edss = 1.0 - (fss + fms);
        };
        Scatter out;
        lane(F0.x, out.FssEss.x, out.FmsEms.x, out.Edss.x);
        lane(F0.y, out.FssEss.y, out.FmsEms.y, out.Edss.y);
        lane(F0.z, out.FssEss.z, out.FmsEms.z, out.Edss.z);
        return out;
    };
    const Scatter dielectric = scatter(s.dielectricF0);
    const Scatter metal = scatter(s.metallicF0);
    const D3 FssEss = dielectric.FssEss * (1.0 - s.metallic) + metal.FssEss * s.metallic;
    const D3 FmsEms = dielectric.FmsEms * (1.0 - s.metallic) + metal.FmsEms * s.metallic;
    const D3 kD = s.diffuse * dielectric.Edss;
    return (FmsEms + kD) * irradiance * diffuseOcclusion + FssEss * radiance * specularOcclusion;
}

// The light a view's lights give the surface, before the exposure (Pbr.hlsli's PbrLight).
inline D3 Light(const Surface& s, const Engine::Render::ViewLighting& view, const double occlusion) {
    D3 light;
    for (const Engine::Render::ViewDirectionalLight& d : view.directional) light = light + FromDirection(s, Of(d.towardLight)) * Of(d.colour);
    for (const Engine::Render::ViewPointLight& p : view.points) {
        const D3 toLight = Of(p.position) - s.position;
        const double distanceSquare = Dot(toLight, toLight);
        const D3 L = toLight * (1.0 / std::sqrt(std::max(distanceSquare, 1.0e-12)));
        const double attenuation = DistanceAttenuation(distanceSquare, p.inverseSquareRange);
        const double cone = Saturate(-Dot(Of(p.spotDirection), L) * p.spotScale + p.spotOffset);
        light = light + FromDirection(s, L) * Of(p.colour) * (attenuation * cone * cone);
    }
    return light + Ambient(s, Of(view.ambient), occlusion);
}

} // namespace GYO::Test::Pbr
