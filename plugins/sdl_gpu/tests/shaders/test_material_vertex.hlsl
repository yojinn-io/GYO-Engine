// A material shader of the tests with a vertex stage of its own (sdl_gpu.material, sdl_gpu.shader_data; render-effects
// declaration E0): its vertex stage (VertexMain, compiled with GYO_STAGE_VERTEX) moves each vertex, in local units, by
// offset.xyz, plus the camera's right axis (worldFromView's row 0) times weights.x, plus the pass's level-of-detail
// position times weights.y, plus the pass's first visibility range (xyz) times weights.z, then hands the vertex to the
// Engine's (Mesh3DVaryingOf). Its fragment stage (main): its texture times the instance's colour times offset.w; in the
// linear variant each as linear light (as test_material_tint's). Both stages read the one cbuffer, at the register
// GYO_MATERIAL_PARAMETERS_REGISTER gives each.
#include "Mesh3D.hlsli"

cbuffer Move : GYO_MATERIAL_PARAMETERS_REGISTER
{
    float4 offset;
    float4 weights;
};

#if GYO_TARGET_LINEAR
#define GYO_LINEAR_COLOUR_REGISTER b1
#include "LinearColour.hlsli"
#endif

Mesh3DVarying VertexMain(Mesh3DVertex input)
{
    input.position += offset.xyz + worldFromView[0].xyz * weights.x + lodPosition.xyz * weights.y + visibilityRanges[0].xyz * weights.z;
    return Mesh3DVaryingOf(input);
}

float4 main(Mesh3DVarying input) : SV_Target0
{
#if GYO_TARGET_LINEAR
    return LinearTexel(meshTexture.Sample(meshSampler, input.uv), 0) * LinearBytes(input.color) * offset.w;
#else
    return meshTexture.Sample(meshSampler, input.uv) * input.color * offset.w;
#endif
}
