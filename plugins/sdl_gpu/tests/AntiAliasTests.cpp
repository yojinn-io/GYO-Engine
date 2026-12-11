// MSAA and FXAA on a GPU (render-pipeline D declaration 2.4, D2-5 and D2-6; label gpu, ctests sdl_gpu.msaa and
// sdl_gpu.fxaa). sdl_gpu's adapter draws RenderCommands and reads the main target back (GPUDevice::Capture): a triangle
// whose edge runs through pixel centres drawn on a multisampled picture, resolved and copied onto the target by
// render's ComposePasses, against the same triangle with one sample; the resolved picture sampled by a 2D pass; and a
// picture through the FXAA pass against the tests' CPU reference of the same steps (FxaaReference.hpp). Tags "[ga-...]"
// are the mutants' expectations. A later camera's anti-aliased picture over an earlier camera's is put on premultiplied
// (Q-D2R-1 A): red and blue add up at each pixel.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"

#include "FxaaReference.hpp"
#include "GPUDevice.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
using GYO::Engine::Math::Rect;

namespace {

constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kBlue{0, 0, 255, 255};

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
    [[nodiscard]] R::Color8 At(const std::uint32_t x, const std::uint32_t y) const {
        const std::size_t i = (static_cast<std::size_t>(y) * image.size.width + x) * 4;
        return R::Color8{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
    }
};

bool Within(const R::Color8 a, const R::Color8 b, const int tolerance) {
    const auto off = [&](const std::uint8_t x, const std::uint8_t y) { return std::abs(static_cast<int>(x) - static_cast<int>(y)) > tolerance; };
    return !off(a.r, b.r) && !off(a.g, b.g) && !off(a.b, b.b) && !off(a.a, b.a);
}

std::string Text(const R::Color8 c) {
    return std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a);
}

// One case's targets on the shared device, let go at its end (as HdrTests' HdrCase), its main target size by size.
struct AaCase {
    R::TargetSize size;
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    explicit AaCase(const R::TargetSize s) : size(s) {}
    R::TextureId Target(const R::RenderTargetFormat format, const std::uint32_t samples = 1) {
        return live.emplace_back(textures.CreateTarget(R::RenderTargetDesc{.size = size, .format = format, .samples = samples}));
    }
    Picture Frame(const R::RenderCommands& commands) {
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), size, picture.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
        picture.image = std::move(*captured);
        textures.EndFrame(commands, receipt);
        return picture;
    }
    ~AaCase() {
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), size, tally, receipt));
    }
};

R::Pass2D Clear(const std::optional<R::TextureId> target, const R::Color8 colour) {
    R::Pass2D pass;
    pass.target = target;
    pass.clear = colour;
    return pass;
}

// A 3D pass of one unlit triangle (world x and y 0..extent to clip, depth 0.5) of corners a, b, c.
R::Pass3D Triangle(const std::optional<R::TextureId> target, const std::optional<R::TextureId> depth, const float extent,
                   const std::array<std::array<float, 2>, 3> corners, const R::Color8 colour) {
    R::Pass3D pass;
    pass.target = target;
    pass.depth = depth;
    const float s = 2.0F / extent;
    pass.clipFromWorld = M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({s, s, 1.0F}));
    for (const auto& corner : corners) pass.vertices.push_back({{corner[0], corner[1], 0.5F}, {0, 0, -1}, {0, 0}});
    pass.indices = {0, 1, 2};
    pass.instances.push_back(R::Instance3D{{}, colour});
    R::Draw3D draw;
    draw.indexCount = 3;
    draw.instanceCount = 1;
    draw.material = Use(pass, UnlitOf(R::TextureId{}));
    pass.draws.push_back(draw);
    return pass;
}

// The 8 by 8 cases' triangle: its long edge on the diagonal through the pixel centres of x == y.
constexpr std::array<std::array<float, 2>, 3> kDiagonal{{{0.0F, 0.0F}, {8.0F, 0.0F}, {0.0F, 8.0F}}};

// A camera on the main target, 8 by 8, with its picture (and its multisampled picture and depth when given).
R::ExtractedCamera CameraOn(const R::TextureId picture, const std::optional<R::TextureId> multisampled, const std::optional<R::TextureId> depth) {
    R::ExtractedCamera camera;
    camera.is3d = true;
    camera.clear = kBlack;
    camera.picture = R::CameraPicture{picture, std::nullopt, std::nullopt};
    camera.picture->multisampled = multisampled;
    camera.depth = depth;
    camera.computed.viewport = C::Viewport{{0, 0}, {8, 8}};
    return camera;
}

