#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "engine/asset/AssetTypeName.hpp"

// A decoded image as the engine hands it to rendering
// (docs/architecture/target/v2/image.zh-Hant.md, section 2; Design Invariant
// IM-2): one format, one picture or the six faces of a cube, 1 to N mip
// levels, level 0 the largest.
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
// - Rgba16Float: 8 bytes per pixel, R, G, B, A in that order, each an IEEE
//   754 half-precision float, little-endian; linear light, values past 1 kept
//   (a sky's or an environment's light), so it is Linear. Rows as Rgba8's.
// - Level i is max(1, Width() >> i) by max(1, Height() >> i) pixels, and the
//   levels follow each other in one buffer, level 0 first. A cube's level holds
//   its six faces one after another, +X, -X, +Y, -Y, +Z, -Z, each a picture of
//   that level's size laid out as above (Bevy's mip-major data, the order of
//   KTX 2.0's levels and of a cube's layers).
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

// How the bytes of a level are laid out (Bevy's TextureFormat, these four).
enum class ImageFormat : std::uint8_t {
    Rgba8 = 1,
    Bc7 = 2,
    Bc5 = 3,
    Rgba16Float = 4,
};

[[nodiscard]] constexpr const char* ToString(const ImageFormat format) noexcept {
    switch (format) {
    case ImageFormat::Rgba8: return "Rgba8";
    case ImageFormat::Bc7: return "Bc7";
    case ImageFormat::Bc5: return "Bc5";
    case ImageFormat::Rgba16Float: return "Rgba16Float";
    }
    return "Unknown";
}

// Whether the format stores blocks of 4 by 4 pixels.
[[nodiscard]] constexpr bool IsBlockFormat(const ImageFormat format) noexcept {
    return format == ImageFormat::Bc7 || format == ImageFormat::Bc5;
}

// One picture, or the six square faces of a cube (Bevy's TextureViewDimension::Cube
// over an image of six layers).
enum class ImageShape : std::uint8_t {
    Plane = 1,
    Cube = 2,
};

[[nodiscard]] constexpr const char* ToString(const ImageShape shape) noexcept {
    switch (shape) {
    case ImageShape::Plane: return "Plane";
    case ImageShape::Cube: return "Cube";
    }
    return "Unknown";
}

// The faces of a cube (+X, -X, +Y, -Y, +Z, -Z).
inline constexpr std::uint32_t kCubeFaces = 6;
// The pictures of each level: 1, or a cube's kCubeFaces.
[[nodiscard]] constexpr std::uint32_t FacesOf(const ImageShape shape) noexcept { return shape == ImageShape::Cube ? kCubeFaces : 1; }
// Whether a plane of width x height holds a cube's faces stacked top to bottom in the cube's order (square faces of its
// width; Bevy's reinterpret_stacked_2d_as_array(6), bevy_image/src/image.rs:1442-1470).
[[nodiscard]] constexpr bool IsStackedCube(const std::uint32_t width, const std::uint32_t height) noexcept {
    return width > 0 && height == width * kCubeFaces;
}

// A half float of value, the lanes of an Rgba16Float texel (IEEE 754 binary16): rounded to nearest even; past the largest
// half (65504), the largest of its sign; not a number, 0. And the value of a half.
[[nodiscard]] std::uint16_t ToHalf(float value) noexcept;
[[nodiscard]] float FromHalf(std::uint16_t half) noexcept;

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

// The bytes of one picture of width by height pixels in this format (a cube's
// level is six of them).
[[nodiscard]] constexpr std::size_t LevelBytes(const ImageFormat format, const std::uint32_t width,
                                               const std::uint32_t height) noexcept {
    switch (format) {
    case ImageFormat::Rgba8: return std::size_t{width} * height * 4;
    case ImageFormat::Rgba16Float: return std::size_t{width} * height * 8;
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

    // levelCount levels of this format, level 0 first, in one buffer; each
    // level one picture (Plane) or six (Cube). A levelCount of 0 or above
    // FullMipCount(width, height), bytes.size() other than the levels'
    // pictures' LevelBytes summed, a width or height of 0, Bc5 or Rgba16Float
    // that is not Linear, or a cube that is not square is a Programmer Error.
    ImageData(std::uint32_t width, std::uint32_t height, ColorSpace colorSpace, ImageFormat format,
              std::uint32_t levelCount, std::vector<std::uint8_t> bytes, ImageShape shape = ImageShape::Plane);

    // Level 0's.
    [[nodiscard]] std::uint32_t Width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t Height() const noexcept { return height_; }
    // Bytes from one row of level 0 to the next: of pixels for Rgba8, of
    // blocks for the block formats.
    [[nodiscard]] std::uint32_t RowPitch() const noexcept;
    [[nodiscard]] ColorSpace GetColorSpace() const noexcept { return colorSpace_; }
    [[nodiscard]] ImageFormat Format() const noexcept { return format_; }
    [[nodiscard]] std::uint32_t LevelCount() const noexcept { return levelCount_; }
    [[nodiscard]] ImageShape Shape() const noexcept { return shape_; }
    // The pictures of each level: 1, or a cube's 6.
    [[nodiscard]] std::uint32_t Faces() const noexcept { return FacesOf(shape_); }
    // Level `level`'s bytes, all its faces; a level at or past LevelCount() is
    // a Programmer Error.
    [[nodiscard]] std::span<const std::uint8_t> Level(std::uint32_t level) const;
    // Face `face` of level `level`; a level at or past LevelCount() or a face
    // at or past Faces() is a Programmer Error.
    [[nodiscard]] std::span<const std::uint8_t> Face(std::uint32_t level, std::uint32_t face) const;
    // Level 0's bytes, all its faces (all of an image of one level).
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
    ImageShape shape_ = ImageShape::Plane;
    std::vector<std::uint8_t> bytes_;
};

} // namespace GYO::Engine::Image

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Image::ImageData> {
    static constexpr std::string_view value = "image";
};
