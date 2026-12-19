#include "doctest/doctest.h"

#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/image/ImageData.hpp"

#include "AssertTestSupport.hpp"

// ImageData's formats and mip levels (image.zh-Hant.md section 2; Design
// Invariant IM-2): the size of each level by format, level 0 first, Pixels()
// as level 0, the one-level Rgba8 constructor, and the Programmer Errors.

using namespace GYO::Engine;
using Image::ColorSpace;
using Image::ImageData;
using Image::ImageFormat;

namespace {

std::vector<std::uint8_t> Counting(const std::size_t size) {
    std::vector<std::uint8_t> bytes(size);
    for (std::size_t i = 0; i < size; ++i) bytes[i] = static_cast<std::uint8_t>(i % 251);
    return bytes;
}

} // namespace

TEST_CASE("ImageData: a level's extent, the full mip count and a level's bytes by format") {
    CHECK(Image::LevelExtent(16, 0) == 16);
    CHECK(Image::LevelExtent(16, 4) == 1);
    CHECK(Image::LevelExtent(16, 9) == 1);
    CHECK(Image::LevelExtent(5, 1) == 2);
    CHECK(Image::LevelExtent(5, 2) == 1);
    CHECK(Image::FullMipCount(1, 1) == 1);
    CHECK(Image::FullMipCount(16, 8) == 5);
    CHECK(Image::FullMipCount(1, 7) == 3);
    CHECK(Image::FullMipCount(1024, 1024) == 11);
    CHECK(Image::LevelBytes(ImageFormat::Rgba8, 3, 2) == 24);
    // Block formats count whole 4 by 4 blocks of 16 bytes, a partial block as a whole one.
    CHECK(Image::LevelBytes(ImageFormat::Bc7, 16, 8) == 4 * 2 * 16);
    CHECK(Image::LevelBytes(ImageFormat::Bc7, 2, 1) == 16);
    CHECK(Image::LevelBytes(ImageFormat::Bc5, 5, 9) == 2 * 3 * 16);
    // A half float's pixel is four halves.
    CHECK(Image::LevelBytes(ImageFormat::Rgba16Float, 3, 2) == 48);
}

TEST_CASE("ImageData: a cube's level is its six faces in order; Face() is one of them") {
    // Rgba16Float, 2 by 2 faces, two levels: 32 bytes a face at level 0, 8 at level 1.
    const std::vector<std::uint8_t> bytes = Counting((32 + 8) * 6);
    const ImageData cube(2, 2, ColorSpace::Linear, ImageFormat::Rgba16Float, 2, bytes, Image::ImageShape::Cube);
    CHECK(cube.Shape() == Image::ImageShape::Cube);
    CHECK(cube.Faces() == 6);
    CHECK(cube.RowPitch() == 16);
    REQUIRE(cube.Level(0).size() == 32 * 6);
    REQUIRE(cube.Level(1).size() == 8 * 6);
    CHECK(cube.Level(1).data() == cube.Bytes().data() + 32 * 6);
    CHECK(cube.Pixels().size() == 32 * 6);
    for (std::uint32_t face = 0; face < 6; ++face) {
        CAPTURE(face);
        REQUIRE(cube.Face(0, face).size() == 32);
        CHECK(cube.Face(0, face).data() == cube.Bytes().data() + 32 * face);
        REQUIRE(cube.Face(1, face).size() == 8);
        CHECK(cube.Face(1, face).data() == cube.Bytes().data() + 32 * 6 + 8 * face);
    }
    // A plane has one face: Face(level, 0) is the level.
    const ImageData plane(2, 2, ColorSpace::Srgb, Counting(16));
    CHECK(plane.Shape() == Image::ImageShape::Plane);
    CHECK(plane.Faces() == 1);
    CHECK(plane.Face(0, 0).data() == plane.Level(0).data());
    CHECK(plane.Face(0, 0).size() == 16);
}

