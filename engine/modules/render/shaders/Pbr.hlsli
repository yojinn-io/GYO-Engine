// Ported from Bevy (bevy_pbr/src/render/pbr_lighting.wesl, pbr_functions.wesl, pbr_ambient.wesl, pbr_fragment.wesl;
// bevy_pbr/src/light_probe/environment_map.wesl; bevy_pbr/src/ssao/utils.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. Bevy's BRDF terms and light falloff are after Google's Filament (Apache License 2.0:
// licenses/Filament-LICENSE.txt), modified. Fitted coefficients or short formulas from articles whose licence is not
// confirmed: PbrFAb (Karis, "Physically Based Shading on Mobile"), PbrSsaoMultibounce (Jimenez et al. 2016),
// PbrRadianceSampleDirection (the Frostbite course notes), PbrMultiscatterOf (Fdez-Aguera 2019).
#ifndef GYO_RENDER_PBR_INCLUDED
#define GYO_RENDER_PBR_INCLUDED
// The PBR lighting of StandardMaterial (render-pipeline declaration 19.3 point 4; Design Invariant RD-18): Bevy's, the
// functions of bevy_pbr/src/render/pbr_lighting.wesl, pbr_functions.wesl and pbr_ambient.wesl at 6a911653f, with the
// parts StandardMaterial has (no clearcoat, anisotropy, transmission, light radius, lightmaps). The C++ side is the
// tests' reference (tests/common/render/PbrReference.hpp, the same formulas; Design Invariant RD-4). It reads the
// view's lights (Lighting.hlsli): a shader includes that first. Its light is shadowed and lit by the environment as
// the flags a shader defines before it includes this say (C declaration 2.3 point 7, 3.3 point 7; Shadows.hlsli):
// GYO_VIEW_SHADOWS (the view's shadow array: the directional and spot lights' shadows), GYO_VIEW_POINT_SHADOWS (the
// point lights' cubes), GYO_VIEW_ENVIRONMENT; each reads those of the view's textures (ViewTextures.hlsli), and the
// shader sets the surface's shadow inputs (PbrSurface) after PbrSurfaceOf. PbrLight takes the indirect light's
// occlusion (diffuse, specular) from the shader: its material's own, and with GYO_VIEW_AMBIENT_OCCLUSION the view's
// as PbrViewAmbientOcclusion folds it in (C declaration 5.3 point 5; StandardMaterial.hlsli calls it).

#include "ViewTextures.hlsli"
#include "Shadows.hlsli"

static const float kPbrPi = 3.14159265358979323846f;
// No real material reflects less than 2% at normal incidence: F0 below it fades the Fresnel term (and the ambient
// specular) out, Filament's pre-baked specular occlusion (pbr_lighting.wesl:318-323, pbr_ambient.wesl:21-24).
static const float3 kPbrF0Occlusion = float3(50.0f * 0.33f, 50.0f * 0.33f, 50.0f * 0.33f);

// pbr_lighting.wesl:127-138: the inverse square falloff, smoothly to nothing at the light's range.
float PbrDistanceAttenuation(float distanceSquare, float inverseRangeSquared)
{
    const float factor = distanceSquare * inverseRangeSquared;
    const float smoothFactor = saturate(1.0f - factor * factor);
    return smoothFactor * smoothFactor / max(distanceSquare, 0.0001f);
}

// pbr_lighting.wesl:145-151 (the normal distribution, specular D).
float PbrDGgx(float roughness, float NdotH)
{
    const float oneMinusNdotHSquared = 1.0f - NdotH * NdotH;
    const float a = NdotH * roughness;
    const float k = roughness / (oneMinusNdotHSquared + a * a);
    return k * k * (1.0f / kPbrPi);
}

// pbr_lighting.wesl:184-190 (the visibility, specular G).
float PbrVSmithGgxCorrelated(float roughness, float NdotV, float NdotL)
{
    const float a2 = roughness * roughness;
    const float lambdaV = NdotL * sqrt((NdotV - a2 * NdotV) * NdotV + a2);
    const float lambdaL = NdotV * sqrt((NdotL - a2 * NdotL) * NdotL + a2);
    return 0.5f / (lambdaV + lambdaL);
}

// pbr_lighting.wesl:305-316 (Schlick's Fresnel).
float3 PbrFSchlick3(float3 f0, float f90, float VdotH)
{
    return f0 + (f90 - f0) * pow(1.0f - VdotH, 5.0f);
}
float PbrFSchlick(float f0, float f90, float VdotH)
{
    return f0 + (f90 - f0) * pow(1.0f - VdotH, 5.0f);
}

// pbr_lighting.wesl:318-323: f90 for ambient occlusion.
float3 PbrFresnel(float3 f0, float LdotH)
{
    const float f90 = saturate(dot(f0, kPbrF0Occlusion));
    return PbrFSchlick3(f0, f90, LdotH);
}