// The frame of one camera whose Opaque phase is the diagonal triangle, composed by render (ComposePasses).
R::RenderCommands Composed(const R::ExtractedCamera& camera) {
    R::ExtractedCameras cameras;
    cameras.cameras = {camera};
    R::CameraPasses passes;
    passes.byCamera.resize(1);
    passes.byCamera[0][R::CameraPhase::Opaque].push_back(Triangle(R::PhaseTarget(camera, R::CameraPhase::Opaque), camera.depth, 8.0F, kDiagonal, kRed));
    R::RenderCommands out;
    R::ComposePasses(cameras, passes, TestShaderNames(), out);
    return out;
}

// The frame of two cameras on the main target: the first clears it blue and draws nothing; later, without a colour,
// draws a red triangle (corners over extent) on its picture, its output pass putting that over the blue (ComposePasses).
Picture Overlaid(AaCase& c, const float extent, const std::array<std::array<float, 2>, 3> corners, R::ExtractedCamera later) {
    const C::Viewport whole{{0, 0}, {static_cast<int>(c.size.width), static_cast<int>(c.size.height)}};
    R::ExtractedCamera background;
    background.entity = 1;
    background.clear = kBlue;
    background.computed.viewport = whole;
    later.entity = 2;
    later.order = 1;
    later.is3d = true;
    later.clear = std::nullopt;
    later.computed.viewport = whole;
    R::CameraPasses passes;
    passes.byCamera.resize(2);
    passes.byCamera[1][R::CameraPhase::Opaque].push_back(Triangle(R::PhaseTarget(later, R::CameraPhase::Opaque), later.depth, extent, corners, kRed));
    // Its post-processing as camera_render queues it (its tonemapping, then its FXAA), its second picture made here.
    c.textures.SetMainSize(c.size);
    R::CameraPictures pictures;
    pictures.pictures.push_back(R::CameraPictures::Picture{R::CameraPictureNeed{later.entity, std::nullopt, later.hdr, 1}, *later.picture});
    for (const auto queue : {&R::CameraTonemappingPass, &R::CameraFxaaPass}) {
        if (std::optional<R::PassFullscreen> pass = queue(TestShaderNames(), later, pictures, c.textures)) {
            passes.byCamera[1][R::CameraPhase::PostProcess].push_back(std::move(*pass));
        }
    }
    if (later.picture->second) c.live.push_back(*later.picture->second);
    R::ExtractedCameras cameras;
    cameras.cameras = {background, later};
    R::RenderCommands out;
    R::ComposePasses(cameras, passes, TestShaderNames(), out);
    return c.Frame(out);
}

// Red at coverage k over blue, put on premultiplied, is (255 k, 0, 255 (1 - k)): red and blue add up to 255 at every
// pixel (straight alpha would take k twice and leave the edge dark). between: how many pixels are neither colour.
// Every pixel's red, as a share of full (a covered pixel's red), and its blue add up to 255 (within 3).
bool AddsUp(const Picture& p, int& between, const char* tag, const int full = 255) {
    bool sums = true;
    between = 0;
    for (std::uint32_t y = 0; y < p.image.size.height; ++y) {
        for (std::uint32_t x = 0; x < p.image.size.width; ++x) {
            const R::Color8 got = p.At(x, y);
            const auto red = static_cast<int>(std::lround(got.r * 255.0 / full));
            if (std::abs(red + got.b - 255) > 3 || got.g > 1) {
                sums = false;
                MESSAGE(tag << " pixel (" << x << ", " << y << ") is " << Text(got));
            }
            if (got.r >= 32 && got.r <= 224) ++between;
        }
    }
    return sums;
}

bool Hard(const R::Color8 c) { return Within(c, kRed, 1) || Within(c, kBlack, 1); }
bool Between(const R::Color8 c) { return c.r >= 32 && c.r <= 224 && c.g <= 1 && c.b <= 1 && c.a >= 254; }

} // namespace

