// sdl_gpu.fog and sdl_gpu.bloom (render-pipeline D declaration 1.4, D1-4 and D1-5): what the backend draws for the
// distance fog and the bloom, each pixel against the tests' CPU references (tests/common/render/FogReference.hpp,
// BloomReference.hpp) on the GPU the run has (Metal locally, Lavapipe on CI's Linux).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Bloom.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/StandardMaterial.hpp"

#include "BloomReference.hpp"
#include "ColorGradingReference.hpp"
#include "FogReference.hpp"
#include "GPUDevice.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace F = GYO::Test::Fog;
namespace B = GYO::Test::Bloom;

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::Color8 kBlack{0, 0, 0, 255};
// The tolerance against the references, in bytes (D declaration 1.4).
constexpr int kTolerance = 2;

G::GPUDevice& Device() {
    static std::unique_ptr<G::GPUDevice> device = [] {
        auto made = G::GPUDevice::Create(nullptr, true);  // SDL's validation on
        REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : std::string(G::ToString(made.error().code)) + ": " + made.error().message));
        return std::move(*made);
    }();
    return *device;
}

struct Picture {
    G::CapturedImage image;
    G::FrameTally tally;
    [[nodiscard]] R::Color8 At(const std::uint32_t x, const std::uint32_t row) const {
        const std::size_t i = (static_cast<std::size_t>(row) * image.size.width + x) * 4;
        return R::Color8{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
    }
};

bool Close(const R::Color8 a, const R::Color8 b, const int tolerance = kTolerance) {
    const auto off = [&](const std::uint8_t x, const std::uint8_t y) { return std::abs(static_cast<int>(x) - static_cast<int>(y)) > tolerance; };
    return !off(a.r, b.r) && !off(a.g, b.g) && !off(a.b, b.b) && !off(a.a, b.a);
}

// Every pixel of [x0, x1) x [row0, row1) within the tolerance of expected(x, row).
template <class Expected>
bool Matches(const Picture& p, const std::uint32_t x0, const std::uint32_t row0, const std::uint32_t x1, const std::uint32_t row1,
             Expected expected) {
    for (std::uint32_t row = row0; row < row1; ++row) {
        for (std::uint32_t x = x0; x < x1; ++x) {
            const R::Color8 got = p.At(x, row);
            const R::Color8 want = expected(x, row);
            if (!Close(got, want)) {
                MESSAGE("pixel (" << x << ", " << row << ") is " << int(got.r) << "," << int(got.g) << "," << int(got.b) << "," << int(got.a)
                                  << ", not " << int(want.r) << "," << int(want.g) << "," << int(want.b) << "," << int(want.a));
                return false;
            }
        }
    }
    return true;
}

// One case's textures on the shared device, let go at its end.
struct PostCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    R::TextureId Target(const R::RenderTargetDesc& desc) { return live.emplace_back(textures.CreateTarget(desc)); }
    R::TextureId HdrPicture() { return Target(R::RenderTargetDesc{kSize, R::RenderTargetFormat::Rgba16Float, R::TextureFilter::Linear}); }
    Picture Frame(const R::RenderCommands& commands, const R::TargetSize size = kSize) {
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), size, picture.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
        picture.image = std::move(*captured);
        textures.EndFrame(commands, receipt);
        return picture;
    }
    ~PostCase() {
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

R::Pass2D Clear(const std::optional<R::TextureId> target) {
    R::Pass2D pass;
    pass.target = target;
    pass.clear = kBlack;
    return pass;
}

// A 3D pass on target seen through world x 0..8, y 0..8 (orthographic), its camera at camera, no curve.
R::Pass3D Scene(const std::optional<R::TextureId> target, const M::Vec3 camera) {
    R::Pass3D pass;
    pass.target = target;
    pass.clipFromWorld = M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F}));
    pass.lighting.cameraPosition = camera;
    pass.lighting.tonemapping = GYO_TONEMAP_NONE;
    return pass;
}

