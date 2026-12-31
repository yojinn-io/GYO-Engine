// Ported from Bevy (bevy_pbr/src/render/fog.wesl, pbr_functions.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. The atmospheric falloff is, through Bevy, after iquilezles.org/articles/fog, which
// states no licence: not confirmed; it is to be written anew.
#ifndef GYO_RENDER_FOG_INCLUDED
#define GYO_RENDER_FOG_INCLUDED
// The camera's distance fog on a surface's light (render-pipeline D declaration 1.3 point 3; Bevy's apply_fog,
// bevy_pbr/src/render/pbr_functions.wesl:865-919, and its formulas, bevy_pbr/src/render/fog.wesl:12-77): the view's
// GpuFog (Lighting.hlsli), the distance from the camera by length (not the view's z), the colour towards each
// directional light added by its alignment, times the camera's exposure. Linear light, after the lights and before the
// curve. StandardMaterial's shaders mix it in when their fogEnabled is set; a game's shader includes this file for the
// same. A shader that defines GYO_VIEW_SHADOWS before it includes this (StandardMaterial's, lit and unlit) reads the
// view's shadows: each directional light's inscattering is taken away where the fragment is in its shadow (Bevy's
// fetch_directional_shadow in apply_fog, pbr_functions.wesl:880-907; render-pipeline D declaration 6.3 point 1), by the
// view direction as the normal and whatever the mesh's receivesShadows (the shadow is the air's between the light and
// the camera, not the surface's). Without it, the inscattering is not shadowed.
#include "Lighting.hlsli"
#ifdef GYO_VIEW_SHADOWS
#include "ViewTextures.hlsli"
#include "Shadows.hlsli"
#endif

// fog.wesl:12-25.
float4 FogColourWithScattering(GpuFog fog, float3 scattering)
{
    if (fog.directionalLightColour.a > 0.0f)
    {
        return float4(fog.colour.rgb + scattering * fog.directionalLightColour.rgb * fog.directionalLightColour.a, fog.colour.a);
    }
    return fog.colour;
}

// The light at worldPosition with the camera's fog; alpha as it is. No fog: as it is.
float4 ApplyFog(float4 light, float3 worldPosition)
{
    const GpuView view = viewBuffer[0];
    const GpuFog fog = view.fog;
    const uint falloff = fog.falloff.x;
    if (falloff == 0u)
    {
        return light;
    }
    const float3 viewToWorld = worldPosition - view.cameraPositionExposure.xyz;
    const float distance = length(viewToWorld);
    float3 scattering = float3(0.0f, 0.0f, 0.0f);
    if (fog.directionalLightColour.a > 0.0f && distance > 0.0f)
    {
        const float3 direction = viewToWorld / distance;
        for (uint i = 0u; i < view.counts.x; ++i)
        {
            const GpuDirectionalLight d = view.directional[i];
            float shadow = 1.0f;
#ifdef GYO_VIEW_SHADOWS
            // A light without a shadow has no cascades: DirectionalShadow gives 1.
            shadow = DirectionalShadow(view, i, worldPosition, -direction);
#endif
            scattering += pow(max(dot(direction, d.towardLight.xyz), 0.0f), fog.beExponent.w) * d.colour.rgb * view.cameraPositionExposure.w * shadow;
        }
    }
    float4 colour = FogColourWithScattering(fog, scattering);
    if (falloff == 4u)
    {
        // fog.wesl:63-77.
        const float3 extinction = 1.0f - 1.0f / exp(distance * fog.beExponent.xyz);
        const float3 inscattering = 1.0f - 1.0f / exp(distance * fog.bi.xyz);
        return float4(light.rgb * (1.0f - extinction * colour.a) + colour.rgb * inscattering * colour.a, light.a);
    }
    if (falloff == 1u)
    {
        // fog.wesl:27-38.
        colour.a *= 1.0f - saturate((fog.beExponent.y - distance) / (fog.beExponent.y - fog.beExponent.x));
    }
    else if (falloff == 2u)
    {
        // fog.wesl:40-49.
        colour.a *= 1.0f - 1.0f / exp(distance * fog.beExponent.x);
    }
    else
    {
        // fog.wesl:51-61.
        const float d = distance * fog.beExponent.x;
        colour.a *= 1.0f - 1.0f / exp(d * d);
    }
    return float4(lerp(light.rgb, colour.rgb, colour.a), light.a);
}
#endif
