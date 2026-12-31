// Ported from Bevy (bevy_pbr/src/render/fog.rs; 6a911653f), modified. MIT License: licenses/Bevy-LICENSE-MIT.txt. Only
// the fog's fields are.
#ifndef GYO_RENDER_LIGHTING_INCLUDED
#define GYO_RENDER_LIGHTING_INCLUDED
// The lights a lit material reads (render-pipeline declaration 19.3 point 6; the C++ side is
// include/engine/render/ShaderAbi.hpp's GpuView and GpuPointLight, Design Invariant RD-4): two fragment
// storage buffers after the material's sampled textures: slot 0 the view (viewBuffer: the camera, its exposure and
// curve, the lights' header and the directional lights with their shadows' cascades, its fog and its colour grading), slot 1 the point and spot lights
// with their shadows (pointLights). Their registers, GYO_LIGHTING_VIEW_REGISTER t[the shader's sampler count] and
// GYO_LIGHTING_POINTS_REGISTER the next, are the shader tool's: it reads the shader once, then compiles it with them
// right after the textures it reads (its own and the view's, ViewTextures.hlsli; StandardMaterial's four, the
// shadows and the ambient occlusion: t6 and t7). The Engine's lit materials and a game's lit shaders read the same.
#include "../include/engine/render/LightingLimits.h"
#include "ColorGrading.hlsli"

#ifndef GYO_LIGHTING_VIEW_REGISTER
#error "the shader tool gives GYO_LIGHTING_VIEW_REGISTER (t[the shader's sampler count])"
#endif
#ifndef GYO_LIGHTING_POINTS_REGISTER
#error "the shader tool gives GYO_LIGHTING_POINTS_REGISTER (t[the shader's sampler count + 1])"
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

// The camera's distance fog (Bevy's GpuFog, bevy_pbr/src/render/fog.rs:18-33; Fog.hlsli mixes it in).
struct GpuFog
{
    // Its colour and the colour towards the directional lights (linear; w the strength).
    float4 colour;
    float4 directionalLightColour;
    // The falloff's values (Linear: x start, y end; Exponential and ExponentialSquared: x the density; Atmospheric: the
    // extinction); w the directional colour's exponent.
    float4 beExponent;
    // Atmospheric: the inscattering.
    float4 bi;
    // x the falloff (0 off, 1 linear, 2 exponential, 3 exponential squared, 4 atmospheric; RenderCommands.hpp's kFog*).
    uint4 falloff;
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
    // After the lights (render-pipeline D declaration 1.3 points 3 and 4): the camera's fog and its colour grading.
    GpuFog fog;
    GpuColorGrading grading;
    // The environment light (C declaration 4.3 point 4; the view's textures 2 and 3): x its intensity, y its specular
    // cube's last level, z 1 with one (else 0); and the cubes' direction of a world direction, the rows of a rotation
    // (cubeFromWorld; w 0).
    float4 environment;
    float4 environmentRotation[3];
    // The camera's view from clip (its projection's inverse), for mul(float4(ndc, depth, 1), viewFromClip): a depth
    // back in view space (ForwardDecal.hlsli).
    row_major float4x4 viewFromClip;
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
    // x its shadow's cube of the point shadows or layer of the shadow array (-1: no shadow), y its kind (0 a point
    // light's cube, 1 a spot light's layer; ShaderAbi.hpp's kPointShadow*).
    int4 shadow;
    // x the depth bias (world units towards the light), y the normal bias (times the distance to the light: a texel's
    // size there, times sqrt 2), z, w a cube's depth of the distance m along a face's axis: z + w / m.
    float4 shadowBiases;
    // A spot light's world to its view's clip space as four columns (as a cascade's).
    float4 clipFromWorld[4];
};

StructuredBuffer<GpuView> viewBuffer : register(GYO_LIGHTING_VIEW_REGISTER, space2);
StructuredBuffer<GpuPointLight> pointLights : register(GYO_LIGHTING_POINTS_REGISTER, space2);
#endif
