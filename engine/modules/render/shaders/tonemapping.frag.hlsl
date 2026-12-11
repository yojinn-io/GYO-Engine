// The tonemapping pass, fragment stage (render-pipeline declaration section 16; ShaderAbi.hpp's kTonemapping*): the
// HDR picture's light at this pixel (the picture is as large as the target; sampled at the texel's centre), through the
// camera's grading and the method's curve (ToneMapping), written as linear light for the output pass to encode (D
// declaration 3.10 point 2; Bevy's tonemapping writes its main texture's format, tonemapping/node.rs:46-61); alpha as
// the picture's. The picture's colours are premultiplied (render's BlendMode::Premultiplied): the curve takes the colour
// without its alpha, and the result is multiplied by it again, so an edge's coverage is not put through the curve
// (Q-D2R-1 A).
#include "Fullscreen.hlsli"
#include "Tonemapping.hlsli"

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

cbuffer TonemappingParameters : register(b0, space3)
{
    // x: Tonemapping::Method's value; y, z, w: 0.
    float4 tonemapping;
    GpuColorGrading grading;
};

float4 main(FullscreenVarying input) : SV_Target0
{
    float width;
    float height;
    picture.GetDimensions(width, height);
    const float4 light = picture.Sample(pictureSampler, input.position.xy / float2(width, height));
    const float alpha = saturate(light.a);
    const float3 straight = alpha > 0.0f ? light.rgb / alpha : float3(0.0f, 0.0f, 0.0f);
    const float3 mapped = ToneMapping((uint)tonemapping.x, straight, grading);
    return float4(mapped * alpha, alpha);
}
