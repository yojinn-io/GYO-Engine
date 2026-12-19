#ifndef GYO_RENDER_COLOR_GRADING_INCLUDED
#define GYO_RENDER_COLOR_GRADING_INCLUDED
// A camera's colour grading as the shaders take it (render-pipeline D declaration 1.3 point 4; the C++ side is
// include/engine/render/ShaderAbi.hpp's GpuColorGrading, Design Invariant RD-4): the tonemapping pass's parameters after
// its method, and the view's (Lighting.hlsli's GpuView) for a lit material on a target of bytes. Tonemapping.hlsli's
// ToneMapping grades with it.
struct GpuColorGrading
{
    // The white balance as rows: row times the colour (w 0).
    float4 balance[3];
    // Each section's value: x shadows, y midtones, z highlights (w 0).
    float4 saturation;
    float4 contrast;
    float4 gamma;
    float4 gain;
    float4 lift;
    // x the exposure (stops), y the hue rotation (radians), z the saturation after the curve, w the parts that run
    // (1 hue, 2 white balance, 4 sections; as a float).
    float4 exposureHueSaturationParts;
    // x, y the midtones' range.
    float4 midtonesRange;
};
#endif
