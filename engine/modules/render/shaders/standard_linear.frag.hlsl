// StandardMaterial on a target of linear light (a Hdr camera's picture): lit, the camera's fog mixed in (fogEnabled),
// the light written as it is for the tonemapping pass (not tonemapped twice); alpha straight.
#include "StandardMaterial.hlsli"
#include "Fog.hlsli"
#ifdef GYO_FORWARD_DECAL
#include "ForwardDecal.hlsli"
#endif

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
    return float4(light.rgb, min(saturate(light.a), decalAlpha));
}
