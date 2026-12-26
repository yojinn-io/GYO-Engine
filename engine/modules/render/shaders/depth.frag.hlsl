// The depth-only pass, fragment stage: writes no colour (the pass has no colour target; SDL_GPU wants a fragment
// shader in every pipeline). The depth is the rasterizer's. Its dithered variant (depth_dither.frag) takes the 3D pass's
// Mesh3DVarying (its vertex stage is mesh3d_dither.vert, or a material's) and discards by the instance's level, so the
// depth keeps the pixels the 3D pass draws (F declaration 2.3 point 7).
#ifdef GYO_VISIBILITY_RANGE_DITHER_ON
#include "Mesh3D.hlsli"

void main(Mesh3DVarying input)
{
    GYO_VISIBILITY_RANGE_DITHER(input);
}
#else
void main()
{
}
#endif
