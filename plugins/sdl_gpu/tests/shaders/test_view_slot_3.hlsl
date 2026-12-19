// A material's fragment shader of the tests that reads one of the view's textures, slot 3 (the environment's specular light), and nothing
// else (sdl_gpu.shader_data's [gs-view-slot]: the tool records slot 3 by its name).
#include "Mesh3D.hlsli"
#include "ViewTextures.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    const float value = viewEnvironmentSpecular.SampleLevel(viewEnvironmentSpecularSampler, float3(0.0f, 0.0f, 1.0f), 0.0f).r;
    return float4(value, value, value, 1.0f);
}
