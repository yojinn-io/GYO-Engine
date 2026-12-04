// A material's fragment shader of the tests that reads one of the view's textures, slot 2 (the environment's diffuse light), and nothing
// else (sdl_gpu.shader_data's [gs-view-slot]: the tool records slot 2 by its name).
#include "Mesh3D.hlsli"
#include "ViewTextures.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float value = viewEnvironmentDiffuse.SampleLevel(viewEnvironmentDiffuseSampler, float3(0.0f, 0.0f, 1.0f), 0.0f).r;
    return float4(value, value, value, 1.0f);
}