TEST_CASE("sdl_gpu msaa: 4 samples give the edge's pixels a value between, the rest as with one; the resolved picture is sampled") {
    AaCase c(R::TargetSize{8, 8});
    const R::TextureId single = c.Target(R::RenderTargetFormat::Rgba8Unorm);
    const R::TextureId singleDepth = c.Target(R::RenderTargetFormat::Depth);
    const Picture one = c.Frame(Composed(CameraOn(single, std::nullopt, singleDepth)));
    REQUIRE_MESSAGE(one.tally.skippedDraws == 0, "[ga-msaa-one-drawn] " << one.tally.lastRefusal);
    const R::TextureId picture = c.Target(R::RenderTargetFormat::Rgba8Unorm);
    const R::TextureId multisampled = c.Target(R::RenderTargetFormat::Rgba8Unorm, 4);
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth, 4);
    const R::RenderCommands composed = Composed(CameraOn(picture, multisampled, depth));
    const Picture four = c.Frame(composed);
    REQUIRE_MESSAGE((four.tally.skippedDraws == 0 && four.tally.fewerSamples == 0), "[ga-msaa-drawn] 4 samples taken and drawn: " << four.tally.lastRefusal);
    bool hardEdge = true;
    bool softEdge = true;
    bool restSame = true;
    for (std::uint32_t y = 0; y < 8; ++y) {
        for (std::uint32_t x = 0; x < 8; ++x) {
            if (x == y) {
                if (!Hard(one.At(x, y))) hardEdge = false;
                if (!Between(four.At(x, y))) {
                    softEdge = false;
                    MESSAGE("edge pixel (" << x << ", " << y << ") is " << Text(four.At(x, y)));
                }
            } else if (!Within(one.At(x, y), four.At(x, y), 1) || !Hard(four.At(x, y))) {
                restSame = false;
                MESSAGE("pixel (" << x << ", " << y << ") is " << Text(four.At(x, y)) << ", with one sample " << Text(one.At(x, y)));
            }
        }
    }
    CHECK_MESSAGE(hardEdge, "[ga-msaa-one-hard] with one sample each edge pixel is the triangle's or the clear colour");
    CHECK_MESSAGE(softEdge, "[ga-msaa-edge] with 4 samples each edge pixel is between the two");
    CHECK_MESSAGE(restSame, "[ga-msaa-rest] the pixels off the edge are as with one sample");
    // The resolved picture sampled by a 2D pass, pixel by pixel as the copy put it.
    R::RenderCommands sampled;
    sampled.passes.push_back(Clear(multisampled, kBlack));
    sampled.passes.push_back(Triangle(multisampled, depth, 8.0F, kDiagonal, kRed));
    sampled.passes.push_back(R::PassResolve{multisampled, picture});
    R::Pass2D flat = Clear(std::nullopt, kBlack);
    const auto base = static_cast<std::uint32_t>(flat.vertices.size());
    flat.vertices = {{{0, 0}, {0, 0}, {255, 255, 255, 255}}, {{8, 0}, {1, 0}, {255, 255, 255, 255}}, {{8, 8}, {1, 1}, {255, 255, 255, 255}},
                     {{0, 8}, {0, 1}, {255, 255, 255, 255}}};
    flat.indices = {base, base + 1, base + 2, base, base + 2, base + 3};
    flat.draws.push_back(R::Draw2D{picture, R::BlendMode::Opaque, std::nullopt, 0, 6, 0});
    sampled.passes.push_back(flat);
    const Picture read = c.Frame(sampled);
    CHECK_MESSAGE(read.tally.skippedDraws == 0, "[ga-msaa-sampled-drawn] " << read.tally.lastRefusal);
    bool same = true;
    for (std::uint32_t y = 0; y < 8; ++y) {
        for (std::uint32_t x = 0; x < 8; ++x) {
            if (!Within(read.At(x, y), four.At(x, y), 1)) {
                same = false;
                MESSAGE("pixel (" << x << ", " << y << ") sampled is " << Text(read.At(x, y)) << ", copied " << Text(four.At(x, y)));
            }
        }
    }
    CHECK_MESSAGE(same, "[ga-msaa-resolved-sampled] the resolved picture sampled by a 2D pass is what the copy put on the target");
}

