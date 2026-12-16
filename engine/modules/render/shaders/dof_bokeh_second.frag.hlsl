// A depth of field Bokeh second pass, fragment stage (render-pipeline G declaration 1.2 point 4; ShaderAbi.hpp's
// kDepthOfFieldBokehSecond*): Bevy's bokeh_pass_b (dof.wesl), the first pass's vertical blur along the first diagonal
// mixed half with its auxiliary target along the second. Inputs: t0 the first pass's destination, t1 its auxiliary
// target (linear), t2 the camera's depth (the nearest).
#include "DepthOfField.hlsli"

Texture2D<float4> auxiliary : register(t1, space2);
SamplerState auxiliarySampler : register(s1, space2);
Texture2D<float> depth : register(t2, space2);
SamplerState depthSampler : register(s2, space2);

float4 main(FullscreenVarying input) : SV_Target0
{
    const float coc = DofCircleOfConfusion(depth.SampleLevel(depthSampler, input.position.xy / DofPictureSize(), 0.0f));
    const float4 first = DofBoxBlur(dofPicture, dofPictureSampler, input.position.xy, coc, kDiagonalA);
    const float4 second = DofBoxBlur(auxiliary, auxiliarySampler, input.position.xy, coc, kDiagonalB);
    return lerp(first, second, 0.5f);
}