TEST_CASE("ImageData: a cube that is not square or of other bytes, Rgba16Float that is not Linear, a face past the "
          "last are Programmer Errors") {
    GYO::Test::ScopedAssertionHandler handler;
    CHECK_THROWS_AS(ImageData(4, 2, ColorSpace::Linear, ImageFormat::Rgba8, 1, Counting(32 * 6), Image::ImageShape::Cube),
                    Base::AssertionFailure);
    // One face's bytes for a cube.
    CHECK_THROWS_AS(ImageData(2, 2, ColorSpace::Linear, ImageFormat::Rgba8, 1, Counting(16), Image::ImageShape::Cube),
                    Base::AssertionFailure);
    CHECK_THROWS_AS(ImageData(2, 2, ColorSpace::Srgb, ImageFormat::Rgba16Float, 1, Counting(32)), Base::AssertionFailure);
    // Rgba16Float of any size (no blocks).
    CHECK(ImageData(3, 5, ColorSpace::Linear, ImageFormat::Rgba16Float, 1, Counting(120)).RowPitch() == 24);
    const ImageData plane(2, 2, ColorSpace::Srgb, Counting(16));
    CHECK_THROWS_AS((void)plane.Face(0, 1), Base::AssertionFailure);
}

TEST_CASE("ImageData: levels follow each other, level 0 first; Pixels() is level 0") {
    SUBCASE("Rgba8, 4 by 2, three levels") {
        const std::vector<std::uint8_t> bytes = Counting(32 + 8 + 4);
        const ImageData image(4, 2, ColorSpace::Srgb, ImageFormat::Rgba8, 3, bytes);
        CHECK(image.Format() == ImageFormat::Rgba8);
        CHECK(image.LevelCount() == 3);
        CHECK(image.RowPitch() == 16);
        REQUIRE(image.Level(0).size() == 32);
        REQUIRE(image.Level(1).size() == 8);
        REQUIRE(image.Level(2).size() == 4);
        CHECK(image.Level(1)[0] == bytes[32]);
        CHECK(image.Level(2)[3] == bytes[43]);
        CHECK(image.Pixels().size() == 32);
        CHECK(image.Pixels().data() == image.Level(0).data());
        CHECK(image.Bytes().size() == bytes.size());
    }
    SUBCASE("Bc7, 8 by 8, four levels: 4 blocks, then one block each") {
        const ImageData image(8, 8, ColorSpace::Linear, ImageFormat::Bc7, 4, Counting(64 + 16 + 16 + 16));
        CHECK(image.RowPitch() == 32);
        CHECK(image.Level(0).size() == 64);
        CHECK(image.Level(3).size() == 16);
        CHECK(image.Pixels().size() == 64);
    }
    SUBCASE("Bc5, 4 by 12, one level") {
        const ImageData image(4, 12, ColorSpace::Linear, ImageFormat::Bc5, 1, Counting(48));
        CHECK(image.Format() == ImageFormat::Bc5);
        CHECK(image.Pixels().size() == 48);
    }
    SUBCASE("the one-level constructor is Rgba8 with one level") {
        const ImageData image(2, 1, ColorSpace::Srgb, Counting(8));
        CHECK(image.Format() == ImageFormat::Rgba8);
        CHECK(image.LevelCount() == 1);
        CHECK(image == ImageData(2, 1, ColorSpace::Srgb, ImageFormat::Rgba8, 1, Counting(8)));
    }
}

