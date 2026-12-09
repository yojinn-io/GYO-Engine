// StandardMaterial on a target of bytes (a camera without Hdr): lit, the camera's fog mixed in (fogEnabled), then
// graded and tonemapped with the camera's grading and curve and sRGB-encoded in this shader (Bevy's TONEMAP_IN_SHADER,
// bevy_pbr/src/render/pbr_functions.wesl:983-997); alpha straight.
#include "StandardMaterial.hlsli"
#include "Fog.hlsli"
#include "Tonemapping.hlsli"

float4 main(Mesh3DVarying input, bool isFront : SV_IsFrontFace) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    float4 light = StandardMaterialLight(input, isFront);
    if (flags.w > 0.5f)
    {
        light = ApplyFog(light, input.worldPosition);
    }
    const GpuView view = viewBuffer[0];
    return float4(LinearToSrgb(ToneMapping(view.counts.z, light.rgb, view.grading)), saturate(light.a));
}