// pbr_lighting.wesl:526-539: the polynomial scale and bias of the split-sum (no DFG lookup table).
float2 PbrFAb(float perceptualRoughness, float NdotV)
{
    const float4 c0 = float4(-1.0f, -0.0275f, -0.572f, 0.022f);
    const float4 c1 = float4(1.0f, 0.0425f, 1.04f, -0.04f);
    const float4 r = perceptualRoughness * c0 + c1;
    const float a004 = min(r.x * r.x, exp2(-9.28f * NdotV)) * r.x + r.y;
    return max(float2(-1.04f, 1.04f) * a004 + r.zw, float2(0.00005f, 0.00005f));
}

// pbr_lighting.wesl:541-543.
float3 PbrEnvBrdfApprox(float3 F0, float2 Fab)
{
    return F0 * Fab.x + Fab.y;
}

// pbr_lighting.wesl:545-551.
float PbrRoughnessOf(float perceptualRoughness)
{
    const float clamped = clamp(perceptualRoughness, 0.089f, 1.0f);
    return clamped * clamped;
}

// pbr_lighting.wesl:509-523 (Burley's diffuse).
float PbrFdBurley(float roughness, float NdotV, float NdotL, float LdotH)
{
    const float f90 = 0.5f + 2.0f * roughness * LdotH * LdotH;
    return PbrFSchlick(1.0f, f90, NdotL) * PbrFSchlick(1.0f, f90, NdotV) * (1.0f / kPbrPi);
}

// What a surface point brings to its lights (Bevy's LightingInput).
struct PbrSurface
{
    float3 position;
    // Unit normal and unit direction towards the camera.
    float3 N;
    float3 V;
    float NdotV;
    float perceptualRoughness;
    float roughness;
    float3 diffuseColor;
    float3 F0;
    // F0 of the surface were it all dielectric, and all metal (its base colour), and how metallic it is: the environment
    // light works its multiple scattering out for each and mixes them (environment_map.wesl:369-381).
    float3 dielectricF0;
    float3 metallicF0;
    float metallic;
    float2 Fab;
    // With the view's textures: the normal the shadows are offset along (the mesh's, before a normal map: Bevy's
    // world_normal), whether the shadows fall on it, and its pixel on the view's target.
    float3 shadowNormal;
    bool receivesShadows;
    float2 pixel;
};

// pbr_functions.wesl:267-287: the surface's colours from its base colour, metallic and reflectance.
PbrSurface PbrSurfaceOf(float3 position, float3 N, float3 V, float3 baseColor, float perceptualRoughness, float metallic, float reflectance)
{
    PbrSurface s;
    s.position = position;
    s.N = N;
    s.V = V;
    // pbr_functions.wesl:360 (Neubelt and Pettineo 2013).
    s.NdotV = max(dot(N, V), 0.0001f);
    s.perceptualRoughness = perceptualRoughness;
    s.roughness = PbrRoughnessOf(perceptualRoughness);
    s.diffuseColor = baseColor * (1.0f - metallic);
    const float3 dielectric = 0.16f * reflectance * reflectance * float3(1.0f, 1.0f, 1.0f);
    s.F0 = lerp(dielectric, baseColor, metallic);
    s.dielectricF0 = dielectric;
    s.metallicF0 = baseColor;
    s.metallic = metallic;
    s.Fab = PbrFAb(perceptualRoughness, s.NdotV);
    s.shadowNormal = N;
    s.receivesShadows = true;
    s.pixel = float2(0.0f, 0.0f);
    return s;
}

// The light from one direction L (unit, towards the light), per unit of the light's colour: (diffuse + specular) times
// N.L (pbr_lighting.wesl's directional_light, and point_light with no radius: the specular's L is L, its roughness the
// surface's).
float3 PbrFromDirection(PbrSurface s, float3 L)
{
    const float3 H = normalize(L + s.V);
    const float NdotL = saturate(dot(s.N, L));
    const float NdotH = saturate(dot(s.N, H));
    const float LdotH = saturate(dot(L, H));
    const float3 diffuse = s.diffuseColor * PbrFdBurley(s.roughness, s.NdotV, NdotL, LdotH);
    const float D = PbrDGgx(s.roughness, NdotH);
    const float Vis = PbrVSmithGgxCorrelated(s.roughness, s.NdotV, NdotL);
    const float3 F = PbrFresnel(s.F0, LdotH);
    // specular_multiscatter (pbr_lighting.wesl:330-343).
    float3 specular = (D * Vis) * F;
    specular *= 1.0f + s.F0 * (1.0f / (s.Fab.x + s.Fab.y) - 1.0f);
    return (diffuse + specular) * NdotL;
}

