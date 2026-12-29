// A full-screen pass's fragment shader of the tests (sdl_gpu.ssao): render's SsaoFastAcos of a cosine a rounding past
// 1, black where it is the arc cosine of 1 (0; of -1, pi) and white where it is anything else, a NaN too. Column i
// takes 1 plus i steps of a float, the lower half of the picture its negative. The bits are read, not the value
// compared: a compiler with fast maths takes no value for a NaN.
#include "Fullscreen.hlsli"
#include "Ssao.hlsli"

float4 main(FullscreenVarying input) : SV_Target0
{
    const float past = asfloat(asuint(1.0f) + uint(input.position.x));
    const bool negative = input.uv.y > 0.5f;
    const uint bits = asuint(SsaoFastAcos(negative ? -past : past));
    const bool exact = negative ? bits == asuint(kSsaoPi) : (bits & 0x7fffffffu) == 0u;
    const float wrong = exact ? 0.0f : 1.0f;
    return float4(wrong, wrong, wrong, 1.0f);
}
