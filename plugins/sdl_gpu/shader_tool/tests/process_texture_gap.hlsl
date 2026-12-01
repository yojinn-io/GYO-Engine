// A game's material shader that reads a texture of its own at t1 and not Mesh3D.hlsli's meshTexture at t0: SDL binds
// the material's first texture to slot 0, which this code does not read, so the tool refuses it.
#include "Mesh3D.hlsli"

Texture2D<float4> albedo : register(t1, space2);
SamplerState albedoSampler : register(s1, space2);

float4 main(Mesh3DVarying input) : SV_Target0
{
    return albedo.Sample(albedoSampler, input.uv);
}
