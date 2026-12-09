// A full-screen pass's fragment shader of the tests (sdl_gpu.ssao): white where its two depth inputs differ at the
// pixel's texel (any difference, scaled past 1), black where they are the same, so a picture of it shows where two
// passes drew other depths. No parameters. Both read at the texel's centre by their samplers (a Depth target's is the
// nearest).
#include "Fullscreen.hlsli"

Texture2D<float> first : register(t0, space2);
SamplerState firstSampler : register(s0, space2);
Texture2D<float> second : register(t1, space2);
SamplerState secondSampler : register(s1, space2);

float4 main(FullscreenVarying input) : SV_Target0
{
    const float a = first.SampleLevel(firstSampler, input.uv, 0.0f);
    const float b = second.SampleLevel(secondSampler, input.uv, 0.0f);
    const float differs = a != b ? 1.0f : 0.0f;
    return float4(differs, differs, differs, 1.0f);
}
