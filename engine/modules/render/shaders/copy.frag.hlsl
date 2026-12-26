// The copy pass, fragment stage (render-pipeline D declaration 2.3 point 2; ShaderAbi.hpp's kCopy*): the camera's
// picture at this pixel (the picture is as large as the target; sampled at the texel's centre, where linear and nearest
// read the same), written as it is.
#include "Fullscreen.hlsli"

Texture2D<float4> picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

float4 main(FullscreenVarying input) : SV_Target0
{
    float width;
    float height;
    picture.GetDimensions(width, height);
    return picture.Sample(pictureSampler, input.position.xy / float2(width, height));
}
