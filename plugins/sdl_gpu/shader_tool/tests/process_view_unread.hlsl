// A game's lit material shader that declares all the view's textures (ViewTextures.hlsli) and reads the shadows alone:
// the ones it does not read take no register, and the lights' buffer comes right after the shadows.
#include "Mesh3D.hlsli"
#include "ViewTextures.hlsli"
#include "Lighting.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float shadow = viewShadows.SampleCmpLevelZero(viewShadowsSampler, float3(input.uv, 0.0f), 0.5f);
    return meshTexture.Sample(meshSampler, input.uv) * float4(viewBuffer[0].ambient.rgb * shadow, 1.0f);
}
