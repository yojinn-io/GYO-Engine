#pragma once

// render's environment-light processor, render.ibl (C declaration 4.3 point 6; Q-C3-1 A; Design Invariant RD-29): from
// one HDR sky, the three cubes a camera's Skybox and EnvironmentMapLight take, as KTX 2.0 images of half floats
// (image's Rgba16Float cubes). The filtering is Bevy's environment_filter.wesl moved to the CPU (its
// GeneratedEnvironmentMapLight runs it on the GPU every frame, bevy_pbr/src/light_probe/generate.rs).
//
// A catalog entry is a recipe (type "image", format "ibl"), a JSON object naming the sky and the map it makes:
//
//   {"source": "sky.hdr", "map": "sky" | "diffuse" | "specular", "size": 512}
//
// Asset processing processes one source once (its settings the same for every id that names it, asset.zh-Hant.md
// section 10, rule 3), so one sky's three maps are three recipes, the sky their dependency.
//
// The sky is an equirectangular panorama (width twice its height) or six square faces stacked top to bottom (+X, -X,
// +Y, -Y, +Z, -Z, height six times width). size is the faces' width (a power of two; by default the largest one that is
// at most a panorama's width / 4, or the stacked faces' own width, which it must then be).
//   - sky: the cube itself, one level;
//   - diffuse: Lambert's irradiance, 32 x 32, one level, 1024 cosine-weighted samples a texel (generate.rs:649-656,
//     environment_filter.wesl:150-184);
//   - specular: GGX's radiance, log2(size) + 1 levels, level i of perceptual roughness i / (levels - 1), each texel by
//     bounded-VNDF importance sampling of the sky's own levels (generate.rs:400-403, 610-625; environment_filter.wesl:54-148).
//
// The panorama's coordinates of a direction (GYO's world is left-handed; a cube's space is the world's, C declaration
// 4.3 point 5): u = 0.5 + atan2(-z, x) / 2pi, v = acos(y) / pi. Its centre column faces +X, its top row +Y, and turning
// right from +X (towards -Z in a left-handed world) moves right on it, so it is not seen mirrored (Bevy's u = 0.5 +
// atan2(z, x) / 2pi, bevy_image/src/equirectangular.rs:63-70, is the same picture for its right-handed world).
//
// The same recipe and sky give the same bytes.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/image/HdrDecode.hpp"
#include "engine/image/ImageData.hpp"

namespace GYO::Engine::Render::Ibl {

enum class IblCode : std::uint8_t {
    // The recipe is not the JSON object above.
    BadRecipe = 1,
    // The sky is not a Radiance HDR file.
    BadSource = 2,
    // The faces' width is not a power of two.
    NotPowerOfTwo = 3,
    // The sky is neither a panorama (2 : 1) nor six faces stacked (1 : 6), or stacked faces asked for at another size.
    NotCube = 4,
};

[[nodiscard]] constexpr std::string_view ToString(const IblCode code) noexcept {
    switch (code) {
    case IblCode::BadRecipe: return "BadRecipe";
    case IblCode::BadSource: return "BadSource";
    case IblCode::NotPowerOfTwo: return "NotPowerOfTwo";
    case IblCode::NotCube: return "NotCube";
    }
    return "Unknown";
}

using IblFailure = Base::Error<IblCode>;

enum class IblMap : std::uint8_t { Sky = 1, Diffuse, Specular };

struct Recipe final {
    // The sky's path, relative to the recipe's directory.
    std::string source;
    IblMap map = IblMap::Sky;
    std::optional<std::uint32_t> size;
};

[[nodiscard]] Base::Result<Recipe, IblFailure> ParseRecipe(std::string_view json);

// A cube of linear light: size x size texels a face, red, green, blue, faces in the cube's order, rows top first.
struct CubeLight final {
    std::uint32_t size = 0;
    std::vector<float> rgb;
    [[nodiscard]] std::size_t At(std::uint32_t face, std::uint32_t x, std::uint32_t y) const noexcept {
        return ((static_cast<std::size_t>(face) * size + y) * size + x) * 3;
    }
};

// The sky as a cube of faces size (nullopt: the default above).
[[nodiscard]] Base::Result<CubeLight, IblFailure> CubeOfSky(const Image::HdrPixels& sky, std::optional<std::uint32_t> size);

// The three maps, Rgba16Float cubes (alpha 1).
inline constexpr std::uint32_t kDiffuseSize = 32;
inline constexpr std::uint32_t kDiffuseSamples = 1024;
[[nodiscard]] Image::ImageData SkyMap(const CubeLight& cube);
[[nodiscard]] Image::ImageData DiffuseMap(const CubeLight& cube);
[[nodiscard]] Image::ImageData SpecularMap(const CubeLight& cube);

// A recipe made of a sky's bytes: the map it asks for (source names the sky in messages).
[[nodiscard]] Base::Result<Image::ImageData, IblFailure> Bake(const Recipe& recipe, std::span<const std::byte> sky, std::string_view source);

// The levels of a specular map of faces size (generate.rs:400-403) and the perceptual roughness of its level
// (generate.rs:616), and the samples its texels take (generate.rs:617).
[[nodiscard]] std::uint32_t SpecularLevels(std::uint32_t size) noexcept;
[[nodiscard]] float LevelRoughness(std::uint32_t level, std::uint32_t levels) noexcept;
[[nodiscard]] std::uint32_t LevelSamples(float roughness) noexcept;

// A half float of value (round to nearest even; past the largest half, the largest; not a number, 0).
[[nodiscard]] std::uint16_t ToHalf(float value) noexcept;
[[nodiscard]] float FromHalf(std::uint16_t half) noexcept;

} // namespace GYO::Engine::Render::Ibl
