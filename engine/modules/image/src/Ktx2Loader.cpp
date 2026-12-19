#include "engine/image/Ktx2Loader.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace GYO::Engine::Image {
namespace {

using Failure = Asset::LoaderFailure<Ktx2LoaderCode>;

// «KTX 20»\r\n\x1A\n
constexpr unsigned char kIdentifier[12] = {0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
// The identifier, nine uint32 header fields, four uint32 and two uint64 index fields.
constexpr std::size_t kHeaderBytes = 12 + 9 * 4;
constexpr std::size_t kIndexEnd = kHeaderBytes + 4 * 4 + 2 * 8;
// One level index entry: byteOffset, byteLength, uncompressedByteLength (uint64 each).
constexpr std::size_t kLevelEntryBytes = 3 * 8;

std::uint32_t U32(const std::byte* p) noexcept {
    return std::to_integer<std::uint32_t>(p[0]) | (std::to_integer<std::uint32_t>(p[1]) << 8) |
           (std::to_integer<std::uint32_t>(p[2]) << 16) | (std::to_integer<std::uint32_t>(p[3]) << 24);
}

std::uint64_t U64(const std::byte* p) noexcept { return std::uint64_t{U32(p)} | (std::uint64_t{U32(p + 4)} << 32); }

Base::Err<Failure> Fail(const Ktx2LoaderCode code, const char* message, const Asset::LoadContext& context,
                        const std::string& detail) {
    return Base::Err(Failure::Make(code, message, context.Id().Text() + " (" + context.Path() + "): " + detail));
}

struct FormatOf final {
    ImageFormat format;
    ColorSpace space;
};

std::optional<FormatOf> Recognised(const std::uint32_t vkFormat) noexcept {
    switch (vkFormat) {
    case kVkFormatR8G8B8A8Unorm: return FormatOf{ImageFormat::Rgba8, ColorSpace::Linear};
    case kVkFormatR8G8B8A8Srgb: return FormatOf{ImageFormat::Rgba8, ColorSpace::Srgb};
    case kVkFormatR16G16B16A16Sfloat: return FormatOf{ImageFormat::Rgba16Float, ColorSpace::Linear};
    case kVkFormatBc5UnormBlock: return FormatOf{ImageFormat::Bc5, ColorSpace::Linear};
    case kVkFormatBc7UnormBlock: return FormatOf{ImageFormat::Bc7, ColorSpace::Linear};
    case kVkFormatBc7SrgbBlock: return FormatOf{ImageFormat::Bc7, ColorSpace::Srgb};
    default: return std::nullopt;
    }
}

std::string Size(const std::uint32_t width, const std::uint32_t height) {
    return std::to_string(width) + "x" + std::to_string(height);
}

void PutU32(std::vector<std::byte>& out, const std::size_t at, const std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) out[at + i] = static_cast<std::byte>((value >> (8 * i)) & 0xFFu);
}

void PutU64(std::vector<std::byte>& out, const std::size_t at, const std::uint64_t value) {
    PutU32(out, at, static_cast<std::uint32_t>(value));
    PutU32(out, at + 4, static_cast<std::uint32_t>(value >> 32));
}

// A sample of a basic data format descriptor: its bit offset and length, the channel (with its qualifiers) and the
// range of values.
struct Sample final {
    std::uint32_t bitOffset;
    std::uint32_t bitLength;
    std::uint32_t channel;
    std::uint32_t upper;
    std::uint32_t lower = 0;
};

// The bytes of one texel block: a pixel, or a block of 4 by 4.
std::size_t TexelBlockBytes(const ImageFormat format) noexcept {
    return IsBlockFormat(format) ? 16 : LevelBytes(format, 1, 1);
}

// Khronos Data Format 1.3, section 5: the basic descriptor block of an image's format.
std::vector<std::uint32_t> BasicDescriptor(const ImageFormat format, const ColorSpace space) {
    constexpr std::uint32_t kPrimariesBt709 = 1;
    constexpr std::uint32_t kTransferLinear = 1;
    constexpr std::uint32_t kTransferSrgb = 2;
    constexpr std::uint32_t kSampleLinear = 0x10;  // KHR_DF_SAMPLE_DATATYPE_LINEAR, in the channel byte
    std::uint32_t model = 0;
    std::uint32_t blockDimensions = 0;  // each dimension minus 1, a byte each
    std::uint32_t bytesPlane0 = 0;
    std::vector<Sample> samples;
    switch (format) {
    case ImageFormat::Rgba8:
        model = 1;  // KHR_DF_MODEL_RGBSDA
        bytesPlane0 = 4;
        samples = {{0, 7, 0, 255}, {8, 7, 1, 255}, {16, 7, 2, 255},
                   // Alpha (KHR_DF_CHANNEL_RGBSDA_ALPHA) is linear in an sRGB image.
                   {24, 7, 15u | (space == ColorSpace::Srgb ? kSampleLinear : 0u), 255}};
        break;
    case ImageFormat::Bc7:
        model = 134;  // KHR_DF_MODEL_BC7
        blockDimensions = 3u | (3u << 8);
        bytesPlane0 = 16;
        samples = {{0, 127, 0, 0xFFFFFFFFu}};
        break;
    case ImageFormat::Bc5:
        model = 132;  // KHR_DF_MODEL_BC5 (red, then green)
        blockDimensions = 3u | (3u << 8);
        bytesPlane0 = 16;
        samples = {{0, 63, 0, 0xFFFFFFFFu}, {64, 63, 1, 0xFFFFFFFFu}};
        break;
    case ImageFormat::Rgba16Float: {
        model = 1;  // KHR_DF_MODEL_RGBSDA
        bytesPlane0 = 8;
        // KHR_DF_SAMPLE_DATATYPE_FLOAT | KHR_DF_SAMPLE_DATATYPE_SIGNED; the range 1.0f down to -1.0f.
        constexpr std::uint32_t kSignedFloat = 0x80u | 0x40u;
        constexpr std::uint32_t kOne = 0x3F800000u;
        constexpr std::uint32_t kMinusOne = 0xBF800000u;
        samples = {{0, 15, 0u | kSignedFloat, kOne, kMinusOne},
                   {16, 15, 1u | kSignedFloat, kOne, kMinusOne},
                   {32, 15, 2u | kSignedFloat, kOne, kMinusOne},
                   {48, 15, 15u | kSignedFloat, kOne, kMinusOne}};
        break;
    }
    }
    const std::uint32_t blockBytes = 24 + 16 * static_cast<std::uint32_t>(samples.size());
    const std::uint32_t transfer = space == ColorSpace::Srgb ? kTransferSrgb : kTransferLinear;
    std::vector<std::uint32_t> words{
        0,                                       // vendorId 0 (Khronos), descriptorType 0 (basic)
        2u | (blockBytes << 16),                 // versionNumber 2 (1.3), descriptorBlockSize
        model | (kPrimariesBt709 << 8) | (transfer << 16),  // flags 0: straight alpha
        blockDimensions,
        bytesPlane0,
        0,
    };
    for (const Sample& sample : samples) {
        words.push_back(sample.bitOffset | (sample.bitLength << 16) | (sample.channel << 24));
        words.push_back(0);  // sample position 0, 0, 0, 0
        words.push_back(sample.lower);
        words.push_back(sample.upper);
    }
    return words;
}

std::size_t AlignUp(const std::size_t value, const std::size_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

} // namespace

Base::Result<Ktx2Settings, Asset::LoaderFailure<Ktx2LoaderCode>> Ktx2Loader::ParseSettings(
    const std::optional<std::string_view> settingsJson) const {
    if (settingsJson && *settingsJson != "{}") {
        return Base::Err(Failure::Make(Ktx2LoaderCode::BadSettings,
                                       "a ktx2 image has no settings (the format comes from its vkFormat)",
                                       std::string(*settingsJson)));
    }
    return Ktx2Settings{};
}

Base::Result<ImageData, Asset::LoaderFailure<Ktx2LoaderCode>> Ktx2Loader::Load(const std::span<const std::byte> bytes,
                                                                               const Ktx2Settings& /*settings*/,
                                                                               Asset::LoadContext& context) const {
    const std::byte* const p = bytes.data();
    const std::size_t n = bytes.size();
    // 1
    bool identifier = n >= sizeof(kIdentifier);
    for (std::size_t i = 0; identifier && i < sizeof(kIdentifier); ++i) {
        identifier = std::to_integer<unsigned char>(p[i]) == kIdentifier[i];
    }
    if (!identifier) return Fail(Ktx2LoaderCode::NotKtx2, "not a KTX 2.0 file", context, "bytes=" + std::to_string(n));
    // 2
    if (n < kIndexEnd) {
        return Fail(Ktx2LoaderCode::BadHeader, "a KTX 2.0 file starts with its whole header and index", context,
                    "bytes=" + std::to_string(n));
    }
    const std::uint32_t vkFormat = U32(p + 12);
    const std::uint32_t width = U32(p + 20);
    const std::uint32_t height = U32(p + 24);
    const std::uint32_t depth = U32(p + 28);
    const std::uint32_t layers = U32(p + 32);
    const std::uint32_t faces = U32(p + 36);
    const std::uint32_t levels = U32(p + 40);
    const std::uint32_t supercompression = U32(p + 44);
    if (levels == 0 || n < kIndexEnd + std::size_t{levels} * kLevelEntryBytes) {
        return Fail(Ktx2LoaderCode::BadHeader, "a ktx2 image names at least one level and its whole level index",
                    context, "levelCount=" + std::to_string(levels) + " bytes=" + std::to_string(n));
    }
    if (width == 0 || height == 0) {
        return Fail(Ktx2LoaderCode::BadHeader, "a ktx2 image is at least 1 by 1", context, Size(width, height));
    }
    if (depth != 0 || layers != 0 || (faces != 1 && faces != 6) || (faces == 6 && width != height)) {
        return Fail(Ktx2LoaderCode::BadHeader,
                    "a ktx2 image is one 2D image or a cube of six square faces: no depth, no layers", context,
                    "pixelDepth=" + std::to_string(depth) + " layerCount=" + std::to_string(layers) +
                        " faceCount=" + std::to_string(faces) + " " + Size(width, height));
    }
    const ImageShape shape = faces == 6 ? ImageShape::Cube : ImageShape::Plane;
    // 3
    const std::optional<FormatOf> format = Recognised(vkFormat);
    if (!format) {
        return Fail(Ktx2LoaderCode::UnsupportedFormat,
                    "a ktx2 image is R8G8B8A8_UNORM, R8G8B8A8_SRGB, R16G16B16A16_SFLOAT, BC5_UNORM, BC7_UNORM or BC7_SRGB",
                    context,
                    "vkFormat=" + std::to_string(vkFormat));
    }
    // 4
    if (supercompression != 0) {
        return Fail(Ktx2LoaderCode::Supercompressed, "a ktx2 image is not supercompressed", context,
                    "supercompressionScheme=" + std::to_string(supercompression));
    }
    // 5
    const bool blocks = IsBlockFormat(format->format);
    if (levels > FullMipCount(width, height) || (blocks && (width % 4 != 0 || height % 4 != 0))) {
        return Fail(Ktx2LoaderCode::BadLevels,
                    "a ktx2 image has at most a full mip chain, and a block-compressed one a level 0 of whole blocks",
                    context, Size(width, height) + " levelCount=" + std::to_string(levels));
    }
    std::size_t total = 0;
    for (std::uint32_t i = 0; i < levels; ++i) {
        const std::byte* const entry = p + kIndexEnd + std::size_t{i} * kLevelEntryBytes;
        const std::uint64_t offset = U64(entry);
        const std::uint64_t length = U64(entry + 8);
        const std::size_t expected =
            LevelBytes(format->format, LevelExtent(width, i), LevelExtent(height, i)) * FacesOf(shape);
        if (length != expected || offset > n || length > n - offset) {
            return Fail(Ktx2LoaderCode::BadLevels, "each level of a ktx2 image is in the file, of its format's size",
                        context,
                        "level " + std::to_string(i) + ": byteOffset=" + std::to_string(offset) +
                            " byteLength=" + std::to_string(length) + " expected=" + std::to_string(expected) +
                            " bytes=" + std::to_string(n));
        }
        total += expected;
    }
    // 6
    if (width > kMaxDimension || height > kMaxDimension) {
        return Fail(Ktx2LoaderCode::TooLarge, "a ktx2 image is at most 16384 pixels wide and high", context,
                    Size(width, height));
    }
    std::vector<std::uint8_t> data;
    data.reserve(total);
    for (std::uint32_t i = 0; i < levels; ++i) {
        const std::byte* const entry = p + kIndexEnd + std::size_t{i} * kLevelEntryBytes;
        const auto* const first = reinterpret_cast<const std::uint8_t*>(p + U64(entry));
        data.insert(data.end(), first, first + U64(entry + 8));
    }
    return ImageData(width, height, format->space, format->format, levels, std::move(data), shape);
}

std::vector<std::byte> WriteKtx2(const ImageData& image) {
    const std::uint32_t levels = image.LevelCount();
    const std::vector<std::uint32_t> descriptor = BasicDescriptor(image.Format(), image.GetColorSpace());
    const std::size_t dfdOffset = kIndexEnd + std::size_t{levels} * kLevelEntryBytes;
    // dfdTotalSize, then the block.
    const std::size_t dfdBytes = 4 + descriptor.size() * 4;
    // lcm(4, the texel block's bytes): every block's bytes are 4, 8 or 16.
    const std::size_t alignment = std::max<std::size_t>(4, TexelBlockBytes(image.Format()));
    // The levels from the smallest (the last) to level 0.
    std::vector<std::size_t> offsets(levels);
    std::size_t end = dfdOffset + dfdBytes;
    for (std::uint32_t k = levels; k-- > 0;) {
        offsets[k] = AlignUp(end, alignment);
        end = offsets[k] + image.Level(k).size();
    }
    std::vector<std::byte> out(end, std::byte{0});
    for (std::size_t i = 0; i < sizeof(kIdentifier); ++i) out[i] = static_cast<std::byte>(kIdentifier[i]);
    PutU32(out, 12, VkFormatOf(image.Format(), image.GetColorSpace()));
    // typeSize: 1 for 8-bit channels and for block formats, 2 for half floats.
    PutU32(out, 16, image.Format() == ImageFormat::Rgba16Float ? 2 : 1);
    PutU32(out, 20, image.Width());
    PutU32(out, 24, image.Height());
    PutU32(out, 28, 0);  // pixelDepth
    PutU32(out, 32, 0);  // layerCount
    PutU32(out, 36, image.Faces());  // faceCount
    PutU32(out, 40, levels);
    PutU32(out, 44, 0);  // supercompressionScheme
    PutU32(out, 48, static_cast<std::uint32_t>(dfdOffset));
    PutU32(out, 52, static_cast<std::uint32_t>(dfdBytes));
    // kvdByteOffset, kvdByteLength, sgdByteOffset, sgdByteLength: none.
    for (std::uint32_t i = 0; i < levels; ++i) {
        const std::size_t entry = kIndexEnd + std::size_t{i} * kLevelEntryBytes;
        const std::size_t length = image.Level(i).size();
        PutU64(out, entry, offsets[i]);
        PutU64(out, entry + 8, length);
        PutU64(out, entry + 16, length);
    }
    PutU32(out, dfdOffset, static_cast<std::uint32_t>(dfdBytes));
    for (std::size_t w = 0; w < descriptor.size(); ++w) PutU32(out, dfdOffset + 4 + w * 4, descriptor[w]);
    for (std::uint32_t i = 0; i < levels; ++i) {
        const std::span<const std::uint8_t> level = image.Level(i);
        for (std::size_t b = 0; b < level.size(); ++b) out[offsets[i] + b] = static_cast<std::byte>(level[b]);
    }
    return out;
}

} // namespace GYO::Engine::Image
