#pragma once

#include <cstdint>
#include <span>
#include <vector>

// The one place that knows Convection Texture Tools (cvtt): its types and calls
// appear only in this directory (Design Invariant CV-1 of
// docs/architecture/target/v2/cvtt.zh-Hant.md). The functions speak in levels
// of image's words: Rgba8 pixels in, 4 by 4 blocks of 16 bytes out (image's
// ImageData layout for Bc7 and Bc5).

namespace GYO::Plugins::Cvtt::Detail {

// One Rgba8 level of width by height (top row first) as BC7 blocks: ceil(width / 4) * ceil(height / 4) blocks, top
// row of blocks first. A partial block at the right or bottom edge repeats the edge pixels (Godot's way). The same
// bytes for the same pixels.
[[nodiscard]] std::vector<std::uint8_t> EncodeBc7(std::span<const std::uint8_t> rgba, std::uint32_t width, std::uint32_t height);

// The same as BC5 of the red and green channels (blue and alpha are not stored), the uniform channel weights of a
// normal map (Godot's cvtt::Flags::Uniform for two-channel images).
[[nodiscard]] std::vector<std::uint8_t> EncodeBc5(std::span<const std::uint8_t> rgba, std::uint32_t width, std::uint32_t height);

// BC7 blocks back to Rgba8 pixels of width by height (cvtt's decoder): what a GPU samples, for measuring a result.
[[nodiscard]] std::vector<std::uint8_t> DecodeBc7(std::span<const std::uint8_t> blocks, std::uint32_t width, std::uint32_t height);

} // namespace GYO::Plugins::Cvtt::Detail
