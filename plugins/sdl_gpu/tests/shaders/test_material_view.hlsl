// A material's fragment shader of the tests that reads two of the view's textures (sdl_gpu.shader_data; the user's Q3
// C): the shadows and the ambient occlusion, its own texture before them and the view's buffer after them. Its colour
// is its texture times the instance's colour times the shadow at the uv's middle layer 0 and the occlusion there.
#define GYO_MATERIAL_TEXTURES 1
#define GYO_VIEW_SHADOWS 1
#define GYO_VIEW_AMBIENT_OCCLUSION 1
#include "Mesh3D.hlsli"
#include "ViewTextures.hlsli"
#include "Lighting.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float shadow = viewShadows.SampleCmpLevelZero(viewShadowsSampler, float3(0.5f, 0.5f, 0.0f), viewBuffer[0].ambient.x);
    const float occlusion = viewAmbientOcclusion.SampleLevel(viewAmbientOcclusionSampler, float2(0.5f, 0.5f), 0.0f);
    return meshTexture.Sample(meshSampler, input.uv) * input.color * float4(shadow * occlusion, shadow * occlusion, shadow * occlusion, 1.0f);
}