// The whole view's rectangle at depth 0.5 facing -Z, one white instance (of flags).
void Quad(R::Pass3D& pass, const std::uint32_t material, const std::uint32_t flags = 0) {
    pass.vertices = {{{0, 0, 0.5F}, {0, 0, -1}, {0, 1}, {1, 0, 0, -1}},
                     {{8, 0, 0.5F}, {0, 0, -1}, {1, 1}, {1, 0, 0, -1}},
                     {{8, 8, 0.5F}, {0, 0, -1}, {1, 0}, {1, 0, 0, -1}},
                     {{0, 8, 0.5F}, {0, 0, -1}, {0, 0}, {1, 0, 0, -1}}};
    pass.indices = {0, 1, 2, 0, 2, 3};
    R::Draw3D draw;
    draw.indexCount = 6;
    draw.material = material;
    draw.instanceCount = 1;
    pass.instances.push_back(R::Instance3D{{}, R::Color8{255, 255, 255, 255}, flags});
    pass.draws.push_back(draw);
}

// StandardMaterial as a frame draws it (render's StandardMaterialOf), the white textures.
R::ExtractedMaterial Standard(const R::StandardMaterial& material) {
    const R::Material3d made = R::StandardMaterialOf(material);
    R::ExtractedMaterial out;
    out.shaders = *R::ShaderIdsOf(made.shader, nullptr, TestShaderNames());
    out.parameters = std::get<std::vector<std::uint8_t>>(made.parameters);
    out.textures.assign(made.textures.size(), R::TextureId{});
    return out;
}

// The world point at the centre of pixel (x, row): y up, the quad's depth.
F::V3 PixelPoint(const std::uint32_t x, const std::uint32_t row) { return {x + 0.5, 8.0 - (row + 0.5), 0.5}; }

std::uint8_t Byte(const double linear) { return static_cast<std::uint8_t>(std::lround(std::clamp(M::EncodeSrgb(static_cast<float>(linear)), 0.0F, 1.0F) * 255.0F)); }

// What a pixel shows of light with the fog, the camera at camera (encoded, opaque).
R::Color8 Fogged(const R::DistanceFog& fog, const F::V3 light, const M::Vec3 camera, const std::uint32_t x, const std::uint32_t row,
                 const std::vector<F::Light>& lights = {}, const double exposure = 1.0) {
    const F::V3 p = PixelPoint(x, row);
    const F::V3 d{p.x - camera.x, p.y - camera.y, p.z - camera.z};
    const double distance = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    const F::V3 c = F::Apply(fog, light, distance, {d.x / distance, d.y / distance, d.z / distance}, lights, exposure);
    return {Byte(c.x), Byte(c.y), Byte(c.z), 255};
}

} // namespace

TEST_CASE("sdl_gpu fog: each falloff near and far on StandardMaterial with unlit is Bevy's formula, within two") {
    PostCase c;
    R::StandardMaterial unlit;
    unlit.unlit = true;
    unlit.baseColor = {0.8F, 0.4F, 0.2F, 1.0F};
    struct Falloff {
        const char* tag;
        R::DistanceFog fog;
    };
    std::vector<Falloff> falloffs;
    R::DistanceFog fog;
    fog.color = {128, 160, 200, 230};
    fog.falloff = R::DistanceFog::Linear{0.5F, 40.0F};
    falloffs.push_back({"[gf-linear]", fog});
    fog.falloff = R::DistanceFog::Exponential{0.05F};
    falloffs.push_back({"[gf-exponential]", fog});
    fog.falloff = R::DistanceFog::ExponentialSquared{0.04F};
    falloffs.push_back({"[gf-exponential-squared]", fog});
    fog.falloff = R::DistanceFog::Atmospheric{{0.06F, 0.03F, 0.01F}, {0.01F, 0.02F, 0.05F}};
    falloffs.push_back({"[gf-atmospheric]", fog});
    for (const Falloff& f : falloffs) {
        for (const float far : {1.0F, 50.0F}) {
            const M::Vec3 camera{4.0F, 4.0F, 0.5F - far};
            R::RenderCommands commands;
            commands.passes.push_back(Clear(std::nullopt));
            R::Pass3D pass = Scene(std::nullopt, camera);
            pass.lighting.fog = R::ViewFogOf(f.fog);
            pass.materials = {Standard(unlit)};
            Quad(pass, 0);
            commands.passes.push_back(std::move(pass));
            const Picture p = c.Frame(commands);
            REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
            CHECK_MESSAGE(Matches(p, 0, 0, 8, 8, [&](std::uint32_t x, std::uint32_t row) { return Fogged(f.fog, {0.8, 0.4, 0.2}, camera, x, row); }),
                          std::string(f.tag) << " the camera " << far << " from the surface");
        }
    }
}