TEST_CASE("ImageData: levels that do not add up, too many levels, a level past the last, Bc5 that is not Linear are "
          "Programmer Errors") {
    GYO::Test::ScopedAssertionHandler handler;
    // Rgba8 4 by 2 with two levels is 32 + 8 bytes.
    CHECK_THROWS_AS(ImageData(4, 2, ColorSpace::Srgb, ImageFormat::Rgba8, 2, Counting(32)), Base::AssertionFailure);
    CHECK_THROWS_AS(ImageData(4, 2, ColorSpace::Srgb, ImageFormat::Rgba8, 2, Counting(41)), Base::AssertionFailure);
    // A level counted as Rgba8 is the wrong size for Bc7.
    CHECK_THROWS_AS(ImageData(4, 4, ColorSpace::Srgb, ImageFormat::Bc7, 1, Counting(64)), Base::AssertionFailure);
    CHECK_THROWS_AS(ImageData(4, 2, ColorSpace::Srgb, ImageFormat::Rgba8, 4, Counting(48)), Base::AssertionFailure);
    CHECK_THROWS_AS(ImageData(4, 2, ColorSpace::Srgb, ImageFormat::Rgba8, 0, Counting(0)), Base::AssertionFailure);
    CHECK_THROWS_AS(ImageData(4, 4, ColorSpace::Srgb, ImageFormat::Bc5, 1, Counting(16)), Base::AssertionFailure);
    CHECK_THROWS_AS(ImageData(0, 4, ColorSpace::Linear, ImageFormat::Bc7, 1, Counting(0)), Base::AssertionFailure);
    const ImageData image(4, 4, ColorSpace::Linear, ImageFormat::Bc7, 1, Counting(16));
    CHECK_THROWS_AS((void)image.Level(1), Base::AssertionFailure);
}

TEST_CASE("ImageData: a block format whose level 0 is not whole blocks is a Programmer Error") {
    GYO::Test::ScopedAssertionHandler handler;
    // 6 by 8 is 2 by 2 blocks (64 bytes): the size adds up, the last column of blocks is part blocks.
    CHECK_THROWS_AS(ImageData(6, 8, ColorSpace::Linear, ImageFormat::Bc7, 1, Counting(64)), Base::AssertionFailure);
    CHECK_THROWS_AS(ImageData(8, 6, ColorSpace::Linear, ImageFormat::Bc5, 1, Counting(64)), Base::AssertionFailure);
    // Its smaller levels are under 4 pixels: only level 0 is whole blocks.
    CHECK(ImageData(4, 4, ColorSpace::Linear, ImageFormat::Bc7, 3, Counting(48)).LevelCount() == 3);
    // Rgba8 of any size.
    CHECK(ImageData(6, 8, ColorSpace::Srgb, ImageFormat::Rgba8, 1, Counting(192)).Width() == 6);
}

TEST_CASE("ImageData: an empty image's level 0 is empty, as its Pixels()") {
    const ImageData empty;
    CHECK(empty.Level(0).empty());
    CHECK(empty.Pixels().empty());
}

TEST_CASE("ImageData: half floats (Rgba16Float's lanes): exact values kept; rounded to nearest; past the largest the largest; not a number 0") {
    for (const float v : {0.0F, 1.0F, 0.5F, -2.0F, 65504.0F, 6.103515625e-05F, 5.9604644775390625e-08F}) {
        CHECK_MESSAGE(Image::FromHalf(Image::ToHalf(v)) == v, "[ib-half-exact] " << v);
    }
    CHECK_MESSAGE((Image::ToHalf(1.0F) == 0x3C00 && Image::ToHalf(1e9F) == 0x7BFF && Image::ToHalf(std::nanf("")) == 0), "[ib-half-limits] 1, the largest, 0");
    CHECK_MESSAGE(std::fabs(Image::FromHalf(Image::ToHalf(0.3F)) - 0.3F) < 0.0002F, "[ib-half-round] within half a unit");
}

TEST_CASE("ImageData: a plane six times as high as wide is a cube's faces stacked; nothing else") {
    CHECK_MESSAGE((Image::IsStackedCube(4, 24) && Image::IsStackedCube(1, 6)), "[im-stacked] six square faces of its width");
    CHECK_MESSAGE((!Image::IsStackedCube(4, 4) && !Image::IsStackedCube(0, 0) && !Image::IsStackedCube(4, 23)), "[im-stacked-not] any other");
}
