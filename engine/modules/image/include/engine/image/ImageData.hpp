#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "engine/asset/AssetTypeName.hpp"

// A decoded image as the engine hands it to rendering
// (docs/architecture/target/v2/image.zh-Hant.md, section 2; Design Invariant
// IM-2): one format, 1 to N mip levels, level 0 the largest.
//
// - Rgba8: 4 bytes per pixel, R, G, B, A in that order, 8 bits each;
//   alpha is straight (not premultiplied); row 0 is the top row of the
//   picture and pixel 0 of a row its left pixel, so texture coordinate
//   (0, 0) is the top-left corner; nothing is flipped on load, and a
//   renderer whose quads run bottom-up turns the coordinates round at its one
//   UV conversion (master pitfall 17); rows follow each other with no
//   padding: RowPitch() is Width() * 4.
// - Bc7, Bc5: 4 by 4 blocks of 16 bytes, the top row of blocks first, the
//   blocks of a row left to right (the block compressed formats as the GPU
//   APIs store them); a level of w by h pixels is ceil(w / 4) * ceil(h / 4)
//   blocks. Bc5 holds two channels of data, so it is Linear.
// - Level i is max(1, Width() >> i) by max(1, Height() >> i) pixels, and the
//   levels follow each other in one buffer, level 0 first (Bevy's mip-major
//   data with one layer).
// - The colour space says how a renderer samples the bytes: Srgb (colour
//   pictures, the default) or Linear (data such as normal maps).
//
// Immutable once made; read it from any thread and destroy it on any thread
// (AS-10 (c)). Its type name for the catalog is "image".

namespace GYO::Engine::Image {

enum class ColorSpace : std::uint8_t {
    Srgb = 1,
    Linear = 2,
};

[[nodiscard]] constexpr const char* ToString(const ColorSpace space) noexcept {
    switch (space) {
    case ColorSpace::Srgb: return "Srgb";
    case ColorSpace::Linear: return "Linear";
    }
    return "Unknown";
}

// How the bytes of a level are laid out (Bevy's TextureFormat, these three).
enum class ImageFormat : std::uint8_t {
    Rgba8 = 1,
    Bc7 = 2,
    Bc5 = 3,
};

[[nodiscard]] constexpr const char* ToString(const ImageFormat format) noexcept {
    switch (format) {
    case ImageFormat::Rgba8: return "Rgba8";
    case ImageFormat::Bc7: return "Bc7";
    case ImageFormat::Bc5: return "Bc5";
    }
    return "Unknown";
}

// Level `level`'s width (or height) for a level 0 of `extent` pixels.
[[nodiscard]] constexpr std::uint32_t LevelExtent(const std::uint32_t extent, const std::uint32_t level) noexcept {
    const std::uint32_t shifted = level >= 32 ? 0 : extent >> level;
    return shifted == 0 ? 1 : shifted;
}

// The levels of a full mip chain for a level 0 of width by height:
// floor(log2(max(width, height))) + 1.
[[nodiscard]] constexpr std::uint32_t FullMipCount(const std::uint32_t width, const std::uint32_t height) noexcept {
    std::uint32_t largest = width > height ? width : height;
    std::uint32_t count = 1;
    while (largest > 1) {
        largest >>= 1;
        ++count;
    }
    return count;
}

// The bytes of one level of width by height pixels in this format.
[[nodiscard]] constexpr std::size_t LevelBytes(const ImageFormat format, const std::uint32_t width,
                                               const std::uint32_t height) noexcept {
    switch (format) {
    case ImageFormat::Rgba8: return std::size_t{width} * height * 4;
    case ImageFormat::Bc7:
    case ImageFormat::Bc5: return std::size_t{(width + 3) / 4} * ((height + 3) / 4) * 16;
    }
    return 0;
}

class ImageData final {
public:
    static constexpr std::uint32_t kBytesPerPixel = 4;

    // 0 by 0, no pixels.
    ImageData() = default;

    // One Rgba8 level. pixels.size() other than width * height * 4 is a
    // Programmer Error.
    ImageData(std::uint32_t width, std::uint32_t height, ColorSpace colorSpace, std::vector<std::uint8_t> pixels);

    // levelCount levels of this format, level 0 first, in one buffer. A
    // levelCount of 0 or above FullMipCount(width, height), bytes.size() other
    // than the levels' LevelBytes summed, a width or height of 0, or Bc5 that
    // is not Linear is a Programmer Error.
    ImageData(std::uint32_t width, std::uint32_t height, ColorSpace colorSpace, ImageFormat format,
              std::uint32_t levelCount, std::vector<std::uint8_t> bytes);

    // Level 0's.
    [[nodiscard]] std::uint32_t Width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t Height() const noexcept { return height_; }
    // Bytes from one row of level 0 to the next: of pixels for Rgba8, of
    // blocks for the block formats.
    [[nodiscard]] std::uint32_t RowPitch() const noexcept;
    [[nodiscard]] ColorSpace GetColorSpace() const noexcept { return colorSpace_; }
    [[nodiscard]] ImageFormat Format() const noexcept { return format_; }
    [[nodiscard]] std::uint32_t LevelCount() const noexcept { return levelCount_; }
    // Level `level`'s bytes; a level at or past LevelCount() is a Programmer
    // Error.
    [[nodiscard]] std::span<const std::uint8_t> Level(std::uint32_t level) const;
    // Level 0's bytes (all of an image of one level).
    [[nodiscard]] std::span<const std::uint8_t> Pixels() const noexcept;
    // Every level's bytes, level 0 first.
    [[nodiscard]] std::span<const std::uint8_t> Bytes() const noexcept { return bytes_; }

    [[nodiscard]] friend bool operator==(const ImageData&, const ImageData&) = default;

private:
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
    ColorSpace colorSpace_ = ColorSpace::Srgb;
    ImageFormat format_ = ImageFormat::Rgba8;
    std::uint32_t levelCount_ = 1;
    std::vector<std::uint8_t> bytes_;
};

} // namespace GYO::Engine::Image

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Image::ImageData> {
    static constexpr std::string_view value = "image";
};