TEST_CASE("sdl_gpu fog: fogEnabled off, or no DistanceFog, draws as without fog; a Hdr picture takes the fog as light") {
    PostCase c;
    R::StandardMaterial unlit;
    unlit.unlit = true;
    unlit.baseColor = {0.8F, 0.4F, 0.2F, 1.0F};
    R::DistanceFog fog;
    fog.color = {0, 0, 255, 255};
    fog.falloff = R::DistanceFog::Exponential{0.2F};
    const M::Vec3 camera{4.0F, 4.0F, -5.0F};
    const R::Color8 plain{Byte(0.8), Byte(0.4), Byte(0.2), 255};
    const auto frame = [&](const R::StandardMaterial& material, const R::ViewFog& viewFog, const std::optional<R::TextureId> picture) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(picture));
        R::Pass3D pass = Scene(picture, camera);
        pass.lighting.fog = viewFog;
        pass.materials = {Standard(material)};
        Quad(pass, 0);
        commands.passes.push_back(std::move(pass));
        if (picture) {
            AppendTonemapped(commands, *picture, *picture, R::Tonemapping::Method::None, R::ViewColorGrading{});
        }
        return c.Frame(commands);
    };
    R::StandardMaterial off = unlit;
    off.fogEnabled = false;
    const Picture withoutFlag = frame(off, R::ViewFogOf(fog), std::nullopt);
    REQUIRE_MESSAGE(withoutFlag.tally.skippedDraws == 0, withoutFlag.tally.lastRefusal);
    CHECK_MESSAGE(Matches(withoutFlag, 0, 0, 8, 8, [&](std::uint32_t, std::uint32_t) { return plain; }), "[gf-flag-off] fogEnabled false: no fog");
    const Picture withoutFog = frame(unlit, R::ViewFog{}, std::nullopt);
    CHECK_MESSAGE(Matches(withoutFog, 0, 0, 8, 8, [&](std::uint32_t, std::uint32_t) { return plain; }), "[gf-none] no DistanceFog: as B4 drew it");
    const R::TextureId picture = c.HdrPicture();
    const Picture linear = frame(unlit, R::ViewFogOf(fog), picture);
    REQUIRE_MESSAGE(linear.tally.skippedDraws == 0, linear.tally.lastRefusal);
    CHECK_MESSAGE(Matches(linear, 0, 0, 8, 8, [&](std::uint32_t x, std::uint32_t row) { return Fogged(fog, {0.8, 0.4, 0.2}, camera, x, row); }),
                  "[gf-linear-target] the linear variant mixes the same fog, encoded by the tonemapping pass");
}

