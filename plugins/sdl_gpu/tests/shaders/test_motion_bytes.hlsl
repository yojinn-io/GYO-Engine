// A full-screen pass's fragment shader of the tests (sdl_gpu.taa): a motion target (Rg16Float, uv units) read at the
// pixel's texel and written to bytes the test reads back. Each lane in pixels (uv times the target's size) as a 16-bit
// fixed-point value of 1/4096 pixel from -8: x's high and low bytes in red and green, y's in blue and alpha.
#include "Fullscreen.hlsli"

Texture2D<float4> motion : register(t0, space2);
SamplerState motionSampler : register(s0, space2);

float2 Bytes(float pixels)
{
    const float v = clamp(round((pixels + 8.0f) * 4096.0f), 0.0f, 65535.0f);
    const float high = floor(v / 256.0f);
    return float2(high, v - high * 256.0f) / 255.0f;
}

float4 main(FullscreenVarying input) : SV_Target0
{
    float width;
    float height;
    motion.GetDimensions(width, height);
    const float2 pixels = motion.SampleLevel(motionSampler, input.uv, 0.0f).rg * float2(width, height);
    return float4(Bytes(pixels.x), Bytes(pixels.y));
}
