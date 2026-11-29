#ifndef GYO_RENDER_LINEAR_COLOUR_INCLUDED
#define GYO_RENDER_LINEAR_COLOUR_INCLUDED
// The 2D and 3D passes on a linear target (ColourSpace::Linear; the C++ side is include/engine/render/ShaderAbi.hpp's
// LinearColourUniform, Design Invariant RD-4): every colour is taken to linear light before it is used. Fragment
// uniform slot 0 (b0, space3); a material with parameters of its own has them at b0 and defines
// GYO_LINEAR_COLOUR_REGISTER as b1 before it includes this (ShaderAbi.hpp, LinearColourSlotOf).
#include "Color.hlsli"

#ifndef GYO_LINEAR_COLOUR_REGISTER
#define GYO_LINEAR_COLOUR_REGISTER b0
#endif

cbuffer LinearColour : register(GYO_LINEAR_COLOUR_REGISTER, space3)
{
    // Lane i: 1 when the draw's texture i samples as linear light (an sRGB texture, a linear target), else 0 (bytes).
    float4 linearColour;
};

// Texture i's texel as linear light (taken as it is when it samples as linear light, else decoded); alpha as it is.
float4 LinearTexel(float4 texel, uint i)
{
    return float4(linearColour[i] > 0.5f ? texel.rgb : SrgbToLinear(texel.rgb), texel.a);
}

// A colour given as bytes (Color8: a vertex's or an instance's) as linear light; alpha as it is.
float4 LinearBytes(float4 colour)
{
    return float4(SrgbToLinear(colour.rgb), colour.a);
}

// The texel and the colour (bytes, Color8) as linear light, multiplied; alpha as it is.
float4 LinearTimes(float4 texel, float4 colour)
{
    const float3 light = linearColour.x > 0.5f ? texel.rgb : SrgbToLinear(texel.rgb);
    return float4(light * SrgbToLinear(colour.rgb), texel.a * colour.a);
}
#endif