TEST_CASE("sdl_gpu fog: a lit surface's light takes the fog, and its colour towards each directional light times the exposure") {
    PostCase c;
    // Only emissive light reaches the eye from the surface (black base colour, weight 0): the light is its emissive colour.
    R::StandardMaterial glow;
    glow.baseColor = {0.0F, 0.0F, 0.0F, 1.0F};
    glow.emissive = {0.3F, 0.2F, 0.1F};
    R::DistanceFog fog;
    fog.color = {40, 40, 40, 255};
    fog.directionalLightColor = {255, 200, 120, 200};
    fog.directionalLightExponent = 4.0F;
    fog.falloff = R::DistanceFog::Exponential{0.08F};
    const M::Vec3 camera{4.0F, 4.0F, -9.5F};
    // Towards the light: back along the view (+Z is away from the camera), a little up.
    const M::Vec3 toward = M::Normalize(M::Vec3{0.0F, 0.3F, 1.0F});
    const float exposure = 0.25F;
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene(std::nullopt, camera);
    pass.lighting.fog = R::ViewFogOf(fog);
    pass.lighting.exposure = exposure;
    pass.lighting.directional.push_back(R::ViewDirectionalLight{toward, {3.0F, 3.0F, 3.0F}, std::nullopt});
    pass.materials = {Standard(glow)};
    Quad(pass, 0);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    // The surface faces -Z and the light comes from +Z: it lights the back, so the front's light is the emissive alone.
    const std::vector<F::Light> lights{{{toward.x, toward.y, toward.z}, {3.0, 3.0, 3.0}}};
    CHECK_MESSAGE(Matches(p, 0, 0, 8, 8, [&](std::uint32_t x, std::uint32_t row) { return Fogged(fog, {0.3, 0.2, 0.1}, camera, x, row, lights, exposure); }),
                  "[gf-scattering] the fog's colour plus each light's by its alignment, times the exposure");
}

