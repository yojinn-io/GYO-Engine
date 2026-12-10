// StandardMaterial on a target of bytes (a camera without Hdr): lit, the camera's fog mixed in (fogEnabled), then
// graded and tonemapped with the camera's grading and curve and sRGB-encoded in this shader (Bevy's TONEMAP_IN_SHADER,
// bevy_pbr/src/render/pbr_functions.wesl:983-997); alpha straight.
#include "StandardMaterial.hlsli"
#include "Fog.hlsli"
#ifdef GYO_FORWARD_DECAL
#include "ForwardDecal.hlsli"
#endif
#include "Tonemapping.hlsli"

float4 main(Mesh3DVarying input, bool isFront : SV_IsFrontFace) : SV_Target0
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
    float4 light = StandardMaterialLight(input, isFront);
    if (flags.w > 0.5f)
    {
        light = ApplyFog(light, input.worldPosition);
    }
    const GpuView view = viewBuffer[0];
    return float4(LinearToSrgb(ToneMapping(view.counts.z, light.rgb, view.grading)), min(saturate(light.a), decalAlpha));
}
