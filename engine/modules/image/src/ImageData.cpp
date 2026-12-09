#include "engine/image/ImageData.hpp"

#include <utility>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Image {
namespace {

// One face of level `level`.
std::size_t FaceBytes(const ImageFormat format, const std::uint32_t width, const std::uint32_t height,
                      const std::uint32_t level) noexcept {
    return LevelBytes(format, LevelExtent(width, level), LevelExtent(height, level));
}

// Where level `level` starts in the buffer.
std::size_t LevelOffset(const ImageFormat format, const std::uint32_t width, const std::uint32_t height,
                        const std::uint32_t faces, const std::uint32_t level) noexcept {
    std::size_t offset = 0;
    for (std::uint32_t i = 0; i < level; ++i) offset += FaceBytes(format, width, height, i) * faces;
    return offset;
}

} // namespace

ImageData::ImageData(const std::uint32_t width, const std::uint32_t height, const ColorSpace colorSpace,
                     std::vector<std::uint8_t> pixels)
    : width_(width), height_(height), colorSpace_(colorSpace), bytes_(std::move(pixels)) {
    GYO_ASSERT(bytes_.size() == std::size_t{width} * height * kBytesPerPixel);
}

ImageData::ImageData(const std::uint32_t width, const std::uint32_t height, const ColorSpace colorSpace,
                     const ImageFormat format, const std::uint32_t levelCount, std::vector<std::uint8_t> bytes,
                     const ImageShape shape)
    : width_(width), height_(height), colorSpace_(colorSpace), format_(format), levelCount_(levelCount), shape_(shape),
      bytes_(std::move(bytes)) {
    GYO_ASSERT(width > 0 && height > 0);
    GYO_ASSERT(levelCount >= 1 && levelCount <= FullMipCount(width, height));
    GYO_ASSERT((format != ImageFormat::Bc5 && format != ImageFormat::Rgba16Float) || colorSpace == ColorSpace::Linear);
    GYO_ASSERT(!IsBlockFormat(format) || (width % 4 == 0 && height % 4 == 0));
    GYO_ASSERT(shape == ImageShape::Plane || width == height);
    GYO_ASSERT(bytes_.size() == LevelOffset(format, width, height, FacesOf(shape), levelCount));
}

std::uint32_t ImageData::RowPitch() const noexcept {
    if (IsBlockFormat(format_)) return (width_ + 3) / 4 * 16;
    return static_cast<std::uint32_t>(LevelBytes(format_, width_, 1));
}

std::span<const std::uint8_t> ImageData::Level(const std::uint32_t level) const {
    GYO_ASSERT(level < levelCount_);
    if (bytes_.empty()) return {};
    return std::span<const std::uint8_t>(bytes_).subspan(LevelOffset(format_, width_, height_, Faces(), level),
                                                         FaceBytes(format_, width_, height_, level) * Faces());
}

std::span<const std::uint8_t> ImageData::Face(const std::uint32_t level, const std::uint32_t face) const {
    GYO_ASSERT(face < Faces());
    const std::span<const std::uint8_t> whole = Level(level);
    if (whole.empty()) return {};
    const std::size_t bytes = FaceBytes(format_, width_, height_, level);
    return whole.subspan(bytes * face, bytes);
}

std::span<const std::uint8_t> ImageData::Pixels() const noexcept {
    if (bytes_.empty()) return {};
    return std::span<const std::uint8_t>(bytes_).first(LevelBytes(format_, width_, height_) * Faces());
}

} // namespace GYO::Engine::Image
