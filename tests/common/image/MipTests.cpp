#include "doctest/doctest.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "engine/image/ImageData.hpp"
#include "engine/image/Mips.hpp"

#include "AssertTestSupport.hpp"

// GenerateMips (image.zh-Hant.md section 7; Design Invariant IM-4): the levels
// and their sizes, the box filter with odd edges folded in, sRGB averaged as
// linear light, Linear as it is, normal maps made unit length again, the same
// bytes for the same image, and its Programmer Errors.

using namespace GYO::Engine;
using Image::ColorSpace;
using Image::ImageData;
using Image::ImageFormat;
using Image::MipOptions;

namespace {

using Pixels = std::vector<std::uint8_t>;

// width by height pixels of one colour.
Pixels Solid(const std::uint32_t width, const std::uint32_t height, const std::uint8_t r, const std::uint8_t g,
             const std::uint8_t b, const std::uint8_t a) {
    Pixels out;
    for (std::uint32_t i = 0; i < width * height; ++i) out.insert(out.end(), {r, g, b, a});
    return out;
}

std::uint8_t Channel(const ImageData& image, const std::uint32_t level, const std::uint32_t x, const std::uint32_t y,
                     const std::uint32_t c) {
    const std::uint32_t width = Image::LevelExtent(image.Width(), level);
    return image.Level(level)[(std::size_t{y} * width + x) * 4 + c];
}

} // namespace

TEST_CASE("GenerateMips: a full chain, each level half the last, level 0 as given") {
    for (const auto& [width, height] : {std::pair{16u, 8u}, std::pair{1u, 5u}, std::pair{7u, 3u}, std::pair{1u, 1u}}) {
        CAPTURE(width);
        CAPTURE(height);
        const Pixels base = Solid(width, height, 10, 20, 30, 40);
        const ImageData mipped = Image::GenerateMips(ImageData(width, height, ColorSpace::Srgb, base));
        CHECK(mipped.Format() == ImageFormat::Rgba8);
        CHECK(mipped.GetColorSpace() == ColorSpace::Srgb);
        REQUIRE(mipped.LevelCount() == Image::FullMipCount(width, height));
        CHECK(Pixels(mipped.Pixels().begin(), mipped.Pixels().end()) == base);
        // A solid image stays the same colour on every level.
        const std::uint32_t last = mipped.LevelCount() - 1;
        CHECK(mipped.Level(last).size() == 4);
        CHECK(Channel(mipped, last, 0, 0, 0) == 10);
        CHECK(Channel(mipped, last, 0, 0, 1) == 20);
        CHECK(Channel(mipped, last, 0, 0, 2) == 30);
        CHECK(Channel(mipped, last, 0, 0, 3) == 40);
    }
}

TEST_CASE("GenerateMips: sRGB colour is averaged as linear light, alpha as it is") {
    // 2 by 2: black and white in a checker, alpha 0 and 255.
    const Pixels base{0, 0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 0};
    const ImageData srgb = Image::GenerateMips(ImageData(2, 2, ColorSpace::Srgb, base));
    REQUIRE(srgb.LevelCount() == 2);
    // Linear 0.5 is sRGB 188, not the 128 of averaging the bytes (which darkens far textures).
    CHECK(Channel(srgb, 1, 0, 0, 0) == 188);
    CHECK(Channel(srgb, 1, 0, 0, 1) == 188);
    CHECK(Channel(srgb, 1, 0, 0, 2) == 188);
    CHECK(Channel(srgb, 1, 0, 0, 3) == 128);
    // A Linear image is averaged as it is.
    const ImageData linear = Image::GenerateMips(ImageData(2, 2, ColorSpace::Linear, base));
    CHECK(Channel(linear, 1, 0, 0, 0) == 128);
    CHECK(Channel(linear, 1, 0, 0, 3) == 128);
}

TEST_CASE("GenerateMips: an odd edge's last row or column is folded into the pixel before it") {
    // 3 by 1, Linear: red 0, 30, 90. Level 1 is 1 by 1 and covers all three.
    const Pixels base{0, 0, 0, 255, 30, 0, 0, 255, 90, 0, 0, 255};
    const ImageData mipped = Image::GenerateMips(ImageData(3, 1, ColorSpace::Linear, base));
    REQUIRE(mipped.LevelCount() == 2);
    CHECK(Channel(mipped, 1, 0, 0, 0) == 40);
    // 5 by 1: level 1 is 2 wide, its second pixel covers columns 2, 3 and 4; level 2 covers both.
    const Pixels five{0, 0, 0, 0, 20, 0, 0, 0, 60, 0, 0, 0, 90, 0, 0, 0, 150, 0, 0, 0};
    const ImageData longer = Image::GenerateMips(ImageData(5, 1, ColorSpace::Linear, five));
    REQUIRE(longer.LevelCount() == 3);
    CHECK(Channel(longer, 1, 0, 0, 0) == 10);
    CHECK(Channel(longer, 1, 1, 0, 0) == 100);
    CHECK(Channel(longer, 2, 0, 0, 0) == 55);
    // 1 by 3, the same down a column.
    const Pixels column{0, 0, 0, 255, 30, 0, 0, 255, 90, 0, 0, 255};
    const ImageData tall = Image::GenerateMips(ImageData(1, 3, ColorSpace::Linear, column));
    REQUIRE(tall.LevelCount() == 2);
    CHECK(Channel(tall, 1, 0, 0, 0) == 40);
}

