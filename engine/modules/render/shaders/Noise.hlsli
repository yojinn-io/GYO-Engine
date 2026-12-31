// Ported from Bevy (bevy_pbr/src/render/utils.wesl; 6a911653f), modified. MIT License: licenses/Bevy-LICENSE-MIT.txt.
// Bevy's is after Alan Wolfe's article on blog.demofox.org (MIT: licenses/demofox-LICENSE.txt).
// Noise for the Engine's shaders.
#ifndef GYO_RENDER_NOISE_INCLUDED
#define GYO_RENDER_NOISE_INCLUDED

// Interleaved gradient noise (Jimenez 2014; Bevy's interleaved_gradient_noise, bevy_pbr/src/render/utils.wesl:43): 0 to 1
// over a pixel's integer coordinates, moved by the frame (64 frames apart). Its constants are Bevy's.
float InterleavedGradientNoise(float2 pixel, uint frame)
{
    const float2 xy = pixel + 5.588238f * float(frame % 64u);
    return frac(52.9829189f * frac(0.06711056f * xy.x + 0.00583715f * xy.y));
}

#endif
