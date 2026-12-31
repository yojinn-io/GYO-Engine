// Ported from Bevy (bevy_pbr/src/render/pbr.wesl, pbr_functions.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
#ifndef GYO_RENDER_STANDARD_UNLIT_INCLUDED
#define GYO_RENDER_STANDARD_UNLIT_INCLUDED
// StandardMaterial with unlit (render-pipeline declaration 19.3 point 4; the user's Q-B4-1): its one texture, the base
// colour picture (Mesh3D.hlsli's meshTexture, t0, sampled decoded), and StandardMaterial's parameters at b0 (only the
// base colour read); no lights. The base colour, its picture and the instance's colour multiplied as linear light
// (Bevy's unlit, pbr.wesl:83-86); not tonemapped (U1). It reads the view's shadows (GYO_VIEW_SHADOWS, after its texture:
// t1) for the fog's inscattering alone (Fog.hlsli; Bevy's unlit takes apply_fog's shadows too, pbr.wesl:83-89).
#define GYO_VIEW_SHADOWS 1
#include "Mesh3D.hlsli"
#include "Color.hlsli"

#include "StandardMaterialParameters.hlsli"

float4 StandardUnlitColour(Mesh3DVarying input)
{
    return meshTexture.Sample(meshSampler, input.uv) * baseColor * float4(SrgbToLinear(input.color.rgb), input.color.a);
}
#endif
