// cvtt.texture's processing (docs/architecture/target/v2/cvtt.zh-Hant.md section 2, judgment F1-T5): the format and
// levels by the settings, keeping, the whole-block rule, the same bytes for the same input, the BC7 quality on a
// gradient, and the unit registering image's Ktx2Loader in a Product.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "TextureProcess.hpp"
#include "adapters/cvtt/CvttEncode.hpp"
#include "engine/asset/AssetStore.hpp"
#include "engine/image/Ktx2Loader.hpp"
#include "engine/image/Mips.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/orchestration/Product.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"

// In the Plugin's namespace: a Plugin's tests live in its directory (naming rule N17).
namespace GYO::Plugins::Cvtt {
namespace {

namespace Image = Engine::Image;
using Bytes = std::vector<std::byte>;

void PutByte(Bytes& out, const unsigned value) { out.push_back(static_cast<std::byte>(value & 0xFFu)); }
void Put32(Bytes& out, const std::uint32_t value) {
    for (const int shift : {24, 16, 8, 0}) PutByte(out, value >> shift);
}

std::uint32_t Crc32(const Bytes& bytes, const std::size_t from) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = from; i < bytes.size(); ++i) {
        crc ^= std::to_integer<std::uint32_t>(bytes[i]);
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

void Chunk(Bytes& png, const std::string_view type, const Bytes& body) {
    Bytes chunk;
    Put32(chunk, static_cast<std::uint32_t>(body.size()));
    for (const char c : type) PutByte(chunk, static_cast<unsigned char>(c));
    chunk.insert(chunk.end(), body.begin(), body.end());
    Put32(chunk, Crc32(chunk, 4));
    png.insert(png.end(), chunk.begin(), chunk.end());
}

// An 8-bit RGBA PNG of these pixels (filter 0, stored deflate blocks of at most 65535 bytes).
Bytes Png(const std::uint32_t width, const std::uint32_t height, const std::vector<std::uint8_t>& rgba) {
    Bytes raw;
    for (std::uint32_t y = 0; y < height; ++y) {
        PutByte(raw, 0);
        for (std::uint32_t i = 0; i < width * 4; ++i) PutByte(raw, rgba[std::size_t{y} * width * 4 + i]);
    }
    Bytes zlib{std::byte{0x78}, std::byte{0x01}};
    std::size_t at = 0;
    do {
        const std::size_t length = std::min<std::size_t>(raw.size() - at, 65535);
        PutByte(zlib, at + length == raw.size() ? 1 : 0);
        PutByte(zlib, static_cast<unsigned>(length));
        PutByte(zlib, static_cast<unsigned>(length >> 8));
        PutByte(zlib, static_cast<unsigned>(~length));
        PutByte(zlib, static_cast<unsigned>(~length >> 8));
        zlib.insert(zlib.end(), raw.begin() + static_cast<std::ptrdiff_t>(at), raw.begin() + static_cast<std::ptrdiff_t>(at + length));
        at += length;
    } while (at < raw.size());
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (const std::byte value : raw) {
        a = (a + std::to_integer<std::uint32_t>(value)) % 65521u;
        b = (b + a) % 65521u;
    }
    Put32(zlib, (b << 16) | a);
    Bytes png;
    for (const unsigned value : {0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au}) PutByte(png, value);
    Bytes ihdr;
    Put32(ihdr, width);
    Put32(ihdr, height);
    for (const unsigned value : {8u, 6u, 0u, 0u, 0u}) PutByte(ihdr, value);
    Chunk(png, "IHDR", ihdr);
    Chunk(png, "IDAT", zlib);
    Chunk(png, "IEND", {});
    return png;
}

// A smooth gradient, pixel (x, y) = (4x, 4y, 255 - 2(x + y), 255) on 64 by 64.
std::vector<std::uint8_t> Gradient(const std::uint32_t size) {
    std::vector<std::uint8_t> rgba;
    for (std::uint32_t y = 0; y < size; ++y) {
        for (std::uint32_t x = 0; x < size; ++x) {
            rgba.insert(rgba.end(), {static_cast<std::uint8_t>(4 * x), static_cast<std::uint8_t>(4 * y),
                                     static_cast<std::uint8_t>(255 - 2 * (x + y)), 255});
        }
    }
    return rgba;
}

Image::ImageData Processed(const Bytes& png, const std::string_view settings) {
    auto result = ProcessTexture(png, settings, "textures/test.png");
    REQUIRE_MESSAGE(result.has_value(), (result ? std::string() : Engine::Base::Describe(result.error())));
    REQUIRE(std::holds_alternative<Image::ImageData>(*result));
    return std::get<Image::ImageData>(std::move(*result));
}

// A loader of another type for the same (type, format): refused while Ktx2Loader holds the pair.
struct AnotherKtx2Loader final {
    using Output = Image::ImageData;
    using Settings = Image::Ktx2Settings;
    using Code = Image::Ktx2LoaderCode;
    static constexpr std::string_view kTypeName = Image::Ktx2Loader::kTypeName;
    static constexpr auto kFormats = Image::Ktx2Loader::kFormats;
    static constexpr std::size_t kDefaultMaxBytes = Image::Ktx2Loader::kDefaultMaxBytes;
    [[nodiscard]] auto ParseSettings(const std::optional<std::string_view> json) const { return Image::Ktx2Loader{}.ParseSettings(json); }
    [[nodiscard]] auto Load(const std::span<const std::byte> bytes, const Settings& settings, Engine::Asset::LoadContext& context) const {
        return Image::Ktx2Loader{}.Load(bytes, settings, context);
    }
};

} // namespace

TEST_CASE("cvtt.texture: the format, colour space and levels follow the settings") {
    const Bytes png = Png(16, 8, Gradient(16));
    struct Case final {
        std::string_view settings;
        Image::ImageFormat format;
        Image::ColorSpace space;
        std::uint32_t levels;
    };
    for (const Case c : {Case{R"({"compress":true,"mipmaps":true})", Image::ImageFormat::Bc7, Image::ColorSpace::Srgb, 5},
                         Case{R"({"compress":true})", Image::ImageFormat::Bc7, Image::ColorSpace::Srgb, 1},
                         Case{R"({"compress":true,"colorSpace":"linear","mipmaps":true})", Image::ImageFormat::Bc7,
                              Image::ColorSpace::Linear, 5},
                         Case{R"({"compress":true,"colorSpace":"linear","normalMap":true,"mipmaps":true})", Image::ImageFormat::Bc5,
                              Image::ColorSpace::Linear, 5},
                         Case{R"({"mipmaps":true})", Image::ImageFormat::Rgba8, Image::ColorSpace::Srgb, 5}}) {
        CAPTURE(c.settings);
        const Image::ImageData image = Processed(png, c.settings);
        CHECK(image.Format() == c.format);
        CHECK(image.GetColorSpace() == c.space);
        CHECK(image.LevelCount() == c.levels);
        CHECK(image.Width() == 16);
        CHECK(image.Height() == 8);
        // What the tool writes reads back as the same image.
        const Bytes ktx2 = Image::WriteKtx2(image);
        Engine::Asset::LoadContext context(Engine::Asset::AssetId("test.image"), "textures/test.png", ktx2.size());
        const auto read = Image::Ktx2Loader{}.Load(ktx2, {}, context);
        REQUIRE(read.has_value());
        CHECK(*read == image);
    }
    // mipmaps alone is PngLoader's chain.
    const Image::PngLoader loader;
    Engine::Asset::LoadContext context(Engine::Asset::AssetId("test.image"), "textures/test.png", png.size());
    const auto loaded = loader.Load(png, Image::PngSettings{.mipmaps = true}, context);
    REQUIRE(loaded.has_value());
    CHECK(Processed(png, R"({"mipmaps":true})") == *loaded);
}

TEST_CASE("cvtt.texture: neither compress nor mipmaps keeps the source") {
    const Bytes png = Png(16, 8, Gradient(16));
    for (const std::optional<std::string_view> settings :
         {std::optional<std::string_view>{}, std::optional<std::string_view>{"{}"},
          std::optional<std::string_view>{R"({"colorSpace":"linear"})"},
          std::optional<std::string_view>{R"({"compress":false,"mipmaps":false})"}}) {
        auto result = ProcessTexture(png, settings, "textures/ui.png");
        REQUIRE(result.has_value());
        CHECK(std::holds_alternative<Kept>(*result));
    }
    // Kept without reading the source: a file that is not a PNG is the runtime loader's to refuse.
    const Bytes broken{std::byte{1}, std::byte{2}};
    const auto kept = ProcessTexture(broken, "{}", "textures/ui.png");
    REQUIRE(kept.has_value());
    CHECK(std::holds_alternative<Kept>(*kept));
}

TEST_CASE("cvtt.texture: refuses bad settings, a bad source, and a compressed level 0 that is not whole blocks") {
    const Bytes png = Png(16, 8, Gradient(16));
    const auto expect = [](const Bytes& bytes, const std::string_view settings, const TextureProcessCode code) {
        const auto result = ProcessTexture(bytes, settings, "textures/test.png");
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error().code == code);
        return result.error().detail;
    };
    expect(png, R"({"compress":true,"normalMap":true})", TextureProcessCode::BadSettings);
    expect(png, R"({"compress":true,"quality":9})", TextureProcessCode::BadSettings);
    expect(Bytes{std::byte{1}}, R"({"compress":true})", TextureProcessCode::BadSource);
    const std::string detail = expect(Png(6, 8, std::vector<std::uint8_t>(6 * 8 * 4, 9)), R"({"compress":true})",
                                      TextureProcessCode::NotWholeBlocks);
    CHECK(detail.find("6x8") != std::string::npos);
    expect(Png(8, 2, std::vector<std::uint8_t>(8 * 2 * 4, 9)), R"({"compress":true,"mipmaps":true})", TextureProcessCode::NotWholeBlocks);
    // Without compress the size is free.
    CHECK(Processed(Png(6, 3, std::vector<std::uint8_t>(6 * 3 * 4, 9)), R"({"mipmaps":true})").LevelCount() == 3);
}