// pbr_ambient.wesl:8-27: the ambient light's diffuse and specular, the specular's occlusion, the ambient occlusion.
float3 PbrAmbient(PbrSurface s, float3 ambient, float3 occlusion)
{
    const float3 diffuseAmbient = PbrEnvBrdfApprox(s.diffuseColor, PbrFAb(1.0f, s.NdotV));
    const float3 specularAmbient = PbrEnvBrdfApprox(s.F0, s.Fab);
    const float specularOcclusion = saturate(dot(s.F0, kPbrF0Occlusion));
    return (diffuseAmbient + specularAmbient * specularOcclusion) * ambient * occlusion;
}

#ifdef GYO_VIEW_AMBIENT_OCCLUSION
// ssao/utils.wesl:5-11 (Jimenez et al. 2016, "Practical Realtime Strategies for Accurate Indirect Occlusion"): the
// visibility with the light bounced between the surfaces of this base colour.
float3 PbrSsaoMultibounce(float visibility, float3 baseColor)
{
    const float3 a = 2.0404f * baseColor - 0.3324f;
    const float3 b = -4.7951f * baseColor + 0.6417f;
    const float3 c = 2.7552f * baseColor + 0.6903f;
    const float3 x = float3(visibility, visibility, visibility);
    return max(x, ((x * a + b) * x + c) * x);
}

// pbr_fragment.wesl:540-549: the view's ambient occlusion at the surface's pixel taken into the diffuse occlusion (the
// smaller, its bounces counted) and made the specular occlusion (Lagarde and de Rousiers 2014).
void PbrViewAmbientOcclusion(PbrSurface s, float3 baseColor, inout float3 diffuseOcclusion, inout float specularOcclusion)
{
    const float ssao = ViewAmbientOcclusion(s.pixel);
    diffuseOcclusion = min(diffuseOcclusion, PbrSsaoMultibounce(ssao, baseColor));
    specularOcclusion = saturate(pow(s.NdotV + ssao, exp2(-16.0f * s.roughness - 1.0f)) - 1.0f + ssao);
}
#endif

#ifdef GYO_VIEW_ENVIRONMENT
// environment_map.wesl:403-407 ("Moving Frostbite to PBR 3.0", listing 22): the specular's main direction, from the
// reflection towards the normal as the surface roughens.
float3 PbrRadianceSampleDirection(float3 N, float3 R, float roughness)
{
    const float smoothness = saturate(1.0f - roughness);
    const float lerpFactor = smoothness * (sqrt(smoothness) + roughness);
    return lerp(N, R, lerpFactor);
}

// A world direction in the environment's cubes: turned by its rotation (GpuView::environmentRotation). Not mirrored in z
// (Bevy negates z, its world being right-handed; GYO's is left-handed as a cube's space is, C declaration 4.3 point 5).
// The rows are read from the view's buffer, not from a copy of the view: Direct3D 12's DXIL is made from the SPIR-V
// through SPIRV-Cross's HLSL, which loads an array of vectors taken on its own from a byte address buffer wrongly (a
// second loop, each float4 cut to its x: spirv_hlsl.cpp's read_access_chain_array). The arrays it loads within a whole
// struct (GpuCascade's, GpuColorGrading's) are right.
float3 PbrCubeDirection(float3 world)
{
    return float3(dot(viewBuffer[0].environmentRotation[0].xyz, world), dot(viewBuffer[0].environmentRotation[1].xyz, world),
                  dot(viewBuffer[0].environmentRotation[2].xyz, world));
}

// environment_map.wesl:321-333 (Fdez-Aguera 2019, "A Multiple-Scattering Microfacet Model for Real-Time Image-based
// Lighting"): single and multiple scattering's energy, and what is left for the diffuse.
struct PbrMultiscatter
{
    float3 FssEss;
    float3 FmsEms;
    float3 Edss;
};
PbrMultiscatter PbrMultiscatterOf(float3 F0, float2 Fab, float Ems, float specularOcclusion)
{
    PbrMultiscatter m;
    m.FssEss = (F0 * Fab.x + Fab.y) * specularOcclusion;
    const float3 Favg = F0 + (1.0f - F0) / 21.0f;
    m.FmsEms = m.FssEss * Favg / (1.0f - Ems * Favg) * Ems;
    m.Edss = 1.0f - (m.FssEss + m.FmsEms);
    return m;
}

