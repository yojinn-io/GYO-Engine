// A forward decal of a StandardMaterial on a target of bytes (ForwardDecalMaterialOf; E declaration E.6.2 point 7):
// standard.frag's light at the surface's point and uv the decal gives (ForwardDecal.hlsli), its alpha the lesser of the
// material's and the decal's (Bevy's FORWARD_DECAL branch, bevy_pbr/src/render/pbr.wesl:55-60, 110).
#define GYO_FORWARD_DECAL 1
#include "StandardMaterial.hlsli"
#include "Fog.hlsli"
#include "ForwardDecal.hlsli"
#include "Tonemapping.hlsli"

float4 main(Mesh3DVarying input, bool isFront : SV_IsFrontFace) : SV_Target0
{
    GYO_VISIBILITY_RANGE_DITHER(input);
    const ForwardDecalInfo decal = GetForwardDecalInfo(input, forwardDecal.x);
    input.worldPosition = decal.worldPosition;
    input.uv = decal.uv;
    float4 light = StandardMaterialLight(input, isFront);
    if (flags.w > 0.5f)
    {
        light = ApplyFog(light, input.worldPosition);
    }
    const GpuView view = viewBuffer[0];
    return float4(LinearToSrgb(ToneMapping(view.counts.z, light.rgb, view.grading)), min(saturate(light.a), decal.alpha));
}