TEST_CASE("cvtt.texture: the same source and settings give the same bytes") {
    const Bytes png = Png(32, 32, Gradient(32));
    for (const std::string_view settings :
         {std::string_view{R"({"compress":true,"mipmaps":true})"},
          std::string_view{R"({"compress":true,"colorSpace":"linear","normalMap":true,"mipmaps":true})"}}) {
        CAPTURE(settings);
        CHECK(Image::WriteKtx2(Processed(png, settings)) == Image::WriteKtx2(Processed(png, settings)));
    }
}

TEST_CASE("cvtt.texture: BC7 decodes back close to the source (a floor on the encoder's quality)") {
    const std::vector<std::uint8_t> source = Gradient(64);
    const Image::ImageData image = Processed(Png(64, 64, source), R"({"compress":true})");
    const std::vector<std::uint8_t> decoded = Detail::DecodeBc7(image.Level(0), 64, 64);
    REQUIRE(decoded.size() == source.size());
    double total = 0.0;
    for (std::size_t i = 0; i < source.size(); ++i) total += std::abs(int{decoded[i]} - int{source[i]});
    const double mean = total / static_cast<double>(source.size());
    CAPTURE(mean);
    CHECK(mean <= 2.0);
}

TEST_CASE("cvtt: a Product carrying it reads ktx2 images (its unit registers Ktx2Loader)") {
    Engine::Orchestration::ProductDescription description;
    description.name = "cvtt_test";
    Engine::Orchestration::WorldDescription world;
    world.name = "main";
    world.units = {"world_asset"};
    description.worlds.push_back(std::move(world));
    auto product = Engine::Orchestration::Product::Build(std::move(description), Engine::Orchestration::MakeRegisteredUnits());
    REQUIRE_MESSAGE(product.has_value(), (product ? std::string() : product.error().detail));
    const auto* registry = std::as_const((*product)->Buffer()).Find<Engine::Asset::AssetLoaderRegistry>();
    REQUIRE(registry != nullptr);
    // Registering it again changes nothing; another loader for ("image", "ktx2") is refused: Ktx2Loader holds it.
    CHECK(registry->Register<Image::Ktx2Loader>().has_value());
    const auto other = registry->Register<AnotherKtx2Loader>();
    REQUIRE_FALSE(other.has_value());
    CHECK(other.error().code == Engine::Asset::LoaderRegistrationFailureCode::FormatTaken);
}

} // namespace GYO::Plugins::Cvtt