// The environment's light at the surface, before the exposure (environment_map.wesl:240-276, 343-394;
// pbr_functions.wesl:741-744): the diffuse cube along the normal at level 0, the specular cube along the main direction
// at level perceptual roughness times its last, both times the intensity and turned into the cubes; the diffuse by the
// diffuse occlusion, the specular by the specular occlusion.
float3 PbrEnvironmentLight(PbrSurface s, GpuView view, float3 diffuseOcclusion, float specularOcclusion)
{
    const float intensity = view.environment.x;
    const float level = s.perceptualRoughness * view.environment.y;
    const float3 R = reflect(-s.V, s.N);
    const float3 irradiance = ViewEnvironmentDiffuse(PbrCubeDirection(s.N)) * intensity;
    const float3 radiance =
        ViewEnvironmentSpecular(PbrCubeDirection(PbrRadianceSampleDirection(s.N, R, s.roughness)), level) * intensity;
    // No real material reflects less than 2%: the Fresnel term fades below it (Filament's pre-baked specular occlusion).
    const float materialSpecularOcclusion = saturate(dot(s.F0, kPbrF0Occlusion));
    const float Ems = 1.0f - (s.Fab.x + s.Fab.y);
    const PbrMultiscatter dielectric = PbrMultiscatterOf(s.dielectricF0, s.Fab, Ems, materialSpecularOcclusion);
    const PbrMultiscatter metal = PbrMultiscatterOf(s.metallicF0, s.Fab, Ems, materialSpecularOcclusion);
    const float3 FssEss = lerp(dielectric.FssEss, metal.FssEss, s.metallic);
    const float3 FmsEms = lerp(dielectric.FmsEms, metal.FmsEms, s.metallic);
    const float3 kD = s.diffuseColor * dielectric.Edss;
    return (FmsEms + kD) * irradiance * diffuseOcclusion + FssEss * radiance * specularOcclusion;
}
#endif

// The light the view's lights and its ambient light give the surface, before the exposure (pbr_functions.wesl's
// apply_pbr_lighting: the directional lights, the point and spot lights, the ambient light; the occlusions only on the
// indirect light, pbr_functions.wesl:741-755).
float3 PbrLight(PbrSurface s, float3 diffuseOcclusion, float specularOcclusion)
{
    const GpuView view = viewBuffer[0];
    float3 light = float3(0.0f, 0.0f, 0.0f);
    for (uint i = 0; i < view.counts.x; ++i)
    {
        float shadow = 1.0f;
#ifdef GYO_VIEW_SHADOWS
        // Only the direct light is shadowed (Bevy's, pbr_functions.wesl's apply_pbr_lighting).
        if (s.receivesShadows)
        {
            shadow = DirectionalShadow(view, i, s.position, s.shadowNormal);
        }
#endif
        light += PbrFromDirection(s, view.directional[i].towardLight.xyz) * view.directional[i].colour.rgb * shadow;
    }
    float3 pointLight = float3(0.0f, 0.0f, 0.0f);
    for (uint j = 0; j < view.counts.y; ++j)
    {
        const GpuPointLight p = pointLights[j];
        const float3 toLight = p.positionInverseSquareRange.xyz - s.position;
        const float distanceSquare = dot(toLight, toLight);
        // Past its range the light gives nothing (its falloff is 0 there): no BRDF to work out.
        if (distanceSquare * p.positionInverseSquareRange.w >= 1.0f)
        {
            continue;
        }
        const float3 L = toLight * rsqrt(max(distanceSquare, 1.0e-12f));
        const float attenuation = PbrDistanceAttenuation(distanceSquare, p.positionInverseSquareRange.w);
        // pbr_lighting.wesl:816-820: the cone (a point light's scale 0, offset 1: 1).
        const float cone = saturate(dot(-p.spotDirectionScale.xyz, L) * p.spotDirectionScale.w + p.spotOffset.x);
        // Its shadow, on the direct light alone (as the directional lights').
        float shadow = 1.0f;
        if (s.receivesShadows && p.shadow.x >= 0)
        {
#ifdef GYO_VIEW_SHADOWS
            if (p.shadow.y == GYO_POINT_SHADOW_SPOT)
            {
                shadow = SpotShadow(view, p, s.position, s.shadowNormal);
            }
#endif
#ifdef GYO_VIEW_POINT_SHADOWS
            if (p.shadow.y == GYO_POINT_SHADOW_CUBE)
            {
                shadow = PointShadow(view, p, s.position, s.shadowNormal);
            }
#endif
        }
        pointLight += PbrFromDirection(s, L) * p.colour.rgb * (attenuation * cone * cone * shadow);
    }
    light += pointLight;
    // The environment's light (C declaration 4.3 point 4), and the ambient light besides it (Bevy adds both,
    // pbr_functions.wesl:735-756).
#ifdef GYO_VIEW_ENVIRONMENT
    if (view.environment.z > 0.5f)
    {
        light += PbrEnvironmentLight(s, view, diffuseOcclusion, specularOcclusion);
    }
#endif
    light += PbrAmbient(s, view.ambient.rgb, diffuseOcclusion);
    return light;
}
#endif
