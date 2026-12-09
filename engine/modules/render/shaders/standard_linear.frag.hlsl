// StandardMaterial on a target of linear light (a Hdr camera's picture): lit, the camera's fog mixed in (fogEnabled),
// the light written as it is for the tonemapping pass (not tonemapped twice); alpha straight.
#include "StandardMaterial.hlsli"
#include "Fog.hlsli"

float4 main(Mesh3DVarying input, bool isFront : SV_IsFrontFace) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    float4 light = StandardMaterialLight(input, isFront);
    if (flags.w > 0.5f)
    {
        light = ApplyFog(light, input.worldPosition);
    }
    return float4(light.rgb, saturate(light.a));
}