TEST_CASE("sdl_gpu msaa: 8 samples where the device takes them; else the most it takes, counted") {
    AaCase c(R::TargetSize{8, 8});
    const R::TextureId picture = c.Target(R::RenderTargetFormat::Rgba8Unorm);
    const R::TextureId multisampled = c.Target(R::RenderTargetFormat::Rgba8Unorm, 8);
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth, 8);
    const Picture eight = c.Frame(Composed(CameraOn(picture, multisampled, depth)));
    MESSAGE("8 samples: " << std::string(eight.tally.fewerSamples == 0 ? "taken" : "fewer, counted ") << eight.tally.fewerSamples << "; skipped draws "
                          << eight.tally.skippedDraws);
    // Fewer samples, the colour and its depth alike: the draws are drawn, the edge between as with 4.
    CHECK_MESSAGE(eight.tally.skippedDraws == 0, "[ga-msaa8-drawn] whatever samples the device takes, the colour and its depth take the same: drawn");
    bool softEdge = true;
    for (std::uint32_t i = 0; i < 8; ++i) {
        if (!Between(eight.At(i, i))) softEdge = false;
    }
    CHECK_MESSAGE(softEdge, "[ga-msaa8-edge] each edge pixel between the two");
}

TEST_CASE("sdl_gpu fxaa: an edge's pixels come out between, flat areas as they are; every pixel the CPU's, within two") {
    constexpr R::TargetSize kSize{16, 16};
    AaCase c(kSize);
    const R::TextureId picture = c.Target(R::RenderTargetFormat::Rgba8Unorm);
    // A shallow edge (no pixel centre on it, no tie between its directions), two colours of other lumas.
    constexpr R::Color8 kBack{20, 40, 90, 255};
    constexpr R::Color8 kFront{200, 120, 30, 255};
    constexpr std::array<std::array<float, 2>, 3> kShallow{{{-1.0F, 2.3F}, {17.0F, 2.3F}, {-1.0F, 9.1F}}};
    const auto scene = [&](R::RenderCommands& commands) {
        commands.passes.push_back(Clear(picture, kBack));
        commands.passes.push_back(Triangle(picture, std::nullopt, 16.0F, kShallow, kFront));
    };
    R::RenderCommands copied;
    scene(copied);
    copied.passes.push_back(R::CopyPass(TestShaderNames(), picture, std::nullopt, std::nullopt, R::BlendMode::Opaque));
    const Picture input = c.Frame(copied);
    REQUIRE_MESSAGE(input.tally.skippedDraws == 0, "[ga-fxaa-input-drawn] " << input.tally.lastRefusal);
    const R::Fxaa settings{};
    R::RenderCommands smoothed;
    scene(smoothed);
    smoothed.passes.push_back(R::FxaaPass(TestShaderNames(), picture, R::ColourSpace::Encoded, std::nullopt, std::nullopt, settings, R::BlendMode::Opaque));
    const Picture output = c.Frame(smoothed);
    REQUIRE_MESSAGE(output.tally.skippedDraws == 0, "[ga-fxaa-drawn] " << output.tally.lastRefusal);
    const FxaaReference::Image image{kSize.width, kSize.height, input.image.pixels, {}};
    const float threshold = R::ShaderAbi::FxaaEdgeThreshold(static_cast<std::uint8_t>(settings.edgeThreshold));
    const float thresholdMin = R::ShaderAbi::FxaaEdgeThresholdMin(static_cast<std::uint8_t>(settings.edgeThresholdMin));
    int between = 0;
    bool reference = true;
    bool flat = true;
    for (std::uint32_t y = 0; y < kSize.height; ++y) {
        for (std::uint32_t x = 0; x < kSize.width; ++x) {
            const std::array<std::uint8_t, 4> cpu = FxaaReference::At(image, x, y, threshold, thresholdMin);
            const R::Color8 expected{cpu[0], cpu[1], cpu[2], cpu[3]};
            const R::Color8 got = output.At(x, y);
            if (!Within(got, expected, 2)) {
                reference = false;
                MESSAGE("pixel (" << x << ", " << y << ") is " << Text(got) << ", the CPU's " << Text(expected));
            }
            const bool uniform = [&] {
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = std::clamp(static_cast<int>(x) + dx, 0, 15);
                        const int ny = std::clamp(static_cast<int>(y) + dy, 0, 15);
                        if (!(input.At(static_cast<std::uint32_t>(nx), static_cast<std::uint32_t>(ny)) == input.At(x, y))) return false;
                    }
                }
                return true;
            }();
            if (uniform && !(got == input.At(x, y))) flat = false;
            if (!Within(got, kBack, 2) && !Within(got, kFront, 2)) ++between;
        }
    }
    CHECK_MESSAGE(reference, "[ga-fxaa-reference] every pixel the CPU reference's, within two");
    CHECK_MESSAGE(flat, "[ga-fxaa-flat] a pixel whose neighbours are all its colour is as it is");
    CHECK_MESSAGE(between > 0, "[ga-fxaa-edge] pixels by the edge come out between the two colours");
    MESSAGE("pixels between: " << between);
}

