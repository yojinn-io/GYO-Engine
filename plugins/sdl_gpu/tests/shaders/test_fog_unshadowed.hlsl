// A material's fragment shader of the tests, an author's that mixes the camera's fog in (Fog.hlsli) without defining
// GYO_VIEW_SHADOWS: it compiles and reads none of the view's textures, so its inscattering is not shadowed
// (sdl_gpu.shader_data's [gs-fog-unshadowed]; render-pipeline D declaration 6.4, D1-2-4).
#include "Mesh3D.hlsli"
#include "Fog.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    return ApplyFog(input.color, input.worldPosition);
}
