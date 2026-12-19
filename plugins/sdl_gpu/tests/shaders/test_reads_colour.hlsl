// A material's fragment shader of the tests that reads one varying alone, the instance's colour, and not the first
// (the uv): Direct3D 12 links the stages by register, so the inputs DXC drops must be put back
// (v8-arch-gyo2-d3d12-pipeline, sdl_gpu.linkage; drawn by sdl_gpu.material). Its texture is read at a fixed point.
#include "Mesh3D.hlsli"

float4 main(Mesh3DVarying input) : SV_Target0
{
    return meshTexture.Sample(meshSampler, float2(0.5f, 0.5f)) * input.color;
}
