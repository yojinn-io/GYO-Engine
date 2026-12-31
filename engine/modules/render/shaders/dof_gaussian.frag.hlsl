// Ported from Bevy (bevy_post_process/src/dof/dof.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// A depth of field Gaussian pass, fragment stage (render-pipeline G declaration 1.2 point 4; ShaderAbi.hpp's
// kDepthOfFieldGaussian*): Bevy's gaussian_horizontal and gaussian_vertical (dof.wesl), the direction a parameter.
// Inputs: t0 the picture, t1 the camera's depth (the nearest).
#include "DepthOfField.hlsli"

Texture2D<float> depth : register(t1, space2);
SamplerState depthSampler : register(s1, space2);

float4 main(FullscreenVarying input) : SV_Target0
{
    const float coc = DofCircleAt(depth, depthSampler, input.position.xy);
    return DofGaussianBlur(input.position.xy, coc, direction.xy);
}