TEST_CASE("sdl_gpu fog: a directional light's shadow takes its inscattering away, lit or unlit, whatever the mesh receives") {
    PostCase c;
    // The light's shadow map: one layer, an occluder over x 0..4 at depth 0.2 seen along +Z (the picture's own clip), so
    // the surface at depth 0.5 is in its shadow on the left half and lit on the right. Its biases are 0, so the shadow
    // is the map's alone (Shadows.hlsli); the light's direction only aligns the inscattering.
    R::RenderTargetDesc arrayDesc;
    arrayDesc.size = kSize;
    arrayDesc.format = R::RenderTargetFormat::Depth;
    arrayDesc.filter = R::TextureFilter::Nearest;
    arrayDesc.shape = R::TargetShape::Array;
    arrayDesc.layers = 1;
    const R::TextureId array = c.Target(arrayDesc);
    const M::Matrix4 pictureClip = M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F}));
    R::DistanceFog fog;
    fog.color = {40, 40, 40, 255};
    fog.directionalLightColor = {255, 200, 120, 200};
    fog.directionalLightExponent = 4.0F;
    fog.falloff = R::DistanceFog::Exponential{0.08F};
    const M::Vec3 camera{4.0F, 4.0F, -9.5F};
    const M::Vec3 toward = M::Normalize(M::Vec3{0.0F, 0.3F, 1.0F});
    const float exposure = 0.25F;
    R::StandardMaterial glow;
    glow.baseColor = {0.0F, 0.0F, 0.0F, 1.0F};
    glow.emissive = {0.3F, 0.2F, 0.1F};
    R::StandardMaterial unlit;
    unlit.unlit = true;
    unlit.baseColor = {0.3F, 0.2F, 0.1F, 1.0F};
    const auto frame = [&](const R::StandardMaterial& material, const std::uint32_t flags, const bool shadowed) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::PassDepth depth;
        depth.target = array;
        depth.clearDepth = true;
        depth.clipFromWorld = pictureClip;
        depth.vertices = {{{0, 0, 0.2F}, {0, 0, -1}, {0, 0}, {}}, {{4, 0, 0.2F}, {0, 0, -1}, {0, 0}, {}},
                          {{4, 8, 0.2F}, {0, 0, -1}, {0, 0}, {}}, {{0, 8, 0.2F}, {0, 0, -1}, {0, 0}, {}}};
        depth.indices = {0, 1, 2, 0, 2, 3};
        depth.instances.push_back(R::Instance3D{{}, R::Color8{255, 255, 255, 255}, 0});
        R::DepthDraw occluder;
        occluder.indexCount = 6;
        occluder.instanceCount = 1;
        depth.draws.push_back(occluder);
        commands.passes.emplace_back(std::move(depth));
        R::Pass3D pass = Scene(std::nullopt, camera);
        pass.lighting.fog = R::ViewFogOf(fog);
        pass.lighting.exposure = exposure;
        pass.lighting.viewDepth = {0.0F, 0.0F, 1.0F, 0.0F};
        pass.lighting.shadowFiltering = GYO_SHADOW_FILTER_HARDWARE_2X2;
        R::ViewDirectionalLight light{toward, {3.0F, 3.0F, 3.0F}, std::nullopt};
        if (shadowed) {
            R::ViewDirectionalShadow shadow;
            shadow.cascades.push_back(R::ViewCascade{pictureClip, 1.0F, 100.0F});
            light.shadow = std::move(shadow);
            pass.lighting.shadows = array;
        }
        pass.lighting.directional.push_back(light);
        pass.materials = {Standard(material)};
        Quad(pass, 0, flags);
        commands.passes.push_back(std::move(pass));
        const Picture p = c.Frame(commands);
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
        return p;
    };
    // The surface's own light is {0.3, 0.2, 0.1} both ways (the light lights its back): the inscattering alone differs.
    const auto fogged = [&](const double shadow) {
        return [&, shadow](const std::uint32_t x, const std::uint32_t row) {
            return Fogged(fog, {0.3, 0.2, 0.1}, camera, x, row, {{{toward.x, toward.y, toward.z}, {3.0, 3.0, 3.0}, shadow}}, exposure);
        };
    };
    const Picture lit = frame(glow, 0, true);
    CHECK_MESSAGE(Matches(lit, 0, 0, 4, 8, fogged(0.0)), "[gf-shadow-taken] in the light's shadow: the fog without its inscattering");
    CHECK_MESSAGE(Matches(lit, 4, 0, 8, 8, fogged(1.0)), "[gf-shadow-lit] out of it: the fog with its inscattering");
    CHECK_MESSAGE(Matches(frame(glow, R::kInstanceNotShadowReceiver, true), 0, 0, 4, 8, fogged(0.0)),
                  "[gf-shadow-not-receiver] a mesh that receives no shadow: its fog is shadowed the same (the air's shadow, Bevy's)");
    const Picture flat = frame(unlit, 0, true);
    CHECK_MESSAGE((Matches(flat, 0, 0, 4, 8, fogged(0.0)) && Matches(flat, 4, 0, 8, 8, fogged(1.0))),
                  "[gf-shadow-unlit] unlit takes the same shadowed inscattering (Bevy's unlit, Q-RC-D1-2-1 A)");
    CHECK_MESSAGE(Matches(frame(glow, 0, false), 0, 0, 8, 8, fogged(1.0)), "[gf-shadow-none] a light without a shadow: the whole inscattering");
}

TEST_CASE("sdl_gpu fog: on a target of bytes a lit surface takes the fog before its curve") {
    PostCase c;
    R::StandardMaterial glow;
    glow.baseColor = {0.0F, 0.0F, 0.0F, 1.0F};
    glow.emissive = {1.6F, 0.9F, 0.3F};
    R::DistanceFog fog;
    fog.color = {255, 255, 255, 255};
    fog.falloff = R::DistanceFog::Exponential{0.1F};
    const M::Vec3 camera{4.0F, 4.0F, -5.5F};
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene(std::nullopt, camera);
    pass.lighting.tonemapping = GYO_TONEMAP_REINHARD;
    pass.lighting.fog = R::ViewFogOf(fog);
    pass.materials = {Standard(glow)};
    Quad(pass, 0);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    const auto expected = [&](const std::uint32_t x, const std::uint32_t row) {
        const F::V3 at = PixelPoint(x, row);
        const F::V3 d{at.x - camera.x, at.y - camera.y, at.z - camera.z};
        const double distance = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        const F::V3 fogged = F::Apply(fog, {1.6, 0.9, 0.3}, distance, {d.x / distance, d.y / distance, d.z / distance});
        return GYO::Test::ColorGrading::GradeToBytes(R::Tonemapping::Method::Reinhard, {fogged.x, fogged.y, fogged.z}, R::ColorGrading{});
    };
    CHECK_MESSAGE(Matches(p, 0, 0, 8, 8, expected), "[gf-before-curve] fogged light, then Reinhard (pbr_functions.wesl:979-997)");
}

