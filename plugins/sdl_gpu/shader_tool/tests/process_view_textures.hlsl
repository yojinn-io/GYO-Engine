// A game's lit material shader that reads two of the view's textures, the shadows and the ambient occlusion
// (ViewTextures.hlsli's flags): the tool records them after its own texture, and the lights' buffer after them.
#define GYO_MATERIAL_TEXTURES 1
#define GYO_VIEW_SHADOWS 1
#define GYO_VIEW_AMBIENT_OCCLUSION 1
#include "Mesh3D.hlsli"
#include "ViewTextures.hlsli"
#include "Lighting.hlsli"

cbuffer Parameters : register(b0, space3)
{
    float4 colour;
};

#if GYO_TARGET_LINEAR
#define GYO_LINEAR_COLOUR_REGISTER b1
#include "LinearColour.hlsli"
#endif

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float shadow = viewShadows.SampleCmpLevelZero(viewShadowsSampler, float3(input.uv, 0.0f), 0.5f);
    const float occlusion = viewAmbientOcclusion.SampleLevel(viewAmbientOcclusionSampler, input.uv, 0.0f);
    const float4 c = meshTexture.Sample(meshSampler, input.uv) * colour * float4(viewBuffer[0].ambient.rgb * shadow * occlusion, 1.0f);
#if GYO_TARGET_LINEAR
    return LinearTexel(c, 0);
#else
    return c;
#endif
}
