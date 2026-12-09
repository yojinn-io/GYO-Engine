// render.ibl's baking (IblBake.hpp): Bevy's environment_filter.wesl and its helpers (bevy_pbr/src/render/utils.wesl,
// pbr_lighting.wesl, bevy_render/src/maths.wesl) on the CPU, texel by texel as its compute shaders run, the texels shared
// among threads (each written by one, so the bytes do not depend on how many).
#include "IblBake.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <numbers>
#include <thread>
#include <utility>

#include "engine/json/Document.hpp"

namespace GYO::Engine::Render::Ibl {
namespace {

constexpr float kPi = std::numbers::pi_v<float>;

struct V3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};
V3 operator+(const V3 a, const V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(const V3 a, const V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(const V3 a, const float s) { return {a.x * s, a.y * s, a.z * s}; }
V3 operator-(const V3 a) { return {-a.x, -a.y, -a.z}; }
float Dot(const V3 a, const V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float Length(const V3 a) { return std::sqrt(Dot(a, a)); }
V3 Normalize(const V3 a) { return a * (1.0F / Length(a)); }
V3 Reflect(const V3 i, const V3 n) { return i - n * (2.0F * Dot(n, i)); }

IblFailure Failure(const IblCode code, std::string message) { return IblFailure::Make(code, std::move(message)); }

bool IsPowerOfTwo(const std::uint32_t v) { return v != 0 && (v & (v - 1)) == 0; }

// Runs work(i) for i in [0, count) on the machine's threads.
template <class Work>
void ParallelFor(const std::size_t count, Work&& work) {
    const unsigned threads = std::max(1U, std::thread::hardware_concurrency());
    std::atomic<std::size_t> next{0};
    const auto run = [&] {
        for (std::size_t i = next++; i < count; i = next++) work(i);
    };
    std::vector<std::thread> pool;
    for (unsigned t = 1; t < threads; ++t) pool.emplace_back(run);
    run();
    for (std::thread& t : pool) t.join();
}

// utils.wesl:130-151: the direction through uv (0..1, top-left first) of a face.
V3 CubeDirection(const float u, const float v, const std::uint32_t face) {
    const float uc = 2.0F * u - 1.0F;
    const float vc = 2.0F * v - 1.0F;
    V3 dir;
    switch (face) {
    case 0: dir = {1.0F, -vc, -uc}; break;
    case 1: dir = {-1.0F, -vc, uc}; break;
    case 2: dir = {uc, 1.0F, vc}; break;
    case 3: dir = {uc, -1.0F, -vc}; break;
    case 4: dir = {uc, -vc, 1.0F}; break;
    default: dir = {-uc, -vc, -1.0F}; break;
    }
    return Normalize(dir);
}

// utils.wesl:153-189: the face and uv (0..1) a direction goes through.
struct CubeUv {
    std::uint32_t face;
    float u;
    float v;
};
CubeUv CubeUvOf(const V3 dir) {
    const float ax = std::fabs(dir.x);
    const float ay = std::fabs(dir.y);
    const float az = std::fabs(dir.z);
    std::uint32_t face = 0;
    float u = 0.0F;
    float v = 0.0F;
    if (ax >= ay && ax >= az) {
        face = dir.x > 0.0F ? 0 : 1;
        u = (dir.x > 0.0F ? -dir.z : dir.z) / ax;
        v = -dir.y / ax;
    } else if (ay >= ax && ay >= az) {
        face = dir.y > 0.0F ? 2 : 3;
        u = dir.x / ay;
        v = (dir.y > 0.0F ? dir.z : -dir.z) / ay;
    } else {
        face = dir.z > 0.0F ? 4 : 5;
        u = (dir.z > 0.0F ? dir.x : -dir.x) / az;
        v = -dir.y / az;
    }
    return {face, u * 0.5F + 0.5F, v * 0.5F + 0.5F};
}

// A cube and its levels (each 2 x 2 texels of the one above averaged), sampled as a GPU samples a cube with a linear
// filter between texels and levels (within a face: its edges clamped).
class CubeLevels final {
public:
    explicit CubeLevels(const CubeLight& top) {
        levels_.push_back(top);
        while (levels_.back().size > 1) {
            const CubeLight& above = levels_.back();
            CubeLight below;
            below.size = above.size / 2;
            below.rgb.assign(std::size_t{6} * below.size * below.size * 3, 0.0F);
            for (std::uint32_t face = 0; face < 6; ++face) {
                for (std::uint32_t y = 0; y < below.size; ++y) {
                    for (std::uint32_t x = 0; x < below.size; ++x) {
                        for (std::uint32_t c = 0; c < 3; ++c) {
                            const float sum = above.rgb[above.At(face, 2 * x, 2 * y) + c] + above.rgb[above.At(face, 2 * x + 1, 2 * y) + c] +
                                              above.rgb[above.At(face, 2 * x, 2 * y + 1) + c] + above.rgb[above.At(face, 2 * x + 1, 2 * y + 1) + c];
                            below.rgb[below.At(face, x, y) + c] = sum * 0.25F;
                        }
                    }
                }
            }
            levels_.push_back(std::move(below));
        }
    }
    [[nodiscard]] std::uint32_t Size() const noexcept { return levels_.front().size; }
    [[nodiscard]] V3 Sample(const V3 dir, const float lod) const {
        const float clamped = std::clamp(lod, 0.0F, static_cast<float>(levels_.size() - 1));
        const auto low = static_cast<std::size_t>(clamped);
        const std::size_t high = std::min(low + 1, levels_.size() - 1);
        const float t = clamped - static_cast<float>(low);
        const CubeUv at = CubeUvOf(dir);
        const V3 a = Bilinear(levels_[low], at);
        if (t == 0.0F || high == low) return a;
        return a * (1.0F - t) + Bilinear(levels_[high], at) * t;
    }

private:
    static V3 Bilinear(const CubeLight& level, const CubeUv at) {
        const float last = static_cast<float>(level.size - 1);
        const float fx = std::clamp(at.u * static_cast<float>(level.size) - 0.5F, 0.0F, last);
        const float fy = std::clamp(at.v * static_cast<float>(level.size) - 0.5F, 0.0F, last);
        const auto x0 = static_cast<std::uint32_t>(fx);
        const auto y0 = static_cast<std::uint32_t>(fy);
        const std::uint32_t x1 = std::min(x0 + 1, level.size - 1);
        const std::uint32_t y1 = std::min(y0 + 1, level.size - 1);
        const float tx = fx - static_cast<float>(x0);
        const float ty = fy - static_cast<float>(y0);
        const auto texel = [&](const std::uint32_t x, const std::uint32_t y) {
            const std::size_t i = level.At(at.face, x, y);
            return V3{level.rgb[i], level.rgb[i + 1], level.rgb[i + 2]};
        };
        const V3 top = texel(x0, y0) * (1.0F - tx) + texel(x1, y0) * tx;
        const V3 bottom = texel(x0, y1) * (1.0F - tx) + texel(x1, y1) * tx;
        return top * (1.0F - ty) + bottom * ty;
    }
    std::vector<CubeLight> levels_;
};

// utils.wesl:13-30 (PCG): the next random value of state, and one in [0, 1].
float RandomFloat(std::uint32_t& state) {
    state = state * 747796405U + 2891336453U;
    const std::uint32_t word = ((state >> ((state >> 28U) + 4U)) ^ state) * 277803737U;
    return static_cast<float>((word >> 22U) ^ word) * std::bit_cast<float>(0x2f800004U);
}

// utils.wesl:49-53.
std::array<float, 2> Hammersley(const std::uint32_t i, const std::uint32_t n) {
    std::uint32_t bits = i;
    bits = (bits << 16U) | (bits >> 16U);
    bits = ((bits & 0x55555555U) << 1U) | ((bits & 0xAAAAAAAAU) >> 1U);
    bits = ((bits & 0x33333333U) << 2U) | ((bits & 0xCCCCCCCCU) >> 2U);
    bits = ((bits & 0x0F0F0F0FU) << 4U) | ((bits & 0xF0F0F0F0U) >> 4U);
    bits = ((bits & 0x00FF00FFU) << 8U) | ((bits & 0xFF00FF00U) >> 8U);
    return {static_cast<float>(i) / static_cast<float>(n), static_cast<float>(bits) * 2.3283064365386963e-10F};
}

// utils.wesl:69-77.
V3 CosineHemisphere(const V3 normal, std::uint32_t& state) {
    const float cosTheta = 1.0F - 2.0F * RandomFloat(state);
    const float phi = 2.0F * kPi * RandomFloat(state);
    const float sinTheta = std::sqrt(std::max(1.0F - cosTheta * cosTheta, 0.0F));
    const V3 direction = normal + V3{sinTheta * std::cos(phi), sinTheta * std::sin(phi), cosTheta};
    const float lengthSquared = Dot(direction, direction);
    if (lengthSquared < 1e-8F) return normal;
    return direction * (1.0F / std::sqrt(lengthSquared));
}

// maths.wesl:84-91: a basis whose z is zBasis (its columns x, y, z).
std::array<V3, 3> Orthonormalize(const V3 zBasis) {
    const float sign = std::copysign(1.0F, zBasis.z);
    const float a = -1.0F / (sign + zBasis.z);
    const float b = zBasis.x * zBasis.y * a;
    return {V3{1.0F + sign * zBasis.x * zBasis.x * a, sign * b, -sign * zBasis.x}, V3{b, sign + zBasis.y * zBasis.y * a, -zBasis.y}, zBasis};
}

// pbr_lighting.wesl:145-151.
float DGgx(const float roughness, const float NdotH) {
    const float oneMinusNdotHSquared = 1.0F - NdotH * NdotH;
    const float a = NdotH * roughness;
    const float k = roughness / (oneMinusNdotHSquared + a * a);
    return k * k * (1.0F / kPi);
}

// pbr_lighting.wesl:232-283 (bounded VNDF sampling, Listing 1).
V3 SampleVisibleGgx(const std::array<float, 2> xi, const float roughness, const V3 normal, const V3 view) {
    const float alpha = roughness;
    const float wiN = Dot(view, normal);
    const V3 wiZ = -normal * wiN;
    const V3 wiXy = view + wiZ;
    const V3 wiStd = -Normalize(wiXy * alpha + wiZ);
    const float wiStdZ = Dot(wiStd, normal);
    const float s = 1.0F + Length(wiXy);
    const float a = std::clamp(alpha, 0.0F, 1.0F);
    const float a2 = a * a;
    const float s2 = s * s;
    const float k = (1.0F - a2) * s2 / (s2 + a2 * wiN * wiN);
    const float b = wiN > 0.0F ? k * wiStdZ : wiStdZ;
    const float z = 1.0F - xi[1] * (1.0F + b);
    const float sinTheta = std::sqrt(std::max(0.0F, 1.0F - z * z));
    const float phi = 2.0F * kPi * xi[0] - kPi;
    const std::array<V3, 3> tbn = Orthonormalize(normal);
    const V3 c = tbn[0] * (sinTheta * std::cos(phi)) + tbn[1] * (sinTheta * std::sin(phi)) + tbn[2] * z;
    const V3 wmStd = c + wiStd;
    const V3 wmStdZ = normal * Dot(normal, wmStd);
    const V3 wmStdXy = wmStdZ - wmStd;
    const V3 H = Normalize(wmStdXy * alpha + wmStdZ);
    return Reflect(-view, H);
}

// pbr_lighting.wesl:286-291.
float GSmith(const float NdotV, const float NdotL, const float roughness) {
    const float k = roughness / 2.0F;
    return (NdotL / (NdotL * (1.0F - k) + k)) * (NdotV / (NdotV * (1.0F - k) + k));
}

// pbr_lighting.wesl:211-229 (Listing 2) with the view along the normal, as the radiance map's is, in the normal's frame
// (i = (0, 0, 1)): Bevy passes its world-space view (environment_filter.wesl:117), which the listing takes in the frame.
float GgxVndfPdf(const float NdotH, const float roughness) {
    const float a2 = roughness * roughness;
    const float k = (1.0F - a2) / (1.0F + a2);
    return DGgx(roughness, NdotH) / (2.0F * (k + 1.0F));
}

// pbr_lighting.wesl:545-551.
float RoughnessOf(const float perceptual) {
    const float clamped = std::clamp(perceptual, 0.089F, 1.0F);
    return clamped * clamped;
}

// Rgba16Float cube bytes of levels (each a CubeLight), alpha 1.
Image::ImageData CubeImage(const std::vector<CubeLight>& levels) {
    std::vector<std::uint8_t> bytes;
    for (const CubeLight& level : levels) {
        for (std::size_t t = 0; t < level.rgb.size() / 3; ++t) {
            const std::array<std::uint16_t, 4> texel{ToHalf(level.rgb[t * 3]), ToHalf(level.rgb[t * 3 + 1]), ToHalf(level.rgb[t * 3 + 2]), ToHalf(1.0F)};
            for (const std::uint16_t half : texel) {
                bytes.push_back(static_cast<std::uint8_t>(half & 0xFFU));
                bytes.push_back(static_cast<std::uint8_t>(half >> 8U));
            }
        }
    }
    const std::uint32_t size = levels.front().size;
    return Image::ImageData(size, size, Image::ColorSpace::Linear, Image::ImageFormat::Rgba16Float, static_cast<std::uint32_t>(levels.size()),
                            std::move(bytes), Image::ImageShape::Cube);
}

CubeLight EmptyCube(const std::uint32_t size) {
    CubeLight cube;
    cube.size = size;
    cube.rgb.assign(std::size_t{6} * size * size * 3, 0.0F);
    return cube;
}

void Store(CubeLight& cube, const std::uint32_t face, const std::uint32_t x, const std::uint32_t y, const V3 light) {
    const std::size_t i = cube.At(face, x, y);
    cube.rgb[i] = light.x;
    cube.rgb[i + 1] = light.y;
    cube.rgb[i + 2] = light.z;
}

// Each texel of a cube of size by texel(face, x, y), rows of faces shared among threads.
template <class Texel>
CubeLight Fill(const std::uint32_t size, Texel&& texel) {
    CubeLight cube = EmptyCube(size);
    ParallelFor(std::size_t{6} * size, [&](const std::size_t row) {
        const auto face = static_cast<std::uint32_t>(row / size);
        const auto y = static_cast<std::uint32_t>(row % size);
        for (std::uint32_t x = 0; x < size; ++x) Store(cube, face, x, y, texel(face, x, y));
    });
    return cube;
}

V3 TexelDirection(const std::uint32_t size, const std::uint32_t face, const std::uint32_t x, const std::uint32_t y) {
    const float inverse = 1.0F / static_cast<float>(size);
    return CubeDirection((static_cast<float>(x) + 0.5F) * inverse, (static_cast<float>(y) + 0.5F) * inverse, face);
}

} // namespace

std::uint32_t SpecularLevels(const std::uint32_t size) noexcept { return static_cast<std::uint32_t>(std::bit_width(size)); }

float LevelRoughness(const std::uint32_t level, const std::uint32_t levels) noexcept {
    return levels > 1 ? static_cast<float>(level) / static_cast<float>(levels - 1) : 0.0F;
}

std::uint32_t LevelSamples(const float roughness) noexcept { return 32U * (1U << static_cast<std::uint32_t>(roughness * 4.0F)); }

std::uint16_t ToHalf(const float value) noexcept {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const auto sign = static_cast<std::uint16_t>((bits >> 16U) & 0x8000U);
    const std::uint32_t magnitude = bits & 0x7FFFFFFFU;
    if (magnitude > 0x7F800000U) return 0;                                       // not a number
    if (magnitude >= 0x477FE000U) return static_cast<std::uint16_t>(sign | 0x7BFFU);  // 65504 and past: the largest
    if (magnitude < 0x38800000U) {
        // Below the smallest normal half (2^-14): a multiple of 2^-24, rounded to nearest even.
        const float scaled = std::fabs(value) * 16777216.0F;
        return static_cast<std::uint16_t>(sign | static_cast<std::uint16_t>(std::nearbyint(scaled)));
    }
    // Rounded to nearest even at the half's 10 bits, then rebiased (127 - 15 = 112).
    const std::uint32_t rounded = magnitude + 0x0FFFU + ((magnitude >> 13U) & 1U);
    return static_cast<std::uint16_t>(sign | ((rounded - (112U << 23U)) >> 13U));
}

float FromHalf(const std::uint16_t half) noexcept {
    const std::uint32_t sign = (static_cast<std::uint32_t>(half) & 0x8000U) << 16U;
    const std::uint32_t exponent = (half >> 10U) & 0x1FU;
    const std::uint32_t mantissa = half & 0x3FFU;
    if (exponent == 0) {
        const float subnormal = static_cast<float>(mantissa) * (1.0F / 16777216.0F);
        return sign != 0 ? -subnormal : subnormal;
    }
    const std::uint32_t bits = exponent == 31 ? (sign | 0x7F800000U | (mantissa << 13U)) : (sign | ((exponent + 112U) << 23U) | (mantissa << 13U));
    return std::bit_cast<float>(bits);
}

Base::Result<Recipe, IblFailure> ParseRecipe(const std::string_view json) {
    const auto document = Json::Parse(json);
    if (!document) return Base::Err(Failure(IblCode::BadRecipe, "not JSON: " + document.error().message));
    const auto object = document->Root().AsObject();
    if (!object) return Base::Err(Failure(IblCode::BadRecipe, "not an object"));
    Recipe recipe;
    bool hasMap = false;
    for (const Json::Member member : *object) {
        if (member.key == "source") {
            const auto value = member.value.AsString();
            if (!value || value->empty()) return Base::Err(Failure(IblCode::BadRecipe, "source is not a path"));
            recipe.source = std::string(*value);
        } else if (member.key == "map") {
            const auto value = member.value.AsString();
            if (value && *value == "sky") {
                recipe.map = IblMap::Sky;
            } else if (value && *value == "diffuse") {
                recipe.map = IblMap::Diffuse;
            } else if (value && *value == "specular") {
                recipe.map = IblMap::Specular;
            } else {
                return Base::Err(Failure(IblCode::BadRecipe, "map is not \"sky\", \"diffuse\" or \"specular\""));
            }
            hasMap = true;
        } else if (member.key == "size") {
            const auto value = member.value.AsUint64();
            if (!value || *value == 0 || *value > 16384) return Base::Err(Failure(IblCode::BadRecipe, "size is not a width from 1 to 16384"));
            recipe.size = static_cast<std::uint32_t>(*value);
        } else {
            return Base::Err(Failure(IblCode::BadRecipe, "unknown member \"" + std::string(member.key) + "\""));
        }
    }
    if (recipe.source.empty() || !hasMap) return Base::Err(Failure(IblCode::BadRecipe, "a recipe names its source and its map"));
    return recipe;
}

Base::Result<CubeLight, IblFailure> CubeOfSky(const Image::HdrPixels& sky, const std::optional<std::uint32_t> size) {
    if (size && !IsPowerOfTwo(*size)) return Base::Err(Failure(IblCode::NotPowerOfTwo, "size " + std::to_string(*size) + " is not a power of two"));
    if (sky.height != 0 && sky.height == 6 * sky.width) {
        // Six faces stacked: as they are.
        if (!IsPowerOfTwo(sky.width)) return Base::Err(Failure(IblCode::NotPowerOfTwo, "stacked faces of width " + std::to_string(sky.width)));
        if (size && *size != sky.width) return Base::Err(Failure(IblCode::NotCube, "stacked faces are baked at their own width"));
        CubeLight cube;
        cube.size = sky.width;
        cube.rgb = sky.rgb;
        return cube;
    }
    if (sky.width == 0 || sky.width != 2 * sky.height) {
        return Base::Err(Failure(IblCode::NotCube, "the sky is " + std::to_string(sky.width) + " x " + std::to_string(sky.height) +
                                                       ": neither a panorama (2 : 1) nor six faces stacked (1 : 6)"));
    }
    const std::uint32_t faces = size ? *size : std::bit_floor(std::max(1U, sky.width / 4));
    // Each face texel the panorama's light over it: n x n taps, n its texels across a face texel (at least 1, at most 4).
    const std::uint32_t taps = std::clamp((sky.width + 4 * faces - 1) / (4 * faces), 1U, 4U);
    const auto panorama = [&](const V3 dir) {
        const float u = 0.5F + std::atan2(-dir.z, dir.x) / (2.0F * kPi);
        const float v = std::acos(std::clamp(dir.y, -1.0F, 1.0F)) / kPi;
        const float fx = u * static_cast<float>(sky.width) - 0.5F;
        const float fy = std::clamp(v * static_cast<float>(sky.height) - 0.5F, 0.0F, static_cast<float>(sky.height - 1));
        const float floorX = std::floor(fx);
        const auto wrap = [&](const float x) {
            const auto w = static_cast<std::int64_t>(sky.width);
            return static_cast<std::uint32_t>(((static_cast<std::int64_t>(x) % w) + w) % w);
        };
        const std::uint32_t x0 = wrap(floorX);
        const std::uint32_t x1 = wrap(floorX + 1.0F);
        const auto y0 = static_cast<std::uint32_t>(fy);
        const std::uint32_t y1 = std::min(y0 + 1, sky.height - 1);
        const float tx = fx - floorX;
        const float ty = fy - static_cast<float>(y0);
        const auto texel = [&](const std::uint32_t x, const std::uint32_t y) {
            const std::size_t i = (static_cast<std::size_t>(y) * sky.width + x) * 3;
            return V3{sky.rgb[i], sky.rgb[i + 1], sky.rgb[i + 2]};
        };
        const V3 top = texel(x0, y0) * (1.0F - tx) + texel(x1, y0) * tx;
        const V3 bottom = texel(x0, y1) * (1.0F - tx) + texel(x1, y1) * tx;
        return top * (1.0F - ty) + bottom * ty;
    };
    const float inverse = 1.0F / static_cast<float>(faces);
    return Fill(faces, [&](const std::uint32_t face, const std::uint32_t x, const std::uint32_t y) {
        V3 sum;
        for (std::uint32_t j = 0; j < taps; ++j) {
            for (std::uint32_t i = 0; i < taps; ++i) {
                const float u = (static_cast<float>(x) + (static_cast<float>(i) + 0.5F) / static_cast<float>(taps)) * inverse;
                const float v = (static_cast<float>(y) + (static_cast<float>(j) + 0.5F) / static_cast<float>(taps)) * inverse;
                sum = sum + panorama(CubeDirection(u, v, face));
            }
        }
        return sum * (1.0F / static_cast<float>(taps * taps));
    });
}

Image::ImageData SkyMap(const CubeLight& cube) { return CubeImage({cube}); }

Image::ImageData DiffuseMap(const CubeLight& cube) {
    const CubeLevels sky(cube);
    const CubeLight irradiance = Fill(kDiffuseSize, [&](const std::uint32_t face, const std::uint32_t x, const std::uint32_t y) {
        const V3 normal = TexelDirection(kDiffuseSize, face, x, y);
        V3 sum;
        for (std::uint32_t i = 0; i < kDiffuseSamples; ++i) {
            // environment_filter.wesl:169-172: four primes, a seed per texel and sample.
            std::uint32_t state = (x * 2131358057U) ^ (y * 3416869721U) ^ (face * 1199786941U) ^ (i * 566200673U);
            sum = sum + sky.Sample(CosineHemisphere(normal, state), 0.0F);
        }
        return sum * (1.0F / static_cast<float>(kDiffuseSamples));
    });
    return CubeImage({irradiance});
}

Image::ImageData SpecularMap(const CubeLight& cube) {
    const CubeLevels sky(cube);
    const std::uint32_t levels = SpecularLevels(cube.size);
    const float sourceWidth = static_cast<float>(cube.size);
    // The solid angle of a texel of the sky (environment_filter.wesl:47).
    const float texelAngle = 4.0F * kPi / (6.0F * sourceWidth * sourceWidth);
    std::vector<CubeLight> out;
    for (std::uint32_t level = 0; level < levels; ++level) {
        const std::uint32_t size = cube.size >> level;
        const float perceptual = LevelRoughness(level, levels);
        const float roughness = RoughnessOf(perceptual);
        const std::uint32_t samples = LevelSamples(perceptual);
        out.push_back(Fill(size, [&](const std::uint32_t face, const std::uint32_t x, const std::uint32_t y) {
            const V3 normal = TexelDirection(size, face, x, y);
            // A mirror: the sky as it is (environment_filter.wesl:89-94).
            if (roughness < 0.01F) return sky.Sample(normal, 0.0F);
            // environment_filter.wesl:34-39: the random rotation of the pixel (no blue noise).
            std::uint32_t state = (x * 3966231743U) ^ (y * 3928936651U);
            const float noiseX = RandomFloat(state);
            const float noiseY = RandomFloat(state);
            V3 radiance;
            float total = 0.0F;
            for (std::uint32_t i = 0; i < samples; ++i) {
                std::array<float, 2> xi = Hammersley(i, samples);
                xi[0] = xi[0] + noiseX - std::floor(xi[0] + noiseX);
                xi[1] = xi[1] + noiseY - std::floor(xi[1] + noiseY);
                const V3 light = SampleVisibleGgx(xi, roughness, normal, normal);
                const float NdotL = Dot(normal, light);
                if (NdotL <= 0.0F) continue;
                const float NdotH = Dot(normal, Normalize(normal + light));
                const float G = GSmith(1.0F, NdotL, roughness);
                const float pdf = GgxVndfPdf(NdotH, roughness);
                // Filtered importance sampling: the level whose texel is as large as the sample's solid angle.
                const float lod = 0.5F * std::log2((1.0F / (static_cast<float>(samples) * pdf)) / texelAngle);
                radiance = radiance + sky.Sample(light, std::max(0.0F, lod)) * (NdotL * G);
                total += NdotL * G;
            }
            return total > 0.0F ? radiance * (1.0F / total) : radiance;
        }));
    }
    return CubeImage(out);
}

Base::Result<Image::ImageData, IblFailure> Bake(const Recipe& recipe, const std::span<const std::byte> sky, const std::string_view source) {
    const auto pixels = Image::DecodeHdr(sky);
    if (!pixels) return Base::Err(Failure(IblCode::BadSource, std::string(source) + ": " + pixels.error().message));
    auto cube = CubeOfSky(*pixels, recipe.size);
    if (!cube) return Base::Err(Failure(cube.error().code, std::string(source) + ": " + cube.error().message));
    switch (recipe.map) {
    case IblMap::Sky: return SkyMap(*cube);
    case IblMap::Diffuse: return DiffuseMap(*cube);
    case IblMap::Specular: return SpecularMap(*cube);
    }
    return SkyMap(*cube);
}

} // namespace GYO::Engine::Render::Ibl