namespace {

constexpr R::TargetSize kBloomSize{16, 16};

// Writes light at every pixel of target's viewport (the tests' constant shader).
R::PassFullscreen Constant(const R::TextureId target, const std::array<float, 4> light, const std::optional<R::PixelRect> viewport) {
    R::PassFullscreen pass;
    pass.target = target;
    pass.viewport = viewport;
    pass.shader = TestShader("test_constant");
    pass.parameters.resize(sizeof(light));
    std::memcpy(pass.parameters.data(), light.data(), sizeof(light));
    return pass;
}

struct BloomRun {
    Picture drawn;
    B::Image expected{0, 0};
};

// A 16 x 16 Hdr picture, black (alpha 1) but for a pixel of light at (8, 8); the camera's viewport over it; its bloom
// (render's BloomTargets and BloomPasses), then the tonemapping pass with None onto the main target. expected: the
// reference's picture after the bloom.
BloomRun RunBloom(const R::Bloom& bloom, const float light, const R::PixelRect viewport = {0, 0, 16, 16}) {
    PostCase c;
    const R::TextureId picture = c.Target(R::RenderTargetDesc{kBloomSize, R::RenderTargetFormat::Rgba16Float, R::TextureFilter::Linear});
    R::ExtractedCamera camera;
    camera.entity = 1;
    camera.is3d = true;
    camera.hdr = true;
    camera.bloom = bloom;
    camera.picture = R::CameraPicture{picture, std::nullopt, std::nullopt};
    camera.computed.valid = true;
    camera.computed.targetPhysicalSize = {16, 16};
    camera.computed.viewport.position = {static_cast<std::int32_t>(viewport.x), static_cast<std::int32_t>(viewport.y)};
    camera.computed.viewport.size = {static_cast<std::int32_t>(viewport.width), static_cast<std::int32_t>(viewport.height)};
    R::BloomTargets targets;
    const R::BloomNeed need = R::BloomNeedOf(1, {viewport.width, viewport.height}, bloom);
    R::SyncBloomTargets(std::vector<R::BloomNeed>{need}, c.textures, targets);
    camera.bloomMips = targets.Of(1)->mips;
    R::RenderCommands commands;
    commands.passes.push_back(Clear(picture));
    commands.passes.push_back(Constant(picture, {light, light, light, 1.0F}, R::PixelRect{8, 8, 1, 1}));
    for (R::PassFullscreen& pass : R::BloomPasses(TestShaderNames(), camera)) commands.passes.push_back(std::move(pass));
    AppendTonemapped(commands, picture, picture, R::Tonemapping::Method::None, R::ViewColorGrading{});
    BloomRun run;
    run.drawn = c.Frame(commands, kBloomSize);
    REQUIRE_MESSAGE(run.drawn.tally.skippedDraws == 0, run.drawn.tally.lastRefusal);
    B::Image source(16, 16);
    for (double& a : source.alpha) a = 1.0;
    source.rgb[source.Index(8, 8)] = {light, light, light};
    run.expected = B::Apply(source, viewport, bloom);
    R::SyncBloomTargets({}, c.textures, targets);
    return run;
}

// The reference's pixel after the tonemapping pass with None.
R::Color8 Expected(const B::Image& image, const std::uint32_t x, const std::uint32_t row) {
    const B::Rgb& c = image.rgb[image.Index(x, row)];
    return GYO::Test::ColorGrading::GradeToBytes(R::Tonemapping::Method::None, {c[0], c[1], c[2]}, R::ColorGrading{}, image.alpha[image.Index(x, row)]);
}

bool MatchesBloom(const BloomRun& run) {
    return Matches(run.drawn, 0, 0, 16, 16, [&](std::uint32_t x, std::uint32_t row) { return Expected(run.expected, x, row); });
}

R::Bloom SmallChain() {
    R::Bloom bloom;
    bloom.maxMipDimension = 16;  // three levels: 16, 8 and 4 pixels
    return bloom;
}

} // namespace

