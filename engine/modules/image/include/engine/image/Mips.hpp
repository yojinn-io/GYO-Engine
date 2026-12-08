#pragma once

#include "engine/image/ImageData.hpp"

// The mip chain of an Rgba8 image (docs/architecture/target/v2/image.zh-Hant.md,
// section 7; Design Invariant IM-4). One function for the texture processor
// (offline) and PngLoader ("mipmaps": true, at run time), so both give the same
// levels byte for byte. Integer arithmetic only, except one correctly rounded
// square root and division per normal-map pixel, so every platform gives the
// same bytes too.

namespace GYO::Engine::Image {

struct MipOptions final {
    // The image is a normal map (Linear, x, y, z in R, G, B as 2 * byte / 255 - 1):
    // the averaged vector is made unit length again (Godot's renormalize).
    bool normalMap = false;
};

// image with a full mip chain (FullMipCount levels), its level 0 as given. Each
// level is a box filter of the one before: a pixel is the average of the 2 by 2
// pixels above it, and on an odd edge the last row or column is folded into the
// pixel before it (so a 5-wide level gives 2, the second of 3 columns). Srgb
// colour channels are averaged as linear light (the 8-bit sRGB transfer, through
// 16-bit linear values kept from level to level); alpha and Linear channels as
// they are. A Bc format, more than one level, or normalMap on an Srgb image is
// a Programmer Error.
[[nodiscard]] ImageData GenerateMips(const ImageData& image, MipOptions options = {});

} // namespace GYO::Engine::Image
