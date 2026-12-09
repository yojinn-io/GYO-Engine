// A forward decal of a StandardMaterial with unlit on a target of bytes: standard_unlit.frag's colour at the decal's
// point and uv, its alpha the lesser of the material's and the decal's (standard_decal.frag). Not tonemapped (U1).
#define GYO_FORWARD_DECAL 1
#include "StandardUnlit.hlsli"
#include "Fog.hlsli"
#include "ForwardDecal.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    const ForwardDecalInfo decal = GetForwardDecalInfo(input, forwardDecal.x);
    input.worldPosition = decal.worldPosition;
    input.uv = decal.uv;
    float4 colour = StandardUnlitColour(input);
    if (flags.w > 0.5f)
    {
        colour = ApplyFog(colour, input.worldPosition);
    }
    return float4(LinearToSrgb(colour.rgb), min(saturate(colour.a), decal.alpha));
}
