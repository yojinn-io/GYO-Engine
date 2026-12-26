// The linear output pass, fragment stage (render-pipeline D declaration 3.10 point 3; ShaderAbi.hpp's kOutputLinear*):
// the camera's current picture of linear light at this pixel (the picture is as large as the target; sampled at the
// texel's centre, where linear and nearest read the same), clamped and sRGB-encoded for the 8-bit target (RP-4: the
// target is bytes; Bevy's output is an sRGB format the hardware encodes, upscaling/mod.rs:64-80). The picture's colours
// are premultiplied (render's BlendMode::Premultiplied): the colour is encoded without its alpha and multiplied by it
// again, so an edge's coverage is not encoded (Q-D2R-1 A).
#include "Fullscreen.hlsli"
#include "Color.hlsli"

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

float4 main(FullscreenVarying input) : SV_Target0
{
    float width;
    float height;
    picture.GetDimensions(width, height);
    const float4 light = picture.Sample(pictureSampler, input.position.xy / float2(width, height));
    const float alpha = saturate(light.a);
    const float3 straight = alpha > 0.0f ? light.rgb / alpha : float3(0.0f, 0.0f, 0.0f);
    return float4(LinearToSrgb(straight) * alpha, alpha);
}