TEST_CASE("sdl_gpu fxaa: on a Hdr camera's picture of linear light, its luma the square root: every pixel the CPU's, within two") {
    constexpr R::TargetSize kSize{16, 16};
    AaCase c(kSize);
    const R::TextureId picture = c.Target(R::RenderTargetFormat::Rgba16Float);
    const R::TextureId second = c.Target(R::RenderTargetFormat::Rgba16Float);
    // The edge of the bytes case, its colours as linear light on the picture; and a dark edge (black and 0.021 of light)
    // whose luma's range is under the threshold, its square root's over it: FXAA smooths it only by the square root.
    struct Edge {
        R::Color8 back;
        R::Color8 front;
        const char* name;
    };
    for (const Edge& edge : {Edge{{20, 40, 90, 255}, {200, 120, 30, 255}, "bright"}, Edge{{0, 0, 0, 255}, {40, 40, 40, 255}, "dark"}}) {
        constexpr std::array<std::array<float, 2>, 3> kShallow{{{-1.0F, 2.3F}, {17.0F, 2.3F}, {-1.0F, 9.1F}}};
        const auto scene = [&](R::RenderCommands& commands) {
            commands.passes.push_back(Clear(picture, edge.back));
            commands.passes.push_back(Triangle(picture, std::nullopt, 16.0F, kShallow, edge.front));
        };
        R::RenderCommands plain;
        scene(plain);
        plain.passes.push_back(R::OutputPass(TestShaderNames(), picture, R::ColourSpace::Linear, std::nullopt, std::nullopt, R::BlendMode::Opaque));
        const Picture input = c.Frame(plain);
        REQUIRE_MESSAGE(input.tally.skippedDraws == 0, "[ga-fxaa-linear-input-drawn] " << input.tally.lastRefusal);
        const R::Fxaa settings{};
        R::RenderCommands smoothed;
        scene(smoothed);
        smoothed.passes.push_back(R::FxaaPass(TestShaderNames(), picture, R::ColourSpace::Linear, second, std::nullopt, settings, R::BlendMode::Opaque));
        smoothed.passes.push_back(R::OutputPass(TestShaderNames(), second, R::ColourSpace::Linear, std::nullopt, std::nullopt, R::BlendMode::Opaque));
        const Picture output = c.Frame(smoothed);
        REQUIRE_MESSAGE(output.tally.skippedDraws == 0, "[ga-fxaa-linear-drawn] " << output.tally.lastRefusal);
        // The picture's light: its pixels' bytes decoded (each pixel is one of the two colours, which the output pass encodes
        // back to their bytes).
        FxaaReference::Image image{kSize.width, kSize.height, {}, {}};
        for (const std::uint8_t byte : input.image.pixels) image.light.push_back(image.light.size() % 4 == 3 ? byte / 255.0F : M::DecodeSrgb(byte / 255.0F));
        const float threshold = R::ShaderAbi::FxaaEdgeThreshold(static_cast<std::uint8_t>(settings.edgeThreshold));
        const float thresholdMin = R::ShaderAbi::FxaaEdgeThresholdMin(static_cast<std::uint8_t>(settings.edgeThresholdMin));
        const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
        bool reference = true;
        int between = 0;
        for (std::uint32_t y = 0; y < kSize.height; ++y) {
            for (std::uint32_t x = 0; x < kSize.width; ++x) {
                const std::array<float, 4> light = FxaaReference::ColourAt(image, x, y, threshold, thresholdMin);
                const R::Color8 expected{byte(M::EncodeSrgb(light[0])), byte(M::EncodeSrgb(light[1])), byte(M::EncodeSrgb(light[2])), byte(light[3])};
                const R::Color8 got = output.At(x, y);
                if (!Within(got, expected, 2)) {
                    reference = false;
                    MESSAGE("pixel (" << x << ", " << y << ") is " << Text(got) << ", the CPU's " << Text(expected));
                }
                if (!Within(got, edge.back, 2) && !Within(got, edge.front, 2)) ++between;
            }
        }
        CHECK_MESSAGE(reference, edge.name << ": [ga-fxaa-linear-reference] every pixel the CPU reference's over linear light (the square root of its luma), within two");
        CHECK_MESSAGE(between > 0, edge.name << ": [ga-fxaa-linear-edge] pixels by the edge come out between the two colours");
    }
}

