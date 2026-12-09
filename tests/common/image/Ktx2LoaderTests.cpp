#include "doctest/doctest.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/image/ImageData.hpp"
#include "engine/image/Ktx2Loader.hpp"
#include "engine/image/Mips.hpp"

// The "image"/"ktx2" Data Contract (image.zh-Hant.md section 6): every rule and
// condition, their order, the formats and colour spaces, the levels as stored,
// the settings, a file written by the contract script, and WriteKtx2's output
// read back. The files here are written byte by byte, so each test shows the
// header it means.

using namespace GYO::Engine;
using Image::ColorSpace;
using Image::ImageData;
using Image::ImageFormat;
using Image::Ktx2Loader;
using Image::Ktx2LoaderCode;

namespace {

using Bytes = std::vector<std::byte>;

void Put32(Bytes& out, const std::size_t at, const std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) out[at + i] = static_cast<std::byte>((value >> (8 * i)) & 0xFFu);
}

void Put64(Bytes& out, const std::size_t at, const std::uint64_t value) {
    Put32(out, at, static_cast<std::uint32_t>(value));
    Put32(out, at + 4, static_cast<std::uint32_t>(value >> 32));
}

// A KTX 2.0 file's fields; Make() writes them with each level's bytes after the level index, in level order, level i
// filled with the byte 16 * i + its index within the level (mod 256).
struct Ktx2 final {
    std::uint32_t vkFormat = Image::kVkFormatR8G8B8A8Srgb;
    std::uint32_t width = 4;
    std::uint32_t height = 4;
    std::uint32_t depth = 0;
    std::uint32_t layers = 0;
    std::uint32_t faces = 1;
    std::uint32_t levels = 1;
    std::uint32_t supercompression = 0;
    // Each level's length; empty: as the format gives.
    std::vector<std::uint64_t> lengths{};
    // Added to level `shifted`'s offset.
    std::optional<std::uint32_t> shifted{};
    std::uint64_t shift = 0;

    [[nodiscard]] std::uint64_t Length(const std::uint32_t level) const {
        if (!lengths.empty()) return lengths[level];
        const ImageFormat format = vkFormat == Image::kVkFormatBc7SrgbBlock || vkFormat == Image::kVkFormatBc7UnormBlock
                                       ? ImageFormat::Bc7
                                   : vkFormat == Image::kVkFormatBc5UnormBlock      ? ImageFormat::Bc5
                                   : vkFormat == Image::kVkFormatR16G16B16A16Sfloat ? ImageFormat::Rgba16Float
                                                                                    : ImageFormat::Rgba8;
        return Image::LevelBytes(format, Image::LevelExtent(width, level), Image::LevelExtent(height, level)) *
               (faces == 6 ? 6 : 1);
    }

