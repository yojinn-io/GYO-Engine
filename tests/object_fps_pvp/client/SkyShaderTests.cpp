// The changing sky on a GPU (v8-product-pvp-black-hole-sky declaration, H7; label gpu, ctest object_fps_pvp.sky_shader):
// shaders/black_hole_sky.hlsl, processed as the game's content is, against the light skies-src/black_hole_sky.py
// computed with the same formulas (<sky>_<n>.hdr, what the scene is lit by). Without it a backend that draws the
// game's own shader wrong is first seen by a player.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/Skies.hpp"

#include "GPUDevice.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/asset/ReadWholeFile.hpp"
#include "engine/image/HdrDecode.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/MaterialLoader.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderLoader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace A = GYO::Engine::Asset;
namespace G = GYO::Plugins::SDLGPU;
namespace I = GYO::Engine::Image;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace present = object_fps_pvp::present;

namespace {

constexpr float kPi = 3.14159265F;
constexpr float kDegree = kPi / 180.0F;
// Each point is a texel of the computed light, the mean of 8 x 8 directions: drawn as a square of 8 x 8 pixels.
constexpr std::uint32_t kSide = 8;
constexpr std::uint32_t kColumns = 20;
// How bright a square is drawn, of the most the picture holds: its brightest directions still fit (the thin ring across a
// dark texel is 6 times as bright as the texel).
constexpr float kDrawnAt = 0.125F;
// The picture's eight bits end near light 6, so by the sun it is only as bright as white: what is above this is not
// compared. The rest there differs by up to 0.24 and elsewhere by 0.032, of the texel's light (computed on the CPU).
constexpr float kBright = 4.0F;
constexpr float kNearSun = 0.3F;
constexpr float kElsewhere = 0.05F;
// No darker than this counts as a texel's light: the disc is black.
constexpr float kDark = 0.02F;

std::vector<std::byte> Bytes(const std::string& path) {
    auto bytes = A::ReadWholeFile(path, std::size_t{64} * 1024U * 1024U);
    REQUIRE_MESSAGE(static_cast<bool>(bytes), path);
    return std::move(*bytes);
}

template <class Loader>
typename Loader::Output Loaded(const Loader& loader, const typename Loader::Settings& settings, const std::string& path) {
    const std::vector<std::byte> bytes = Bytes(path);
    A::LoadContext context(A::AssetId("test.sky"), path, bytes.size());
    auto loaded = loader.Load(bytes, settings, context);
    REQUIRE_MESSAGE(static_cast<bool>(loaded), path << ": " << (loaded ? std::string() : loaded.error().message));
    return std::move(*loaded);
}

struct Texel final {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
};

// The panorama's (black_hole_sky.hlsl): across and down from its top left corner, in texels.
M::Vec3 DirectionAt(const I::HdrPixels& of, const float x, const float y) {
    const float round = 2.0F * kPi * (x / static_cast<float>(of.width) - 0.5F);
    const float down = kPi * y / static_cast<float>(of.height);
    return {std::sin(down) * std::cos(round), std::cos(down), -std::sin(down) * std::sin(round)};
}

double NumberOf(const present::SkyLook& look, const std::string& name) {
    const auto found = std::find_if(look.numbers.begin(), look.numbers.end(), [&name](const present::SkyNumbers& n) { return n.name == name; });
    REQUIRE_MESSAGE(found != look.numbers.end(), name);
    return found->values.at(0);
}

// The sun, both sides of where the picture meets itself, and rings round the hole (its middle, disc, ring, beams and
// what it bends), but for the poles, where a texel is no square.
std::vector<Texel> PointsOf(const I::HdrPixels& light, const Texel sun, const float yaw, const float elevation) {
    std::vector<Texel> points{sun};
    for (const std::uint32_t y : {20U, 40U, 56U, 66U}) {
        points.push_back({0, y});
        points.push_back({light.width - 1, y});
    }
    const M::Vec3 hole{std::cos(elevation) * std::sin(yaw), std::sin(elevation), std::cos(elevation) * std::cos(yaw)};
    const M::Vec3 right{std::cos(yaw), 0.0F, -std::sin(yaw)};
    const M::Vec3 up = M::Cross(hole, right);
    for (const float away : {0.0F, 3.0F, 6.0F, 9.0F, 12.0F, 16.0F, 22.0F, 34.0F, 50.0F, 80.0F, 120.0F}) {
        for (const float round : {20.0F, 110.0F, 200.0F, 290.0F}) {
            const M::Vec3 d = hole * std::cos(away * kDegree) +
                              (up * std::cos(round * kDegree) + right * std::sin(round * kDegree)) * std::sin(away * kDegree);
            const float x = (0.5F + std::atan2(-d.z, d.x) / (2.0F * kPi)) * static_cast<float>(light.width);
            const float y = std::acos(std::clamp(d.y, -1.0F, 1.0F)) / kPi * static_cast<float>(light.height);
            const Texel at{static_cast<std::uint32_t>(x) % light.width, static_cast<std::uint32_t>(y)};
            if (at.y >= 8 && at.y < light.height - 8) points.push_back(at);
        }
    }
    return points;
}

// A pass whose viewport is one texel's directions, seen from the middle of the world.
R::Pass3D PassOf(const I::HdrPixels& light, const Texel at, const std::uint32_t place, const float exposure, R::ExtractedMaterial material) {
    R::Pass3D pass;
    pass.viewport = R::PixelRect{place % kColumns * kSide, place / kColumns * kSide, kSide, kSide};
    const float x = static_cast<float>(at.x);
    const float y = static_cast<float>(at.y);
    const M::Vec3 middle = DirectionAt(light, x + 0.5F, y + 0.5F);
    const M::Vec3 across = (DirectionAt(light, x + 1.0F, y + 0.5F) - DirectionAt(light, x, y + 0.5F)) * 0.5F;
    const M::Vec3 upward = (DirectionAt(light, x + 0.5F, y) - DirectionAt(light, x + 0.5F, y + 1.0F)) * 0.5F;
    // Clip x and y along the square's sides (row vectors); z is the shader's own.
    const M::Vec3 toX = across * (1.0F / M::Dot(across, across));
    const M::Vec3 toY = upward * (1.0F / M::Dot(upward, upward));
    pass.clipFromWorld.values = {toX.x, toY.x, 0.0F, 0.0F, toX.y, toY.y, 0.0F, 0.0F, toX.z, toY.z, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    for (const std::array<float, 2> corner : {std::array{-1.0F, -1.0F}, {1.0F, -1.0F}, {1.0F, 1.0F}, {-1.0F, 1.0F}}) {
        pass.vertices.push_back({middle + across * corner[0] + upward * corner[1], {0.0F, 0.0F, -1.0F}, {0.0F, 0.0F}});
    }
    pass.indices = {0, 1, 2, 0, 2, 3};
    pass.instances = {R::Instance3D{}};
    R::Draw3D draw;
    draw.indexCount = 6;
    draw.instanceCount = 1;
    draw.depthWrite = false;
    pass.draws = {draw};
    pass.materials = {std::move(material)};
    pass.lighting.exposure = exposure;
    return pass;
}

} // namespace

TEST_CASE("sky shader: every look of the changing sky is drawn as the light the scene gets from it was computed") {
    const std::string source = PVP_CONTENT_ROOT;
    const std::vector<std::byte> text = Bytes(source + "/skies/skies.json");
    std::string error;
    const auto skies = present::ParseSkySettings(std::string(reinterpret_cast<const char*>(text.data()), text.size()), error);
    REQUIRE_MESSAGE(skies, error);
    const auto sky = std::find_if(skies->skies.begin(), skies->skies.end(), [](const present::Sky& s) { return s.id == "kiriyu_black_hole"; });
    REQUIRE(sky != skies->skies.end());
    const R::Material3d file = Loaded(R::MaterialLoader{}, {}, source + "/skies/kiriyu_black_hole.material.json");
    const auto shader = std::make_shared<const R::ShaderData>(Loaded(R::ShaderLoader{}, {}, PVP_STAGED_CONTENT "/shaders/black_hole_sky.hlsl"));
    I::PngSettings linear;
    linear.colorSpace = I::ColorSpace::Linear;
    const I::ImageData picture = Loaded(I::PngLoader{}, linear, source + "/skies/kiriyu_black_hole_sky.png");

    auto device = G::GPUDevice::Create(nullptr, true);
    REQUIRE_MESSAGE(static_cast<bool>(device), (device ? std::string() : device.error().message));
    R::RenderTextures textures;
    R::RenderShaders shaders;
    R::ExtractedMaterial drawn;
    for (const R::ShaderVariantKey key : {R::VertexKey(), R::FragmentKey(R::ColourSpace::Encoded)}) R::SetShader(drawn, key, shaders.Loaded(shader, key));
    drawn.fromContent = true;
    drawn.textures = {textures.Create(R::TextureDesc{picture.Width(), picture.Height(), R::TextureFilter::Linear, R::TextureFormat::Rgba8Unorm},
                                      {picture.Pixels().begin(), picture.Pixels().end()})};

    struct Square final {
        std::size_t look = 0;
        Texel at;
        M::Vec3 want;
        float scale = 0.0F;
        bool nearSun = false;
    };
    std::vector<Square> squares;
    R::RenderCommands commands;
    const auto& own = std::get<std::vector<R::NamedParameter>>(file.parameters);
    const auto ownNumber = [&own](const std::string& name) {
        return static_cast<float>(std::find_if(own.begin(), own.end(), [&name](const R::NamedParameter& p) { return p.name == name; })->values.at(0));
    };
    Texel sun;
    for (std::size_t n = 0; n < sky->course.size(); ++n) {
        const present::SkyLook& look = sky->course[n];
        const auto light = I::DecodeHdr(Bytes(source + "/skies/kiriyu_black_hole_" + std::to_string(n + 1) + ".hdr"));
        REQUIRE(static_cast<bool>(light));
        if (n == 0) {
            const auto most = static_cast<std::uint32_t>(std::max_element(light->rgb.begin(), light->rgb.end()) - light->rgb.begin()) / 3U;
            sun = {most % light->width, most / light->width};
        }
        std::vector<R::NamedParameter> numbers = own;
        for (const present::SkyNumbers& number : look.numbers) numbers.push_back({number.name, number.values});
        R::MaterialReport report;
        drawn.parameters = R::PackParameters(numbers, shader->layout, report);
        // A name written wrong, or a number the shader takes that no one gives, would only show in the picture.
        CHECK_MESSAGE(report.parametersNotUsed == 0, "[pvp-course-shader-numbers] the shader has no such number: " << report.lastParameterNotUsed);
        for (const R::ShaderParameter& taken : shader->layout.parameters) {
            CHECK_MESSAGE(std::any_of(numbers.begin(), numbers.end(), [&taken](const R::NamedParameter& p) { return p.name == taken.name; }),
                          "[pvp-course-shader-numbers] look " << n + 1 << " gives no " << taken.name);
        }
        for (const Texel at : PointsOf(*light, sun, ownNumber("yaw") * kDegree, static_cast<float>(NumberOf(look, "elevation")) * kDegree)) {
            const float* rgb = light->rgb.data() + std::size_t{at.y * light->width + at.x} * 3;
            const float most = std::clamp(std::max({rgb[0], rgb[1], rgb[2]}), kDark, kBright);
            const float dx = static_cast<float>(at.x) - static_cast<float>(sun.x);
            const float dy = static_cast<float>(at.y) - static_cast<float>(sun.y);
            squares.push_back({n, at, {rgb[0], rgb[1], rgb[2]}, kDrawnAt / most, dx * dx + dy * dy < 50.0F});
            commands.passes.push_back(PassOf(*light, at, static_cast<std::uint32_t>(squares.size() - 1), squares.back().scale / ownNumber("brightness"), drawn));
        }
    }
    REQUIRE(squares.size() > sky->course.size() * 40);

    const R::TargetSize size{kColumns * kSide, (static_cast<std::uint32_t>(squares.size()) + kColumns - 1) / kColumns * kSide};
    G::FrameTally tally;
    R::RenderFrameReceipt receipt;
    const auto image = (*device)->Capture(textures.Pending(), {}, commands, shaders, size, tally, receipt);
    REQUIRE_MESSAGE(static_cast<bool>(image), (image ? std::string() : image.error().message));
    REQUIRE_MESSAGE(tally.skippedDraws == 0, "[pvp-course-shader-drawn] " << tally.lastRefusal);
    std::array<float, 2> furthest{};
    for (std::size_t i = 0; i < squares.size(); ++i) {
        const Square& square = squares[i];
        std::array<float, 3> sum{};
        for (std::uint32_t pixel = 0; pixel < kSide * kSide; ++pixel) {
            const std::size_t x = i % kColumns * kSide + pixel % kSide;
            const std::size_t y = i / kColumns * kSide + pixel / kSide;
            for (std::size_t c = 0; c < 3; ++c) sum[c] += M::DecodeSrgb(static_cast<float>(image->pixels[(y * size.width + x) * 4 + c]) / 255.0F);
        }
        const std::array<float, 3> want{square.want.x, square.want.y, square.want.z};
        for (std::size_t c = 0; c < 3; ++c) {
            const float got = std::min(sum[c] / static_cast<float>(kSide * kSide) / square.scale, kBright);
            const float off = std::abs(got - std::min(want[c], kBright)) * square.scale / kDrawnAt;
            furthest[square.nearSun ? 0 : 1] = std::max(furthest[square.nearSun ? 0 : 1], off);
            CHECK_MESSAGE(off <= (square.nearSun ? kNearSun : kElsewhere), "[pvp-course-shader] look " << square.look + 1 << ", texel (" << square.at.x
                              << ", " << square.at.y << "), channel " << c << ": " << got << ", computed " << want[c]);
        }
    }
    MESSAGE("furthest off, of the texel's light: near the sun " << furthest[0] << ", elsewhere " << furthest[1]);
}