TEST_CASE("sdl_gpu fxaa: an author's pass between a Hdr camera's tonemapping and its FXAA reads what the tonemapping wrote; FXAA reads what it wrote") {
    AaCase c(R::TargetSize{8, 8});
    c.textures.SetMainSize(c.size);
    R::CameraPictures pictures;
    const R::TextureId colour = c.Target(R::RenderTargetFormat::Rgba16Float);
    R::ExtractedCamera camera;
    camera.entity = 1;
    camera.is3d = true;
    camera.hdr = true;
    camera.tonemapping = R::Tonemapping::Method::Reinhard;
    camera.fxaa = R::Fxaa{};
    camera.picture = R::CameraPicture{colour, std::nullopt, std::nullopt};
    pictures.pictures.push_back(R::CameraPictures::Picture{R::CameraPictureNeed{1, std::nullopt, true, 1}, *camera.picture});
    R::RenderCommands commands;
    // Light 4 over x 0 to 4, 0.25 over the rest: through Reinhard 0.8 and 0.2.
    const auto light = [&](const float value, const R::PixelRect rect) {
        R::PassFullscreen pass;
        pass.target = colour;
        pass.viewport = rect;
        pass.shader = TestShader("test_constant");
        const std::array<float, 4> lanes{value, value, value, 1.0F};
        pass.parameters.resize(sizeof(lanes));
        std::memcpy(pass.parameters.data(), lanes.data(), sizeof(lanes));
        commands.passes.push_back(std::move(pass));
    };
    light(4.0F, R::PixelRect{0, 0, 4, 8});
    light(0.25F, R::PixelRect{4, 0, 4, 8});
    const std::optional<R::PassFullscreen> tonemapping = R::CameraTonemappingPass(TestShaderNames(), camera, pictures, c.textures);
    REQUIRE(tonemapping);
    commands.passes.push_back(*tonemapping);
    // The author's pass: the colour turned round (1 - rgb).
    const std::optional<R::PostProcessWrite> write = R::TakePostProcessWrite(camera, pictures, c.textures);
    REQUIRE(write);
    R::PassFullscreen invert;
    invert.target = write->destination;
    invert.inputs = {write->source};
    invert.shader = TestShader("test_invert");
    commands.passes.push_back(std::move(invert));
    const std::optional<R::PassFullscreen> fxaa = R::CameraFxaaPass(TestShaderNames(), camera, pictures, c.textures);
    REQUIRE(fxaa);
    commands.passes.push_back(*fxaa);
    commands.passes.push_back(R::OutputPass(TestShaderNames(), *R::CurrentPicture(camera), R::ColourSpace::Linear, std::nullopt, std::nullopt, R::BlendMode::Opaque));
    c.live.push_back(*camera.picture->second);
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[ga-author-between-drawn] " << p.tally.lastRefusal);
    const auto grey = [](const float v) {
        const auto b = static_cast<std::uint8_t>(std::lround(M::EncodeSrgb(v) * 255.0F));
        return R::Color8{b, b, b, 255};
    };
    // Away from the edge (FXAA leaves a flat area as it is): 1 - 0.8 on the left, 1 - 0.2 on the right.
    bool flat = true;
    for (std::uint32_t y = 0; y < 8; ++y) {
        for (const std::uint32_t x : {0U, 1U, 6U, 7U}) {
            const R::Color8 expected = grey(x < 4 ? 1.0F - 0.8F : 1.0F - 0.2F);
            if (!Within(p.At(x, y), expected, 1)) {
                flat = false;
                MESSAGE("pixel (" << x << ", " << y << ") is " << Text(p.At(x, y)) << ", " << Text(expected) << " wanted");
            }
        }
    }
    CHECK_MESSAGE(flat, "[ga-author-between] the author's pass turned round the curve's light, FXAA then the output pass took its result");
}

