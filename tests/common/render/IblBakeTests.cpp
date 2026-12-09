// render.ibl's baking (C declaration 4.4 L5; Design Invariant RD-29; ctest ibl_bake.process): the recipe, the levels and
// their roughness, the panorama's axes, a uniform sky's maps, one bright point's spread, the cosine weighting, the
// refusals and the same bytes again. Skies made in memory (a Radiance HDR file written here for Bake). Tags "[ib-...]"
// are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "IblBake.hpp"
#include "engine/image/ImageData.hpp"

namespace I = GYO::Engine::Image;
namespace B = GYO::Engine::Render::Ibl;

namespace {

// A panorama of width 2h x h of light(direction) at each texel's centre, as the baker reads it (u = 0.5 + atan2(-z, x) /
// 2pi, v = acos(y) / pi).
template <class Light>
I::HdrPixels Panorama(const std::uint32_t height, Light&& light) {
    I::HdrPixels sky;
    sky.width = 2 * height;
    sky.height = height;
    constexpr double kPi = 3.14159265358979323846;
    for (std::uint32_t y = 0; y < sky.height; ++y) {
        for (std::uint32_t x = 0; x < sky.width; ++x) {
            const double phi = ((x + 0.5) / sky.width - 0.5) * 2.0 * kPi;
            const double theta = (y + 0.5) / sky.height * kPi;
            const double dx = std::sin(theta) * std::cos(phi);
            const double dz = -std::sin(theta) * std::sin(phi);
            const double dy = std::cos(theta);
            const std::array<float, 3> c = light(dx, dy, dz);
            sky.rgb.insert(sky.rgb.end(), c.begin(), c.end());
        }
    }
    return sky;
}

// A texel of a baked cube's level (red, green, blue).
std::array<float, 3> Texel(const I::ImageData& image, const std::uint32_t level, const std::uint32_t face, const std::uint32_t x, const std::uint32_t y) {
    const std::span<const std::uint8_t> bytes = image.Face(level, face);
    const std::uint32_t width = std::max(1U, image.Width() >> level);
    const std::size_t i = (static_cast<std::size_t>(y) * width + x) * 8;
    const auto half = [&](const std::size_t at) { return B::FromHalf(static_cast<std::uint16_t>(bytes[at] | (bytes[at + 1] << 8))); };
    return {half(i), half(i + 2), half(i + 4)};
}

// The largest and the mean red of a level.
std::pair<float, float> RedSpread(const I::ImageData& image, const std::uint32_t level) {
    const std::uint32_t width = std::max(1U, image.Width() >> level);
    float largest = 0.0F;
    double sum = 0.0;
    for (std::uint32_t face = 0; face < 6; ++face) {
        for (std::uint32_t y = 0; y < width; ++y) {
            for (std::uint32_t x = 0; x < width; ++x) {
                const float r = Texel(image, level, face, x, y)[0];
                largest = std::max(largest, r);
                sum += r;
            }
        }
    }
    return {largest, static_cast<float>(sum / (6.0 * width * width))};
}

// A flat (not run-length) Radiance HDR file of the panorama.
std::vector<std::byte> HdrFile(const I::HdrPixels& sky) {
    std::string text = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y " + std::to_string(sky.height) + " +X " + std::to_string(sky.width) + "\n";
    std::vector<std::byte> out(text.size());
    std::transform(text.begin(), text.end(), out.begin(), [](const char c) { return static_cast<std::byte>(c); });
    for (std::size_t t = 0; t < sky.rgb.size() / 3; ++t) {
        const float m = std::max({sky.rgb[t * 3], sky.rgb[t * 3 + 1], sky.rgb[t * 3 + 2]});
        if (m < 1e-32F) {
            out.insert(out.end(), 4, std::byte{0});
            continue;
        }
        int exponent = 0;
        const float scale = std::frexp(m, &exponent) * 256.0F / m;
        for (std::size_t c = 0; c < 3; ++c) out.push_back(static_cast<std::byte>(static_cast<std::uint8_t>(sky.rgb[t * 3 + c] * scale)));
        out.push_back(static_cast<std::byte>(static_cast<std::uint8_t>(exponent + 128)));
    }
    return out;
}

} // namespace

