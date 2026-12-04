// A game's lit material shader that declares the view's ambient occlusion and does not read it: the shader compiler
// drops it, the lights' buffer stays past the gap it leaves, and SDL would bind the buffer where the code does not read
// it, so the tool refuses it.
#define GYO_MATERIAL_TEXTURES 1
#define GYO_VIEW_SHADOWS 1
#define GYO_VIEW_AMBIENT_OCCLUSION 1
#include "Mesh3D.hlsli"
#include "ViewTextures.hlsli"
#include "Lighting.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float shadow = viewShadows.SampleCmpLevelZero(viewShadowsSampler, float3(input.uv, 0.0f), 0.5f);
    return meshTexture.Sample(meshSampler, input.uv) * float4(viewBuffer[0].ambient.rgb * shadow, 1.0f);
}
