// StandardMaterial on a target of bytes (a camera without Hdr): lit, then tonemapped with the camera's curve and
// sRGB-encoded in this shader (Bevy's TONEMAP_IN_SHADER, bevy_pbr/src/render/pbr_functions.wesl:996-997); alpha
// straight.
#include "StandardMaterial.hlsli"
#include "Tonemapping.hlsli"

float4 main(Mesh3DVarying input, bool isFront : SV_IsFrontFace) : SV_Target0
{
    const float4 light = StandardMaterialLight(input, isFront);
    return float4(LinearToSrgb(Tonemap(viewLighting[0].counts.z, light.rgb)), saturate(light.a));
}