TEST_CASE("ibl_bake: a recipe names its sky and its map; its size if any; nothing else") {
    const auto recipe = B::ParseRecipe(R"({"source": "sky.hdr", "map": "specular", "size": 256})");
    REQUIRE(recipe.has_value());
    CHECK_MESSAGE((recipe->source == "sky.hdr" && recipe->map == B::IblMap::Specular && recipe->size == 256U), "[ib-recipe] its members");
    CHECK_MESSAGE((B::ParseRecipe(R"({"source": "sky.hdr", "map": "sky"})")->size == std::nullopt), "[ib-recipe-size] the size is optional");
    for (const char* bad : {R"({"source": "sky.hdr"})", R"({"map": "sky"})", R"({"source": "sky.hdr", "map": "glossy"})",
                            R"({"source": "sky.hdr", "map": "sky", "quality": 3})", R"([1])"}) {
        const auto refused = B::ParseRecipe(bad);
        CHECK_MESSAGE((!refused && refused.error().code == B::IblCode::BadRecipe), "[ib-recipe-bad] " << bad);
    }
}

TEST_CASE("ibl_bake: a specular map's levels are log2(size) + 1, level i of perceptual roughness i / (levels - 1); its samples Bevy's") {
    CHECK_MESSAGE((B::SpecularLevels(1024) == 11 && B::SpecularLevels(32) == 6 && B::SpecularLevels(1) == 1), "[ib-levels] generate.rs:400-403");
    CHECK_MESSAGE((B::LevelRoughness(0, 11) == 0.0F && B::LevelRoughness(10, 11) == 1.0F && std::fabs(B::LevelRoughness(5, 11) - 0.5F) < 1e-6F),
                  "[ib-roughness] generate.rs:616");
    CHECK_MESSAGE((B::LevelSamples(0.0F) == 32 && B::LevelSamples(0.5F) == 128 && B::LevelSamples(1.0F) == 512), "[ib-samples] generate.rs:617");
}

TEST_CASE("ibl_bake: half floats: exact values kept; rounded to nearest; past the largest the largest; not a number 0") {
    for (const float v : {0.0F, 1.0F, 0.5F, -2.0F, 65504.0F, 6.103515625e-05F, 5.9604644775390625e-08F}) {
        CHECK_MESSAGE(B::FromHalf(B::ToHalf(v)) == v, "[ib-half-exact] " << v);
    }
    CHECK_MESSAGE((B::ToHalf(1.0F) == 0x3C00 && B::ToHalf(1e9F) == 0x7BFF && B::ToHalf(std::nanf("")) == 0), "[ib-half-limits] 1, the largest, 0");
    CHECK_MESSAGE(std::fabs(B::FromHalf(B::ToHalf(0.3F)) - 0.3F) < 0.0002F, "[ib-half-round] within half a unit");
}

