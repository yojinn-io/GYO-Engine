#include "engine/image/ImageData.hpp"

#include <utility>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Image {
namespace {

// Where level `level` starts in the buffer.
std::size_t LevelOffset(const ImageFormat format, const std::uint32_t width, const std::uint32_t height,
                        const std::uint32_t level) noexcept {
    std::size_t offset = 0;
    for (std::uint32_t i = 0; i < level; ++i) offset += LevelBytes(format, LevelExtent(width, i), LevelExtent(height, i));
    return offset;
}

} // namespace

ImageData::ImageData(const std::uint32_t width, const std::uint32_t height, const ColorSpace colorSpace,
                     std::vector<std::uint8_t> pixels)
    : width_(width), height_(height), colorSpace_(colorSpace), bytes_(std::move(pixels)) {
    GYO_ASSERT(bytes_.size() == std::size_t{width} * height * kBytesPerPixel);
}

ImageData::ImageData(const std::uint32_t width, const std::uint32_t height, const ColorSpace colorSpace,
                     const ImageFormat format, const std::uint32_t levelCount, std::vector<std::uint8_t> bytes)
    : width_(width), height_(height), colorSpace_(colorSpace), format_(format), levelCount_(levelCount),
      bytes_(std::move(bytes)) {
    GYO_ASSERT(width > 0 && height > 0);
    GYO_ASSERT(levelCount >= 1 && levelCount <= FullMipCount(width, height));
    GYO_ASSERT(format != ImageFormat::Bc5 || colorSpace == ColorSpace::Linear);
    GYO_ASSERT(format == ImageFormat::Rgba8 || (width % 4 == 0 && height % 4 == 0));
    GYO_ASSERT(bytes_.size() == LevelOffset(format, width, height, levelCount));
}

std::uint32_t ImageData::RowPitch() const noexcept {
    return format_ == ImageFormat::Rgba8 ? width_ * kBytesPerPixel : (width_ + 3) / 4 * 16;
}

std::span<const std::uint8_t> ImageData::Level(const std::uint32_t level) const {
    GYO_ASSERT(level < levelCount_);
    if (bytes_.empty()) return {};
    const std::size_t offset = LevelOffset(format_, width_, height_, level);
    return std::span<const std::uint8_t>(bytes_).subspan(
        offset, LevelBytes(format_, LevelExtent(width_, level), LevelExtent(height_, level)));
}

std::span<const std::uint8_t> ImageData::Pixels() const noexcept {
    if (bytes_.empty()) return {};
    return std::span<const std::uint8_t>(bytes_).first(LevelBytes(format_, width_, height_));
}

} // namespace GYO::Engine::Image