TEST_CASE("sdl_gpu msaa: a later camera's anti-aliased edge over an earlier camera's picture is its coverage of its colour, the rest what is under it") {
    {
        AaCase c(R::TargetSize{8, 8});
        R::ExtractedCamera later;
        later.picture = R::CameraPicture{c.Target(R::RenderTargetFormat::Rgba8Unorm), c.Target(R::RenderTargetFormat::Rgba8Unorm, 4), std::nullopt};
        later.depth = c.Target(R::RenderTargetFormat::Depth, 4);
        const Picture p = Overlaid(c, 8.0F, kDiagonal, later);
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[ga-over-msaa-drawn] " << p.tally.lastRefusal);
        int between = 0;
        CHECK_MESSAGE(AddsUp(p, between, "msaa"), "[ga-over-msaa] Msaa: each edge pixel red by its coverage, blue by the rest");
        CHECK_MESSAGE(between > 0, "[ga-over-msaa-edge] the edge's pixels are between");
    }
    {
        AaCase c(R::TargetSize{8, 8});
        R::ExtractedCamera later;
        later.hdr = true;
        later.tonemapping = R::Tonemapping::Method::None;
        later.picture =
            R::CameraPicture{c.Target(R::RenderTargetFormat::Rgba16Float), c.Target(R::RenderTargetFormat::Rgba16Float, 4), std::nullopt};
        later.depth = c.Target(R::RenderTargetFormat::Depth, 4);
        const Picture p = Overlaid(c, 8.0F, kDiagonal, later);
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[ga-over-hdr-drawn] " << p.tally.lastRefusal);
        int between = 0;
        CHECK_MESSAGE(AddsUp(p, between, "hdr"), "[ga-over-hdr] Hdr and Msaa: the output pass encodes the colour without its coverage, the bytes times it again");
        CHECK_MESSAGE(between > 0, "[ga-over-hdr-edge] the edge's pixels are between");
    }
    {
        // With a curve (Reinhard: red 1 is 0.5), the tonemapping pass runs before the output pass: an edge pixel's red is
        // its coverage of a covered pixel's.
        AaCase c(R::TargetSize{8, 8});
        R::ExtractedCamera later;
        later.hdr = true;
        later.tonemapping = R::Tonemapping::Method::Reinhard;
        later.picture =
            R::CameraPicture{c.Target(R::RenderTargetFormat::Rgba16Float), c.Target(R::RenderTargetFormat::Rgba16Float, 4), std::nullopt};
        later.depth = c.Target(R::RenderTargetFormat::Depth, 4);
        const Picture p = Overlaid(c, 8.0F, kDiagonal, later);
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[ga-over-hdr-curve-drawn] " << p.tally.lastRefusal);
        const auto full = static_cast<int>(std::lround(M::EncodeSrgb(0.5F) * 255.0F));
        R::Color8 reddest{};
        for (std::uint32_t y = 0; y < 8; ++y) {
            for (std::uint32_t x = 0; x < 8; ++x) reddest = p.At(x, y).r > reddest.r ? p.At(x, y) : reddest;
        }
        CHECK_MESSAGE(Within(reddest, R::Color8{static_cast<std::uint8_t>(full), 0, 0, 255}, 1), "[ga-over-hdr-curve-full] a covered pixel is the curve's red, " << Text(reddest));
        int between = 0;
        CHECK_MESSAGE(AddsUp(p, between, "hdr curve", full), "[ga-over-hdr-curve] the curve takes the colour without its coverage, the bytes times it again");
        CHECK_MESSAGE(between > 0, "[ga-over-hdr-curve-edge] the edge's pixels are between");
    }
    {
        AaCase c(R::TargetSize{16, 16});
        constexpr std::array<std::array<float, 2>, 3> kShallow{{{-1.0F, 2.3F}, {17.0F, 2.3F}, {-1.0F, 9.1F}}};
        R::ExtractedCamera later;
        later.fxaa = R::Fxaa{};
        later.picture = R::CameraPicture{c.Target(R::RenderTargetFormat::Rgba8Unorm), std::nullopt, std::nullopt};
        const Picture p = Overlaid(c, 16.0F, kShallow, later);
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[ga-over-fxaa-drawn] " << p.tally.lastRefusal);
        int between = 0;
        CHECK_MESSAGE(AddsUp(p, between, "fxaa"), "[ga-over-fxaa] Fxaa: its alpha filtered with its colour, red and blue add up");
        CHECK_MESSAGE(between > 0, "[ga-over-fxaa-edge] the edge's pixels are between");
    }
}

} // namespace GYO::Plugins::SDLGPU
