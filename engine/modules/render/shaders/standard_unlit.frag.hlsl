// StandardMaterial with unlit on a target of bytes: the linear colour with the camera's fog (fogEnabled; Bevy's unlit
// takes it too, bevy_pbr/src/render/pbr.wesl:83-89), sRGB-encoded; alpha straight. Not tonemapped (U1).
#include "StandardUnlit.hlsli"
#include "Fog.hlsli"
#ifdef GYO_FORWARD_DECAL
#include "ForwardDecal.hlsli"
#endif

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    float decalAlpha = 1.0f;
#ifdef GYO_FORWARD_DECAL
    // A forward decal (standard*_decal.frag.hlsl): shaded at the surface's point and uv the decal gives
    // (ForwardDecal.hlsli), its alpha the lesser of the material's and the decal's (Bevy's FORWARD_DECAL branch,
    // bevy_pbr/src/render/pbr.wesl:55-60, 110).
    const ForwardDecalInfo decal = GetForwardDecalInfo(input, forwardDecal.x);
    input.worldPosition = decal.worldPosition;
    input.uv = decal.uv;
    decalAlpha = decal.alpha;
#endif
    float4 colour = StandardUnlitColour(input);
    if (flags.w > 0.5f)
    {
        colour = ApplyFog(colour, input.worldPosition);
    }
    return float4(LinearToSrgb(colour.rgb), min(saturate(colour.a), decalAlpha));
}
