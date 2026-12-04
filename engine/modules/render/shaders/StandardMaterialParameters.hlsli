#ifndef GYO_RENDER_STANDARD_MATERIAL_PARAMETERS_INCLUDED
#define GYO_RENDER_STANDARD_MATERIAL_PARAMETERS_INCLUDED
// StandardMaterial's parameters at fragment uniform slot 0 (b0, space3; the C++ side is
// include/engine/render/ShaderAbi.hpp's StandardMaterialParameters, Design Invariant RD-4): one cbuffer for its lit and
// its unlit shaders.
cbuffer StandardMaterialParameters : register(b0, space3)
{
    float4 baseColor;
    // x, y, z the emissive light; w the exposure's weight on it.
    float4 emissive;
    // x the perceptual roughness, y the metallic, z the reflectance.
    float4 surface;
    // x a normal map, y its green flipped, z both faces lit as the front, w the camera's fog mixed in (fogEnabled).
    float4 flags;
};
#endif
