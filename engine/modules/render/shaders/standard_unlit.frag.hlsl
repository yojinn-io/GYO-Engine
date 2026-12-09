// StandardMaterial with unlit on a target of bytes: the linear colour with the camera's fog (fogEnabled; Bevy's unlit
// takes it too, bevy_pbr/src/render/pbr.wesl:83-89), sRGB-encoded; alpha straight. Not tonemapped (U1).
#include "StandardUnlit.hlsli"
#include "Fog.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    float4 colour = StandardUnlitColour(input);
    if (flags.w > 0.5f)
    {
        colour = ApplyFog(colour, input.worldPosition);
    }
    return float4(LinearToSrgb(colour.rgb), saturate(colour.a));
}