TEST_CASE("sdl_gpu bloom: a bright pixel spreads to its neighbours, fading with distance, as the CPU's reference within two") {
    const BloomRun run = RunBloom(SmallChain(), 8.0F);
    CHECK_MESSAGE(MatchesBloom(run), "[gb-reference] every pixel within two of Bevy's chain on the CPU (three levels)");
    bool fading = run.drawn.At(9, 8).r > 0;
    for (std::uint32_t x = 9; x < 15; ++x) fading = fading && run.drawn.At(x + 1, 8).r <= run.drawn.At(x, 8).r;
    CHECK_MESSAGE(fading, "[gb-spread] the next pixel lit, each further one no brighter");
    CHECK_MESSAGE(run.drawn.At(0, 0).r < run.drawn.At(8, 9).r, "[gb-far] a far corner darker than a neighbour");
}

TEST_CASE("sdl_gpu bloom: EnergyConserving darkens the source, Additive does not; Bevy's chain of 512 and its threshold as the reference") {
    const std::uint8_t plain = Expected([] {
        B::Image unbloomed(16, 16);
        for (double& a : unbloomed.alpha) a = 1.0;
        unbloomed.rgb[unbloomed.Index(8, 8)] = {0.5, 0.5, 0.5};
        return unbloomed;
    }(), 8, 8).r;
    const BloomRun energy = RunBloom(SmallChain(), 0.5F);
    R::Bloom additiveBloom = SmallChain();
    additiveBloom.compositeMode = R::Bloom::CompositeMode::Additive;
    const BloomRun additive = RunBloom(additiveBloom, 0.5F);
    CHECK_MESSAGE((MatchesBloom(energy) && MatchesBloom(additive)), "[gb-modes-reference] both modes within two of the reference");
    CHECK_MESSAGE(energy.drawn.At(8, 8).r < plain, "[gb-energy-darker] EnergyConserving: the lit pixel darker than without bloom");
    CHECK_MESSAGE(additive.drawn.At(8, 8).r >= plain, "[gb-additive-not-darker] Additive: not darker");
    const BloomRun natural = RunBloom(R::Bloom{}, 8.0F);
    CHECK_MESSAGE(MatchesBloom(natural), "[gb-default-reference] the default chain (512: eight levels from 512 x 512)");
    R::Bloom thresholded = SmallChain();
    thresholded.prefilter = {1.0F, 0.5F};
    CHECK_MESSAGE(MatchesBloom(RunBloom(thresholded, 8.0F)), "[gb-threshold-reference] the soft threshold as the reference");
}

TEST_CASE("sdl_gpu bloom: a camera's viewport is read and put back within it") {
    R::Bloom bloom = SmallChain();
    const BloomRun run = RunBloom(bloom, 8.0F, R::PixelRect{4, 0, 8, 16});
    CHECK_MESSAGE(MatchesBloom(run), "[gb-viewport-reference] the viewport's chain (8 x 16 from x 4) as the reference");
    CHECK_MESSAGE((run.drawn.At(13, 8).r == 0 && run.drawn.At(2, 8).r == 0), "[gb-viewport-outside] nothing outside the viewport");
}

} // namespace GYO::Plugins::SDLGPU
