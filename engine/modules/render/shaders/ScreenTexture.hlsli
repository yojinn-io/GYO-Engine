#ifndef GYO_RENDER_SCREEN_TEXTURE_INCLUDED
#define GYO_RENDER_SCREEN_TEXTURE_INCLUDED
// The built-in screen texture material (ScreenTextureMaterial; ShaderAbi.hpp's kScreenTexture*): the texture's texel at
// this pixel's own place on the target (SV_Position; the picture is as large as the target, sampled at the texel's
// centre, where linear and nearest read the same, as copy.frag's), not at the mesh's uv.
#include "Mesh3D.hlsli"

float4 ScreenTexel(Mesh3DVarying input)
{
    float width;
    float height;
    meshTexture.GetDimensions(width, height);
    return meshTexture.Sample(meshSampler, input.position.xy / float2(width, height));
}
#endif
