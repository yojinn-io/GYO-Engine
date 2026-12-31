// Ported from Bevy (bevy_post_process/src/dof/dof.wesl; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// A depth of field Bokeh first pass, fragment stage (render-pipeline G declaration 1.2 point 4; ShaderAbi.hpp's
// kDepthOfFieldBokehFirst*): Bevy's bokeh_pass_a (dof.wesl), the vertical blur and, mixed half with it, the first
// diagonal's. Inputs: t0 the picture, t1 the camera's depth (the nearest). Writes the destination (SV_Target0, the
// vertical) and the auxiliary target (SV_Target1, the mix).
#include "DepthOfField.hlsli"

Texture2D<float> depth : register(t1, space2);
SamplerState depthSampler : register(s1, space2);

struct BokehOutput
{
    float4 vertical : SV_Target0;
    float4 diagonal : SV_Target1;
};

BokehOutput main(FullscreenVarying input)
{
    const float coc = DofCircleAt(depth, depthSampler, input.position.xy);
    const float4 vertical = DofBoxBlur(dofPicture, dofPictureSampler, input.position.xy, coc, float2(0.0f, 1.0f));
    const float4 diagonal = DofBoxBlur(dofPicture, dofPictureSampler, input.position.xy, coc, kDiagonalA);
    BokehOutput output;
    output.vertical = vertical;
    output.diagonal = lerp(vertical, diagonal, 0.5f);
    return output;
}