    [[nodiscard]] Bytes Make() const {
        const std::size_t index = 80;
        std::size_t at = index + std::size_t{levels} * 24;
        Bytes out(at, std::byte{0});
        const unsigned char identifier[12] = {0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
        for (std::size_t i = 0; i < 12; ++i) out[i] = static_cast<std::byte>(identifier[i]);
        Put32(out, 12, vkFormat);
        Put32(out, 16, 1);
        Put32(out, 20, width);
        Put32(out, 24, height);
        Put32(out, 28, depth);
        Put32(out, 32, layers);
        Put32(out, 36, faces);
        Put32(out, 40, levels);
        Put32(out, 44, supercompression);
        for (std::uint32_t i = 0; i < levels; ++i) {
            const std::uint64_t length = Length(i);
            Put64(out, index + i * 24, at + (shifted == i ? shift : 0));
            Put64(out, index + i * 24 + 8, length);
            Put64(out, index + i * 24 + 16, length);
            for (std::uint64_t b = 0; b < length; ++b) out.push_back(static_cast<std::byte>((16 * i + b) % 256));
            at += length;
        }
        return out;
    }
};

Base::Result<ImageData, Asset::LoaderFailure<Ktx2LoaderCode>> Load(const Bytes& bytes) {
    Asset::LoadContext context(Asset::AssetId("test.image"), "textures/test.ktx2", Ktx2Loader::kDefaultMaxBytes);
    return Ktx2Loader{}.Load(std::span<const std::byte>(bytes), {}, context);
}

void Expect(const Bytes& bytes, const Ktx2LoaderCode code) {
    const auto loaded = Load(bytes);
    REQUIRE_FALSE(loaded.has_value());
    CHECK(loaded.error().code == code);
}

Bytes ReadFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    const std::vector<char> chars((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    Bytes out(chars.size());
    for (std::size_t i = 0; i < chars.size(); ++i) out[i] = static_cast<std::byte>(chars[i]);
    return out;
}

} // namespace

TEST_CASE("Ktx2Loader reads each format with its colour space and every level as stored") {
    struct Case final {
        std::uint32_t vkFormat;
        ImageFormat format;
        ColorSpace space;
    };
    for (const Case c : {Case{37, ImageFormat::Rgba8, ColorSpace::Linear}, Case{43, ImageFormat::Rgba8, ColorSpace::Srgb},
                         Case{141, ImageFormat::Bc5, ColorSpace::Linear}, Case{145, ImageFormat::Bc7, ColorSpace::Linear},
                         Case{146, ImageFormat::Bc7, ColorSpace::Srgb}}) {
        CAPTURE(c.vkFormat);
        const Ktx2 file{.vkFormat = c.vkFormat, .width = 8, .height = 4, .levels = 4};
        const auto loaded = Load(file.Make());
        REQUIRE(loaded.has_value());
        CHECK(loaded->Format() == c.format);
        CHECK(loaded->GetColorSpace() == c.space);
        CHECK(loaded->Width() == 8);
        CHECK(loaded->Height() == 4);
        REQUIRE(loaded->LevelCount() == 4);
        for (std::uint32_t i = 0; i < 4; ++i) {
            CAPTURE(i);
            const auto level = loaded->Level(i);
            REQUIRE(level.size() == file.Length(i));
            CHECK(level[0] == 16 * i);
            CHECK(level[level.size() - 1] == (16 * i + level.size() - 1) % 256);
        }
    }
}

TEST_CASE("Ktx2Loader reads a cube of half floats: Linear, each level its six faces in order") {
    const auto loaded = Load(Ktx2{.vkFormat = Image::kVkFormatR16G16B16A16Sfloat, .faces = 6, .levels = 3}.Make());
    REQUIRE(loaded.has_value());
    CHECK(loaded->Format() == ImageFormat::Rgba16Float);
    CHECK(loaded->GetColorSpace() == ColorSpace::Linear);
    CHECK(loaded->Shape() == Image::ImageShape::Cube);
    CHECK(loaded->Faces() == 6);
    REQUIRE(loaded->LevelCount() == 3);
    // A 4 by 4 face is 128 bytes, 2 by 2 32, 1 by 1 8; level i's byte b is 16 * i + b.
    for (std::uint32_t i = 0; i < 3; ++i) {
        CAPTURE(i);
        const std::size_t face = Image::LevelBytes(ImageFormat::Rgba16Float, 4u >> i, 4u >> i);
        REQUIRE(loaded->Level(i).size() == face * 6);
        for (std::uint32_t f = 0; f < 6; ++f) {
            CAPTURE(f);
            const auto bytes = loaded->Face(i, f);
            REQUIRE(bytes.size() == face);
            CHECK(bytes[0] == static_cast<std::uint8_t>((16 * i + f * face) % 256));
            CHECK(bytes.data() == loaded->Level(i).data() + f * face);
        }
    }
}

TEST_CASE("Ktx2Loader rule 1: NotKtx2") {
    Expect({}, Ktx2LoaderCode::NotKtx2);
    Bytes bytes = Ktx2{}.Make();
    Expect(Bytes(bytes.begin(), bytes.begin() + 11), Ktx2LoaderCode::NotKtx2);
    bytes[5] = std::byte{'1'};  // «KTX 10»
    Expect(bytes, Ktx2LoaderCode::NotKtx2);
}

TEST_CASE("Ktx2Loader rule 2: BadHeader") {
    const Bytes whole = Ktx2{.levels = 2}.Make();
    SUBCASE("cut inside the header and index") { Expect(Bytes(whole.begin(), whole.begin() + 79), Ktx2LoaderCode::BadHeader); }
    SUBCASE("cut inside the level index") { Expect(Bytes(whole.begin(), whole.begin() + 80 + 47), Ktx2LoaderCode::BadHeader); }
    SUBCASE("no level") { Expect(Ktx2{.levels = 0}.Make(), Ktx2LoaderCode::BadHeader); }
    SUBCASE("a width or a height of 0") {
        Expect(Ktx2{.width = 0}.Make(), Ktx2LoaderCode::BadHeader);
        Expect(Ktx2{.height = 0}.Make(), Ktx2LoaderCode::BadHeader);
    }
    SUBCASE("a depth, layers, faces other than 1 or 6, a cube that is not square") {
        Expect(Ktx2{.depth = 1}.Make(), Ktx2LoaderCode::BadHeader);
        Expect(Ktx2{.layers = 1}.Make(), Ktx2LoaderCode::BadHeader);
        Expect(Ktx2{.layers = 1, .faces = 6}.Make(), Ktx2LoaderCode::BadHeader);
        Expect(Ktx2{.faces = 0}.Make(), Ktx2LoaderCode::BadHeader);
        Expect(Ktx2{.faces = 2}.Make(), Ktx2LoaderCode::BadHeader);
        Expect(Ktx2{.faces = 5}.Make(), Ktx2LoaderCode::BadHeader);
        Expect(Ktx2{.width = 4, .height = 2, .faces = 6}.Make(), Ktx2LoaderCode::BadHeader);
        // Six square faces are a cube (version 2).
        CHECK(Load(Ktx2{.faces = 6}.Make()).has_value());
    }
}

TEST_CASE("Ktx2Loader rule 3: UnsupportedFormat") {
    // R8G8B8_SRGB, BC1_RGBA_SRGB_BLOCK, BC6H_UFLOAT_BLOCK, R16G16B16A16_UNORM, R32G32B32A32_SFLOAT,
    // VK_FORMAT_UNDEFINED.
    for (const std::uint32_t vkFormat : {29u, 134u, 143u, 91u, 109u, 0u}) {
        CAPTURE(vkFormat);
        Expect(Ktx2{.vkFormat = vkFormat, .lengths = {64}}.Make(), Ktx2LoaderCode::UnsupportedFormat);
    }
}

TEST_CASE("Ktx2Loader rule 4: Supercompressed") {
    for (const std::uint32_t scheme : {1u, 2u, 3u}) {
        CAPTURE(scheme);
        Expect(Ktx2{.supercompression = scheme}.Make(), Ktx2LoaderCode::Supercompressed);
    }
}

TEST_CASE("Ktx2Loader rule 5: BadLevels") {
    SUBCASE("more levels than a full chain") {
        Expect(Ktx2{.width = 4, .height = 2, .levels = 4}.Make(), Ktx2LoaderCode::BadLevels);
    }
    SUBCASE("a block-compressed level 0 that is not whole blocks") {
        Expect(Ktx2{.vkFormat = 146, .width = 6, .height = 4, .lengths = {32}}.Make(), Ktx2LoaderCode::BadLevels);
        Expect(Ktx2{.vkFormat = 141, .width = 4, .height = 2, .lengths = {16}}.Make(), Ktx2LoaderCode::BadLevels);
        // Rgba8 may be any size.
        CHECK(Load(Ktx2{.width = 6, .height = 3}.Make()).has_value());
    }
    SUBCASE("a level of the wrong length") {
        Expect(Ktx2{.levels = 2, .lengths = {64, 15}}.Make(), Ktx2LoaderCode::BadLevels);
        Expect(Ktx2{.levels = 2, .lengths = {65, 16}}.Make(), Ktx2LoaderCode::BadLevels);
        // A cube's level is its six faces: one face's bytes are too few.
        Expect(Ktx2{.faces = 6, .lengths = {64}}.Make(), Ktx2LoaderCode::BadLevels);
        // A half float's pixel is 8 bytes.
        Expect(Ktx2{.vkFormat = 97, .lengths = {64}}.Make(), Ktx2LoaderCode::BadLevels);
    }
    SUBCASE("a level outside the file") {
        Expect(Ktx2{.levels = 2, .shifted = 1, .shift = 1}.Make(), Ktx2LoaderCode::BadLevels);
        Expect(Ktx2{.shifted = 0, .shift = 1ull << 40}.Make(), Ktx2LoaderCode::BadLevels);
        const Bytes whole = Ktx2{.levels = 2}.Make();
        Expect(Bytes(whole.begin(), whole.end() - 1), Ktx2LoaderCode::BadLevels);
    }
}

TEST_CASE("Ktx2Loader rule 6: TooLarge") {
    // A 16385 by 1 Rgba8 level of the right length.
    Expect(Ktx2{.width = 16385, .height = 1}.Make(), Ktx2LoaderCode::TooLarge);
    Expect(Ktx2{.width = 1, .height = 16385}.Make(), Ktx2LoaderCode::TooLarge);
    CHECK(Load(Ktx2{.width = 16384, .height = 1}.Make()).has_value());
}

TEST_CASE("Ktx2Loader checks its rules in their order") {
    // 2 before 3: no level and an unknown format.
    Expect(Ktx2{.vkFormat = 0, .levels = 0}.Make(), Ktx2LoaderCode::BadHeader);
    // 3 before 4.
    Expect(Ktx2{.vkFormat = 0, .supercompression = 2, .lengths = {64}}.Make(), Ktx2LoaderCode::UnsupportedFormat);
    // 4 before 5: supercompressed levels have other lengths.
    Expect(Ktx2{.supercompression = 2, .lengths = {10}}.Make(), Ktx2LoaderCode::Supercompressed);
    // 5 before 6.
    Expect(Ktx2{.width = 16385, .height = 1, .lengths = {4}}.Make(), Ktx2LoaderCode::BadLevels);
}

TEST_CASE("Ktx2Loader settings: none or the empty object") {
    const Ktx2Loader loader;
    CHECK(loader.ParseSettings(std::nullopt).has_value());
    CHECK(loader.ParseSettings("{}").has_value());
    for (const std::string_view bad : {R"({"colorSpace":"linear"})", "[]", "not json"}) {
        CAPTURE(bad);
        const auto parsed = loader.ParseSettings(bad);
        REQUIRE_FALSE(parsed.has_value());
        CHECK(parsed.error().code == Ktx2LoaderCode::BadSettings);
    }
}

TEST_CASE("WriteKtx2: the loader reads back what it writes, the levels from the smallest, aligned, the same bytes") {
    std::vector<std::uint8_t> pixels(6 * 5 * 4);
    for (std::size_t i = 0; i < pixels.size(); ++i) pixels[i] = static_cast<std::uint8_t>(i * 7);
    const ImageData rgba = Image::GenerateMips(ImageData(6, 5, ColorSpace::Srgb, pixels));
    std::vector<std::uint8_t> blocks(Image::LevelBytes(ImageFormat::Bc7, 8, 8) + 16 * 3);
    for (std::size_t i = 0; i < blocks.size(); ++i) blocks[i] = static_cast<std::uint8_t>(i * 13 + 1);
    const ImageData bc7(8, 8, ColorSpace::Linear, ImageFormat::Bc7, 4, blocks);
    const ImageData bc5(4, 4, ColorSpace::Linear, ImageFormat::Bc5, 3, std::vector<std::uint8_t>(48, 9));
    // A cube of half floats, 4 by 4, three levels: (128 + 32 + 8) bytes a face.
    std::vector<std::uint8_t> halves(168 * 6);
    for (std::size_t i = 0; i < halves.size(); ++i) halves[i] = static_cast<std::uint8_t>(i * 5 + 3);
    const ImageData cube(4, 4, ColorSpace::Linear, ImageFormat::Rgba16Float, 3, halves, Image::ImageShape::Cube);
    for (const ImageData* image : {&rgba, &bc7, &bc5, &cube}) {
        CAPTURE(Image::ToString(image->Format()));
        const Bytes bytes = Image::WriteKtx2(*image);
        const auto loaded = Load(bytes);
        REQUIRE(loaded.has_value());
        CHECK(*loaded == *image);
        CHECK(Image::WriteKtx2(*image) == bytes);
        // KTX 2.0's level order and mip padding: level 0 last, each offset a multiple of lcm(4, the block's bytes).
        const std::size_t alignment = image->Format() == ImageFormat::Rgba8         ? 4
                                      : image->Format() == ImageFormat::Rgba16Float ? 8
                                                                                    : 16;
        std::uint64_t previous = 0;
        for (std::uint32_t i = image->LevelCount(); i-- > 0;) {
            std::uint64_t offset = 0;
            for (std::size_t b = 0; b < 8; ++b) offset |= std::to_integer<std::uint64_t>(bytes[80 + i * 24 + b]) << (8 * b);
            CAPTURE(i);
            CHECK(offset % alignment == 0);
            CHECK(offset > previous);
            previous = offset;
        }
        // A data format descriptor follows the level index.
        std::uint32_t dfdOffset = 0;
        for (std::size_t b = 0; b < 4; ++b) dfdOffset |= std::to_integer<std::uint32_t>(bytes[48 + b]) << (8 * b);
        CHECK(dfdOffset == 80 + image->LevelCount() * 24);
    }
}

TEST_CASE("Ktx2Loader reads a file written by the contract script, and WriteKtx2 writes the same bytes") {
    // contract/bc7_srgb_8x8_4levels.ktx2: make_ktx2_example.py, written from the specification apart from WriteKtx2;
    // BC7 sRGB, 8 by 8, four levels, block k of level i all bytes 16 * i + k.
    const Bytes file = ReadFile(std::filesystem::path(GYO_IMAGE_CONTRACT_DIR) / "bc7_srgb_8x8_4levels.ktx2");
    const auto loaded = Load(file);
    REQUIRE(loaded.has_value());
    CHECK(loaded->Format() == ImageFormat::Bc7);
    CHECK(loaded->GetColorSpace() == ColorSpace::Srgb);
    REQUIRE(loaded->LevelCount() == 4);
    CHECK(loaded->Level(0).size() == 64);
    for (std::uint32_t i = 0; i < 4; ++i) {
        const auto level = loaded->Level(i);
        for (std::size_t b = 0; b < level.size(); ++b) {
            CAPTURE(i);
            CAPTURE(b);
            CHECK(level[b] == 16 * i + b / 16);
        }
    }
    // The header, the data format descriptor, the level order and the padding WriteKtx2 writes are the script's.
    CHECK(Image::WriteKtx2(*loaded) == file);
}

TEST_CASE("Ktx2Loader reads a cube written by the contract script, and WriteKtx2 writes the same bytes") {
    // contract/rgba16f_cube_4x4_3levels.ktx2: make_ktx2_example.py, from the specification apart from WriteKtx2;
    // R16G16B16A16_SFLOAT, a cube of 4 by 4 faces, three levels, every half of face f of level i the value 16 * i + f.
    const Bytes file = ReadFile(std::filesystem::path(GYO_IMAGE_CONTRACT_DIR) / "rgba16f_cube_4x4_3levels.ktx2");
    const auto loaded = Load(file);
    REQUIRE(loaded.has_value());
    CHECK(loaded->Format() == ImageFormat::Rgba16Float);
    CHECK(loaded->Shape() == Image::ImageShape::Cube);
    REQUIRE(loaded->LevelCount() == 3);
    for (std::uint32_t i = 0; i < 3; ++i) {
        for (std::uint32_t f = 0; f < 6; ++f) {
            CAPTURE(i);
            CAPTURE(f);
            const auto face = loaded->Face(i, f);
            REQUIRE(face.size() == Image::LevelBytes(ImageFormat::Rgba16Float, 4u >> i, 4u >> i));
            // The half of 16 * i + f (a whole number below 2048, so exact): sign 0, its exponent and mantissa.
            const float value = static_cast<float>(16 * i + f);
            int exponent = 0;
            const float fraction = std::frexp(value, &exponent);
            const std::uint16_t half = value == 0.0F ? 0
                                                     : static_cast<std::uint16_t>(((exponent - 1 + 15) << 10) |
                                                                                  static_cast<int>((fraction * 2.0F - 1.0F) * 1024.0F));
            for (std::size_t b = 0; b < face.size(); b += 2) {
                CAPTURE(b);
                CHECK((face[b] | (face[b + 1] << 8)) == half);
            }
        }
    }
    CHECK(Image::WriteKtx2(*loaded) == file);
}
