#ifndef GYO_RENDER_LIGHTING_INCLUDED
#define GYO_RENDER_LIGHTING_INCLUDED
// The lights a lit material reads (render-pipeline declaration 19.3 point 6; the C++ side is
// include/engine/render/ShaderAbi.hpp's GpuView and GpuPointLight, Design Invariant RD-4): two fragment
// storage buffers after the material's sampled textures: slot 0 the view (viewBuffer: the camera, its exposure and
// curve, the lights' header and the directional lights with their shadows' cascades), slot 1 the point and spot lights
// (pointLights). A shader defines their registers before it includes this: GYO_LIGHTING_VIEW_REGISTER t[its sampler
// count] and GYO_LIGHTING_POINTS_REGISTER t[its sampler count + 1] (ViewTextures.hlsli defines both for a shader that
// samples the view's textures, after the material's and the view's it reads: StandardMaterial's four and the shadows, t5 and t6). The Engine's lit
// materials and a game's lit shaders read the same.
#include "../include/engine/render/LightingLimits.h"

#ifndef GYO_LIGHTING_VIEW_REGISTER
#error "a lit shader defines GYO_LIGHTING_VIEW_REGISTER (t[its texture count]) before it includes Lighting.hlsli"
#endif
#ifndef GYO_LIGHTING_POINTS_REGISTER
#error "a lit shader defines GYO_LIGHTING_POINTS_REGISTER (t[its texture count + 1]) before it includes Lighting.hlsli"
#endif

// One cascade of a directional light's shadow: world to its clip space as four columns (clip = c0 * p.x + c1 * p.y +
// c2 * p.z + c3), and x the world size of a texel of its layer, y the view-space distance it ends at.
struct GpuCascade
{
    float4 clipFromWorld[4];
    float4 texelSizeFarBound;
};

struct GpuDirectionalLight
{
    // The unit direction towards the light; w 0.
    float4 towardLight;
    // Its colour (linear) times its illuminance (lux); w 0.
    float4 colour;
    // x the depth bias (world units towards the light), y the normal bias (texels, times sqrt 2), z the part of a
    // cascade blended with the next.
    float4 shadowBiases;
    // x the shadow array's layer of its first cascade, y its cascades (0: no shadow).
    int4 shadow;
    GpuCascade cascades[GYO_MAX_CASCADES_PER_LIGHT];
};

struct GpuView
{
    // x, y, z the camera's position; w its exposure (what the lit light is multiplied by).
    float4 cameraPositionExposure;
    // x, y, z the ambient light (linear, times its brightness).
    float4 ambient;
    // x the directional lights, y the point and spot lights, z the camera's tonemapping method (TonemappingMethods.h), w
    // its shadow filtering method (LightingLimits.h).
    uint4 counts;
    // The camera's view-space depth of a world position p: dot(viewDepth, float4(p, 1)).
    float4 viewDepth;
    GpuDirectionalLight directional[GYO_MAX_DIRECTIONAL_LIGHTS];
};

struct GpuPointLight
{
    // x, y, z the position; w 1 / range^2.
    float4 positionInverseSquareRange;
    // x, y, z its colour (linear) times its luminous intensity (candela).
    float4 colour;
    // x, y, z the unit direction it shines along; w the cone's scale (0 for a point light).
    float4 spotDirectionScale;
    // x the cone's offset (1 for a point light).
    float4 spotOffset;
};

StructuredBuffer<GpuView> viewBuffer : register(GYO_LIGHTING_VIEW_REGISTER, space2);
StructuredBuffer<GpuPointLight> pointLights : register(GYO_LIGHTING_POINTS_REGISTER, space2);
#endif
