#include "adapters/cvtt/CvttEncode.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>

#include "ConvectionKernels.h"

namespace GYO::Plugins::Cvtt::Detail {
namespace {

constexpr std::size_t kBlockBytes = 16;

// One row of up to NumParallelBlocks blocks, starting at block (bx, by), with the edge pixels repeated past the level.
void Gather(const std::span<const std::uint8_t> rgba, const std::uint32_t width, const std::uint32_t height, const std::uint32_t bx,
            const std::uint32_t by, std::array<cvtt::PixelBlockU8, cvtt::NumParallelBlocks>& blocks) {
    for (std::uint32_t b = 0; b < cvtt::NumParallelBlocks; ++b) {
        for (std::uint32_t py = 0; py < 4; ++py) {
            const std::uint32_t y = std::min(by * 4 + py, height - 1);
            for (std::uint32_t px = 0; px < 4; ++px) {
                const std::uint32_t x = std::min((bx + b) * 4 + px, width - 1);
                std::memcpy(blocks[b].m_pixels[py * 4 + px], rgba.data() + (std::size_t{y} * width + x) * 4, 4);
            }
        }
    }
}

template <typename Encode>
std::vector<std::uint8_t> EncodeLevel(const std::span<const std::uint8_t> rgba, const std::uint32_t width, const std::uint32_t height,
                                      Encode encode) {
    const std::uint32_t across = (width + 3) / 4;
    const std::uint32_t down = (height + 3) / 4;
    std::vector<std::uint8_t> out(std::size_t{across} * down * kBlockBytes);
    std::array<cvtt::PixelBlockU8, cvtt::NumParallelBlocks> blocks{};
    std::array<std::uint8_t, cvtt::NumParallelBlocks * kBlockBytes> encoded{};
    for (std::uint32_t by = 0; by < down; ++by) {
        for (std::uint32_t bx = 0; bx < across; bx += cvtt::NumParallelBlocks) {
            Gather(rgba, width, height, bx, by, blocks);
            encode(encoded.data(), blocks.data());
            const std::uint32_t real = std::min<std::uint32_t>(cvtt::NumParallelBlocks, across - bx);
            std::memcpy(out.data() + (std::size_t{by} * across + bx) * kBlockBytes, encoded.data(), real * kBlockBytes);
        }
    }
    return out;
}

// Godot's settings (modules/cvtt/image_compress_cvtt.cpp): the default flags, punch-through alpha kept, the BC7 plan of
// quality 5.
cvtt::Options OptionsOf(const bool uniform) {
    cvtt::Options options;
    options.flags = cvtt::Flags::Default | cvtt::Flags::BC7_RespectPunchThrough | (uniform ? cvtt::Flags::Uniform : 0u);
    return options;
}

} // namespace

std::vector<std::uint8_t> EncodeBc7(const std::span<const std::uint8_t> rgba, const std::uint32_t width, const std::uint32_t height) {
    const cvtt::Options options = OptionsOf(false);
    cvtt::BC7EncodingPlan plan;
    cvtt::Kernels::ConfigureBC7EncodingPlanFromQuality(plan, 5);
    return EncodeLevel(rgba, width, height, [&](std::uint8_t* out, const cvtt::PixelBlockU8* blocks) {
        cvtt::Kernels::EncodeBC7(out, blocks, options, plan);
    });
}

std::vector<std::uint8_t> EncodeBc5(const std::span<const std::uint8_t> rgba, const std::uint32_t width, const std::uint32_t height) {
    const cvtt::Options options = OptionsOf(true);
    return EncodeLevel(rgba, width, height, [&](std::uint8_t* out, const cvtt::PixelBlockU8* blocks) {
        cvtt::Kernels::EncodeBC5U(out, blocks, options);
    });
}

std::vector<std::uint8_t> DecodeBc7(const std::span<const std::uint8_t> blocks, const std::uint32_t width, const std::uint32_t height) {
    const std::uint32_t across = (width + 3) / 4;
    const std::uint32_t down = (height + 3) / 4;
    std::vector<std::uint8_t> out(std::size_t{width} * height * 4);
    std::array<cvtt::PixelBlockU8, cvtt::NumParallelBlocks> decoded{};
    std::array<std::uint8_t, cvtt::NumParallelBlocks * kBlockBytes> input{};
    for (std::uint32_t by = 0; by < down; ++by) {
        for (std::uint32_t bx = 0; bx < across; bx += cvtt::NumParallelBlocks) {
            const std::uint32_t real = std::min<std::uint32_t>(cvtt::NumParallelBlocks, across - bx);
            input.fill(0);
            std::memcpy(input.data(), blocks.data() + (std::size_t{by} * across + bx) * kBlockBytes, real * kBlockBytes);
            cvtt::Kernels::DecodeBC7(decoded.data(), input.data());
            for (std::uint32_t b = 0; b < real; ++b) {
                for (std::uint32_t p = 0; p < 16; ++p) {
                    const std::uint32_t x = (bx + b) * 4 + p % 4;
                    const std::uint32_t y = by * 4 + p / 4;
                    if (x < width && y < height) std::memcpy(out.data() + (std::size_t{y} * width + x) * 4, decoded[b].m_pixels[p], 4);
                }
            }
        }
    }
    return out;
}

} // namespace GYO::Plugins::Cvtt::Detail
