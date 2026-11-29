// StandardMaterial on a target of linear light (a Hdr camera's picture): lit, the light written as it is for the
// tonemapping pass (not tonemapped twice); alpha straight.
#include "StandardMaterial.hlsli"

float4 main(Mesh3DVarying input, bool isFront : SV_IsFrontFace) : SV_Target0
{
    const float4 light = StandardMaterialLight(input, isFront);
    return float4(light.rgb, saturate(light.a));
}
