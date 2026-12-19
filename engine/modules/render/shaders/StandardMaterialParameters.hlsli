#ifndef GYO_RENDER_STANDARD_MATERIAL_PARAMETERS_INCLUDED
#define GYO_RENDER_STANDARD_MATERIAL_PARAMETERS_INCLUDED
// StandardMaterial's parameters at fragment uniform slot 0 (b0, space3; the C++ side is
// include/engine/render/ShaderAbi.hpp's StandardMaterialParameters, Design Invariant RD-4): one cbuffer for its lit and
// its unlit shaders, with one float4 more for its forward decal shaders (GYO_FORWARD_DECAL; ForwardDecalParameters).
cbuffer StandardMaterialParameters : register(b0, space3)
{
    float4 baseColor;
    // x, y, z the emissive light; w the exposure's weight on it.
    float4 emissive;
    // x the perceptual roughness, y the metallic, z the reflectance.
    float4 surface;
    // x a normal map, y its green flipped, z both faces lit as the front, w the camera's fog mixed in (fogEnabled).
    float4 flags;
#ifdef GYO_FORWARD_DECAL
    // A forward decal's material (ForwardDecal.hlsli; ShaderAbi.hpp's ForwardDecalParameters): x the inverse of its
    // depth fade factor.
    float4 forwardDecal;
#endif
};
#endif