TEST_CASE("GenerateMips: a normal map's averaged vectors are made unit length again") {
    // 2 by 2 normals tilted +x and -x by 45 degrees, and +y and -y: their average points straight up, of length
    // well below 1 before it is made unit length.
    const auto encode = [](const double v) { return static_cast<std::uint8_t>(std::lround((v + 1.0) * 127.5)); };
    const double s = std::sqrt(0.5);
    const Pixels base{encode(s), encode(0), encode(s),  255, encode(-s), encode(0), encode(s),  255,
                      encode(0), encode(s), encode(s),  255, encode(0),  encode(-s), encode(s), 255};
    const ImageData mipped = Image::GenerateMips(ImageData(2, 2, ColorSpace::Linear, base), MipOptions{.normalMap = true});
    REQUIRE(mipped.LevelCount() == 2);
    CHECK(std::abs(int{Channel(mipped, 1, 0, 0, 0)} - 128) <= 1);
    CHECK(std::abs(int{Channel(mipped, 1, 0, 0, 1)} - 128) <= 1);
    CHECK(Channel(mipped, 1, 0, 0, 2) == 255);
    CHECK(Channel(mipped, 1, 0, 0, 3) == 255);
    // Every pixel of every level is unit length within one step of a byte.
    const Pixels slope{encode(0.6), encode(0), encode(0.8), 255, encode(0), encode(0.6), encode(0.8), 128,
                       encode(-0.6), encode(0), encode(0.8), 0,  encode(0.28), encode(0.96), encode(0), 64};
    const ImageData tilted = Image::GenerateMips(ImageData(2, 2, ColorSpace::Linear, slope), MipOptions{.normalMap = true});
    const auto decode = [&](const std::uint32_t c) { return Channel(tilted, 1, 0, 0, c) / 127.5 - 1.0; };
    const double length = std::sqrt(decode(0) * decode(0) + decode(1) * decode(1) + decode(2) * decode(2));
    CHECK(std::abs(length - 1.0) <= 1.0 / 127.5);
    CHECK(Channel(tilted, 1, 0, 0, 3) == 112);
    // Without the option the same vectors are averaged as they are: shorter than unit length.
    const ImageData plain = Image::GenerateMips(ImageData(2, 2, ColorSpace::Linear, base));
    CHECK(Channel(plain, 1, 0, 0, 2) < 240);
}

TEST_CASE("GenerateMips: the same image gives the same bytes") {
    Pixels base(16 * 8 * 4);
    for (std::size_t i = 0; i < base.size(); ++i) base[i] = static_cast<std::uint8_t>((i * 37 + 11) % 256);
    const ImageData image(16, 8, ColorSpace::Srgb, base);
    CHECK(Image::GenerateMips(image) == Image::GenerateMips(image));
    const ImageData normals(16, 8, ColorSpace::Linear, base);
    CHECK(Image::GenerateMips(normals, MipOptions{.normalMap = true}) ==
          Image::GenerateMips(normals, MipOptions{.normalMap = true}));
}

TEST_CASE("GenerateMips: a block format, an image with levels, a normal map that is sRGB are Programmer Errors") {
    GYO::Test::ScopedAssertionHandler handler;
    CHECK_THROWS_AS((void)Image::GenerateMips(ImageData(4, 4, ColorSpace::Linear, ImageFormat::Bc7, 1, Pixels(16))),
                    Base::AssertionFailure);
    CHECK_THROWS_AS((void)Image::GenerateMips(ImageData(2, 1, ColorSpace::Srgb, ImageFormat::Rgba8, 2, Pixels(12))),
                    Base::AssertionFailure);
    CHECK_THROWS_AS((void)Image::GenerateMips(ImageData(1, 1, ColorSpace::Srgb, Pixels(4)), MipOptions{.normalMap = true}),
                    Base::AssertionFailure);
}
