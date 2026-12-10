#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/image/ImageData.hpp"

// The loader of processed images: type "image", format "ktx2" (version 2), the
// Data Contract in docs/architecture/target/v2/image.zh-Hant.md section 6. A
// KTX 2.0 file of one 2D image or a cube (six square faces; no layers or
// depth), 1 to N mip levels of Rgba8, Bc7, Bc5 or Rgba16Float, not
// supercompressed (version 1 took no cube and no Rgba16Float). Its fixed fields are read here (no
// third party); the data format descriptor and the key/value data are not read,
// since the vkFormat names the format. The colour space comes from the vkFormat
// (_SRGB is Srgb). No settings, no references. A product registers it with
// AssetLoaderRegistry::Register<Ktx2Loader>().

namespace GYO::Engine::Image {

// The code of the first rule broken, in the order of the Data Contract's rules
// (image.zh-Hant.md section 6: 1 to 6); BadSettings is the settings' rule.
enum class Ktx2LoaderCode : std::uint8_t {
    // Fewer than 12 bytes, or not the KTX 2.0 identifier.
    NotKtx2 = 1,
    // The header, the index and the level index are not all in the file; the
    // width or the height is 0; there is a depth or an array of layers; the
    // faces are other than 1 or 6, or 6 of a width other than the height; or
    // no level is named.
    BadHeader = 2,
    // The vkFormat is none of R8G8B8A8_UNORM (37), R8G8B8A8_SRGB (43),
    // R16G16B16A16_SFLOAT (97), BC5_UNORM_BLOCK (141), BC7_UNORM_BLOCK (145),
    // BC7_SRGB_BLOCK (146).
    UnsupportedFormat = 3,
    // A supercompression scheme other than none (0).
    Supercompressed = 4,
    // More levels than a full mip chain; a block-compressed level 0 whose width
    // or height is not a multiple of 4; a level outside the file or of a length
    // other than its width, height, format and faces give.
    BadLevels = 5,
    // The width or the height is above Ktx2Loader::kMaxDimension.
    TooLarge = 6,
    // Any settings but none or the empty object.
    BadSettings = 7,
};

[[nodiscard]] constexpr const char* ToString(const Ktx2LoaderCode code) noexcept {
    switch (code) {
    case Ktx2LoaderCode::NotKtx2: return "NotKtx2";
    case Ktx2LoaderCode::BadHeader: return "BadHeader";
    case Ktx2LoaderCode::UnsupportedFormat: return "UnsupportedFormat";
    case Ktx2LoaderCode::Supercompressed: return "Supercompressed";
    case Ktx2LoaderCode::BadLevels: return "BadLevels";
    case Ktx2LoaderCode::TooLarge: return "TooLarge";
    case Ktx2LoaderCode::BadSettings: return "BadSettings";
    }
    return "Unknown";
}

struct Ktx2Settings final {
    [[nodiscard]] friend bool operator==(const Ktx2Settings&, const Ktx2Settings&) = default;
};

// The vkFormat values the loader takes (the Vulkan VkFormat enumeration).
inline constexpr std::uint32_t kVkFormatR8G8B8A8Unorm = 37;
inline constexpr std::uint32_t kVkFormatR8G8B8A8Srgb = 43;
inline constexpr std::uint32_t kVkFormatR16G16B16A16Sfloat = 97;
inline constexpr std::uint32_t kVkFormatBc5UnormBlock = 141;
inline constexpr std::uint32_t kVkFormatBc7UnormBlock = 145;
inline constexpr std::uint32_t kVkFormatBc7SrgbBlock = 146;

// The vkFormat of an image's format and colour space (the one a writer puts in
// the header; Bc5 and Rgba16Float are Linear).
[[nodiscard]] constexpr std::uint32_t VkFormatOf(const ImageFormat format, const ColorSpace space) noexcept {
    const bool srgb = space == ColorSpace::Srgb;
    switch (format) {
    case ImageFormat::Rgba8: return srgb ? kVkFormatR8G8B8A8Srgb : kVkFormatR8G8B8A8Unorm;
    case ImageFormat::Bc7: return srgb ? kVkFormatBc7SrgbBlock : kVkFormatBc7UnormBlock;
    case ImageFormat::Bc5: return kVkFormatBc5UnormBlock;
    case ImageFormat::Rgba16Float: return kVkFormatR16G16B16A16Sfloat;
    }
    return 0;
}

class Ktx2Loader final {
public:
    using Output = ImageData;
    using Settings = Ktx2Settings;
    using Code = Ktx2LoaderCode;

    static constexpr std::string_view kTypeName = "image";
    static constexpr std::array<std::string_view, 1> kFormats{"ktx2"};
    // The file's size: a 4096 by 4096 Rgba8 image with its mip chain is about
    // 90 MiB; a product may override it.
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{256} * 1024u * 1024u;
    // As PngLoader's.
    static constexpr std::uint32_t kMaxDimension = 16384;

    // None, or the empty object; anything else is BadSettings.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    [[nodiscard]] Base::Result<ImageData, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                          const Settings& settings,
                                                                          Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<Ktx2Loader>);

// The KTX 2.0 file of an image: the header (a cube's faceCount 6), the index,
// the level index, a basic data format descriptor (Khronos Data Format 1.3:
// RGBSDA, BC5 or BC7 model, BT.709 primaries, the sRGB or linear transfer,
// straight alpha; Rgba16Float's samples signed floats from -1 to 1, as libktx
// writes them), no key/value or supercompression data, and the levels from the
// smallest to the largest, a cube's level its faces in order, each level at an
// offset that is a multiple of lcm(4, the texel block's bytes) with zero bytes
// between them (KTX 2.0's mip padding). A tool writes its output
// with it; the same bytes for the same image.
[[nodiscard]] std::vector<std::byte> WriteKtx2(const ImageData& image);

} // namespace GYO::Engine::Image