TEST_CASE("ibl_bake: the panorama's centre column faces +X, its top +Y, three quarters across -Z: each face's centre takes its axis") {
    // Red where x dominates (+x bright, -x dim), green for y, blue for z: each face's centre is its axis.
    const I::HdrPixels sky = Panorama(64, [](const double x, const double y, const double z) {
        return std::array<float, 3>{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
    });
    const auto cube = B::CubeOfSky(sky, 16U);
    REQUIRE(cube.has_value());
    const auto centre = [&](const std::uint32_t face, const std::uint32_t lane) {
        return (cube->rgb[cube->At(face, 7, 7) + lane] + cube->rgb[cube->At(face, 8, 8) + lane]) * 0.5F;
    };
    CHECK_MESSAGE((centre(0, 0) > 0.9F && centre(1, 0) < -0.9F), "[ib-axes-x] +X and -X");
    CHECK_MESSAGE((centre(2, 1) > 0.9F && centre(3, 1) < -0.9F), "[ib-axes-y] +Y (the top row) and -Y");
    CHECK_MESSAGE((centre(4, 2) > 0.9F && centre(5, 2) < -0.9F), "[ib-axes-z] +Z and -Z, not mirrored (GYO's left-handed world)");
}

TEST_CASE("ibl_bake: a sky of one colour: the sky, the diffuse map and every level of the specular map are that colour") {
    const I::HdrPixels sky = Panorama(32, [](double, double, double) { return std::array<float, 3>{0.25F, 0.5F, 2.0F}; });
    const auto cube = B::CubeOfSky(sky, std::nullopt);
    REQUIRE(cube.has_value());
    CHECK_MESSAGE(cube->size == 16, "[ib-default-size] the largest power of two at most the panorama's width / 4");
    const I::ImageData diffuse = B::DiffuseMap(*cube);
    const I::ImageData specular = B::SpecularMap(*cube);
    CHECK_MESSAGE((diffuse.Width() == B::kDiffuseSize && diffuse.LevelCount() == 1 && diffuse.Shape() == I::ImageShape::Cube &&
                   diffuse.Format() == I::ImageFormat::Rgba16Float),
                  "[ib-diffuse-shape] a 32 x 32 cube of half floats");
    CHECK_MESSAGE((specular.Width() == 16 && specular.LevelCount() == 5 && specular.Shape() == I::ImageShape::Cube), "[ib-specular-shape] log2(16) + 1 levels");
    const auto same = [](const std::array<float, 3> c) { return std::fabs(c[0] - 0.25F) < 0.002F && std::fabs(c[1] - 0.5F) < 0.002F && std::fabs(c[2] - 2.0F) < 0.004F; };
    bool uniform = true;
    for (std::uint32_t face = 0; face < 6; ++face) {
        uniform = uniform && same(Texel(diffuse, 0, face, 3, 17));
        for (std::uint32_t level = 0; level < specular.LevelCount(); ++level) uniform = uniform && same(Texel(specular, level, face, 0, 0));
    }
    CHECK_MESSAGE(uniform, "[ib-uniform] the analytic solution: the sky's colour everywhere");
    CHECK_MESSAGE(same(Texel(B::SkyMap(*cube), 0, 2, 5, 5)), "[ib-uniform-sky] the sky itself");
}

TEST_CASE("ibl_bake: one bright point: the mirror level keeps it, rougher levels spread it") {
    const I::HdrPixels sky = Panorama(64, [](const double x, double, double) {
        return std::array<float, 3>{x > 0.99 ? 1000.0F : 0.0F, 0.0F, 0.0F};
    });
    const auto cube = B::CubeOfSky(sky, 32U);
    REQUIRE(cube.has_value());
    const I::ImageData specular = B::SpecularMap(*cube);
    const auto [mirrorPeak, mirrorMean] = RedSpread(specular, 0);
    const auto [roughPeak, roughMean] = RedSpread(specular, 3);
    CHECK_MESSAGE(mirrorPeak > 100.0F * mirrorMean, "[ib-spot-kept] roughness 0: the point as it is");
    CHECK_MESSAGE((roughPeak < mirrorPeak * 0.5F && roughPeak / roughMean < mirrorPeak / mirrorMean), "[ib-spot-spread] rougher: lower and wider");
}

TEST_CASE("ibl_bake: the diffuse map weighs the sky by the cosine (Lambert): a sky of max(y, 0) gives 2/3 along +Y") {
    const I::HdrPixels sky = Panorama(64, [](double, const double y, double) {
        const auto v = static_cast<float>(std::max(y, 0.0));
        return std::array<float, 3>{v, v, v};
    });
    const auto cube = B::CubeOfSky(sky, 32U);
    REQUIRE(cube.has_value());
    const I::ImageData diffuse = B::DiffuseMap(*cube);
    // Up: the face +Y's centre. The mean of cos over the cosine-weighted hemisphere is 2/3 (a plain mean would be 1/2).
    const float up = (Texel(diffuse, 0, 2, 15, 15)[0] + Texel(diffuse, 0, 2, 16, 16)[0]) * 0.5F;
    CHECK_MESSAGE(std::fabs(up - 2.0F / 3.0F) < 0.03F, "[ib-lambert] " << up << ", not 2/3");
}

TEST_CASE("ibl_bake: a size not a power of two, a sky neither a panorama nor six faces, stacked faces at another size: refused, said why") {
    const I::HdrPixels sky = Panorama(16, [](double, double, double) { return std::array<float, 3>{1.0F, 1.0F, 1.0F}; });
    const auto notPower = B::CubeOfSky(sky, 12U);
    CHECK_MESSAGE((!notPower && notPower.error().code == B::IblCode::NotPowerOfTwo), "[ib-not-power-of-two]");
    I::HdrPixels square = sky;
    square.width = 16;
    square.rgb.resize(std::size_t{16} * 16 * 3);
    const auto notCube = B::CubeOfSky(square, std::nullopt);
    CHECK_MESSAGE((!notCube && notCube.error().code == B::IblCode::NotCube), "[ib-not-cube] 1 : 1");
    I::HdrPixels stacked;
    stacked.width = 4;
    stacked.height = 24;
    stacked.rgb.assign(std::size_t{4} * 24 * 3, 1.0F);
    CHECK_MESSAGE((B::CubeOfSky(stacked, std::nullopt)->size == 4), "[ib-stacked] six faces stacked, as they are");
    const auto resized = B::CubeOfSky(stacked, 8U);
    CHECK_MESSAGE((!resized && resized.error().code == B::IblCode::NotCube), "[ib-stacked-size] stacked faces at their own width only");
    stacked.width = 3;
    stacked.height = 18;
    stacked.rgb.resize(std::size_t{3} * 18 * 3);
    const auto stackedOdd = B::CubeOfSky(stacked, std::nullopt);
    CHECK_MESSAGE((!stackedOdd && stackedOdd.error().code == B::IblCode::NotPowerOfTwo), "[ib-stacked-power] faces of width 3");
    const auto bad = B::Bake(B::Recipe{"sky.hdr", B::IblMap::Sky, std::nullopt}, std::vector<std::byte>(8, std::byte{1}), "sky.hdr");
    CHECK_MESSAGE((!bad && bad.error().code == B::IblCode::BadSource), "[ib-bad-source] not an HDR file");
}

TEST_CASE("ibl_bake: a recipe baked from an HDR file twice gives the same bytes") {
    const I::HdrPixels sky = Panorama(32, [](const double x, const double y, const double z) {
        return std::array<float, 3>{static_cast<float>(1.0 + x), static_cast<float>(1.0 + y), static_cast<float>(1.0 + z)};
    });
    const std::vector<std::byte> file = HdrFile(sky);
    for (const B::IblMap map : {B::IblMap::Sky, B::IblMap::Diffuse, B::IblMap::Specular}) {
        const auto first = B::Bake(B::Recipe{"sky.hdr", map, std::nullopt}, file, "sky.hdr");
        const auto second = B::Bake(B::Recipe{"sky.hdr", map, std::nullopt}, file, "sky.hdr");
        REQUIRE((first.has_value() && second.has_value()));
        CHECK_MESSAGE(first->Width() == (map == B::IblMap::Diffuse ? B::kDiffuseSize : 16U), "[ib-bake-size] map " << static_cast<int>(map));
        CHECK_MESSAGE(std::ranges::equal(first->Bytes(), second->Bytes()), "[ib-deterministic] map " << static_cast<int>(map));
    }
}
