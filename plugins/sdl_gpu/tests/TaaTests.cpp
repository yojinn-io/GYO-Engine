// TAA on a GPU (render-pipeline D declaration 3.4, D3-5; label gpu, ctest sdl_gpu.taa). sdl_gpu's adapter draws
// RenderCommands and reads the main target back (GPUDevice::Capture). A camera's frames as camera_render and mesh_render
// make them: its histories by SyncCameraHistories, its scene drawn jittered (CameraTaa::jitteredClipFromWorld), its
// prepass with motion (PrepassOf), its TAA pass (CameraTaaPass), composed by render (ComposePasses). A still edge,
// frame by frame, against the tests' CPU reference of the same steps (TaaReference.hpp), on a camera of bytes and on a
// Hdr one, and its mean over the eight jitters against their coverage; the motion a moving triangle's prepass writes,
// read back through the tests' test_motion_bytes, against the CPU's; a reset frame against the same scene without TAA.
// Tags "[gt-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/CameraHistory.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/Taa.hpp"

#include "GPUDevice.hpp"
#include "TaaReference.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;

namespace {

constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kBlue{0, 0, 255, 255};
constexpr std::uint32_t kSize = 8;
constexpr std::uint64_t kCamera = 1;
// How far the diagonal's mean over eight frames may be from its jitters' coverage, in bytes: the history clipped to its
// neighbourhood's deviation keeps it off by a few (2 inside the picture on Metal and Lavapipe, as the CPU reference),
// more at its corners, whose neighbourhoods are clamped to the edge (8.6 on both).
constexpr int kCoverageTolerance = 10;

using Corners = std::array<std::array<float, 2>, 3>;
// The triangle whose long edge runs on the diagonal through the pixel centres of x == y (AntiAliasTests' kDiagonal).
constexpr Corners kDiagonal{{{0.0F, 0.0F}, {8.0F, 0.0F}, {0.0F, 8.0F}}};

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

std::string Text(const R::Color8 c) {
    return std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a);
}

int Off(const R::Color8 a, const R::Color8 b) {
    const auto d = [](const std::uint8_t x, const std::uint8_t y) { return std::abs(static_cast<int>(x) - static_cast<int>(y)); };
    return std::max({d(a.r, b.r), d(a.g, b.g), d(a.b, b.b), d(a.a, b.a)});
}

// The most two pictures differ by at a pixel, in bytes.
int MostOff(const Picture& a, const Picture& b) {
    int most = 0;
    for (std::uint32_t y = 0; y < kSize; ++y) {
        for (std::uint32_t x = 0; x < kSize; ++x) most = std::max(most, Off(a.At(x, y), b.At(x, y)));
    }
    return most;
}

// World x and y 0..8 to clip space, depth 0.5: a world unit is a pixel.
M::Matrix4 ClipFromWorld() {
    const float s = 2.0F / static_cast<float>(kSize);
    return M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({s, s, 1.0F}));
}

// A 3D pass of one unlit triangle of these corners placed by world, drawn by clipFromWorld.
R::Pass3D Triangle(const std::optional<R::TextureId> target, const std::optional<R::TextureId> depth, const M::Matrix4& clipFromWorld,
                   const Corners& corners, const R::Color8 colour, const M::Matrix4& world) {
    R::Pass3D pass;
    pass.target = target;
    pass.depth = depth;
    pass.clipFromWorld = clipFromWorld;
    for (const auto& corner : corners) pass.vertices.push_back({{corner[0], corner[1], 0.5F}, {0, 0, -1}, {0, 0}});
    pass.indices = {0, 1, 2};
    pass.instances.push_back(R::Instance3D{world, colour});
    R::Draw3D draw;
    draw.indexCount = 3;
    draw.instanceCount = 1;
    draw.material = Use(pass, UnlitOf(R::TextureId{}));
    pass.draws.push_back(draw);
    return pass;
}

// A camera on the main target, kSize by kSize, of this picture and depth.
R::ExtractedCamera CameraOn(const R::TextureId picture, const std::optional<R::TextureId> multisampled, const std::optional<R::TextureId> depth) {
    R::ExtractedCamera camera;
    camera.entity = kCamera;
    camera.is3d = true;
    camera.clear = kBlack;
    camera.picture = R::CameraPicture{picture, multisampled, std::nullopt};
    camera.depth = depth;
    camera.computed.viewport = C::Viewport{{0, 0}, {static_cast<int>(kSize), static_cast<int>(kSize)}};
    camera.view.clipFromWorld = ClipFromWorld();
    return camera;
}

// One case's camera on the shared device: its picture (linear light when hdr, else bytes), depth and motion, its
// histories and second picture, let go at its end.
struct TaaCase {
    bool hdr = false;
    R::TargetSize size{kSize, kSize};
    R::RenderTextures textures;
    std::vector<R::TextureId> live;
    R::CameraHistories histories;
    R::CameraPictures pictures;
    R::TextureId picture{};
    R::TextureId depth{};
    R::TextureId motion{};

    explicit TaaCase(const bool linear = false) : hdr(linear) {
        textures.SetMainSize(size);
        picture = Target(hdr ? R::RenderTargetFormat::Rgba16Float : R::RenderTargetFormat::Rgba8Unorm);
        depth = Target(R::RenderTargetFormat::Depth);
        motion = Target(R::RenderTargetFormat::Rg16Float);
        pictures.pictures.push_back(R::CameraPictures::Picture{R::CameraPictureNeed{kCamera, std::nullopt, hdr, 1}, R::CameraPicture{picture, std::nullopt, std::nullopt}});
    }
    R::TextureId Target(const R::RenderTargetFormat format, const std::uint32_t samples = 1) {
        return live.emplace_back(textures.CreateTarget(R::RenderTargetDesc{.size = size, .format = format, .samples = samples}));
    }
    Picture Capture(const R::RenderCommands& commands) {
        Picture captured;
        R::RenderFrameReceipt receipt;
        auto image = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), size, captured.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(image), (image ? std::string() : image.error().message));
        captured.image = std::move(*image);
        textures.EndFrame(commands, receipt);
        return captured;
    }

    struct Drawn {
        Picture picture;
        R::CameraTaa taa;
    };
    // A frame of the TAA camera: the triangle of corners placed by world, where it was the frame before by
    // previousWorld; the motion target read back onto the main target in place of the picture when readMotion.
    Drawn Frame(const bool reset, const Corners& corners, const R::Color8 colour, const M::Matrix4& world, const M::Matrix4& previousWorld,
                const bool readMotion = false) {
        R::CameraHistoryNeed need;
        need.camera = kCamera;
        need.taa = true;
        need.cut = reset;
        need.hdr = hdr;
        need.clipFromWorld = ClipFromWorld();
        need.clipFromView = ClipFromWorld();
        need.viewSize = {static_cast<float>(kSize), static_cast<float>(kSize)};
        const std::vector<R::SyncedCameraHistory> synced = R::SyncCameraHistories(std::span<const R::CameraHistoryNeed>(&need, 1), 1, textures, histories);
        REQUIRE((synced.size() == 1 && synced[0].taa.has_value()));
        const R::CameraTaa taas[1] = {*synced[0].taa};
        R::ExtractedCamera camera = CameraOn(picture, std::nullopt, depth);
        camera.prepass = true;
        camera.hdr = hdr;
        camera.tonemapping = R::Tonemapping::Method::None;  // its output pass encodes its light (no curve between)
        camera.history = synced[0].history;
        camera.taa = taas[0];
        camera.motion = motion;
        R::Pass3D scene = Triangle(R::PhaseTarget(camera, R::CameraPhase::Opaque), depth, taas[0].jitteredClipFromWorld, corners, colour, world);
        R::PreviousGeometry previous{scene.instances, scene.vertices};
        previous.instances[0].world = previousWorld;
        std::optional<R::PassDepth> prepass = R::PrepassOf(camera, scene, std::move(previous));
        REQUIRE(prepass.has_value());
        scene.clearDepth = false;
        R::CameraPasses passes;
        passes.byCamera.resize(1);
        passes.byCamera[0][R::CameraPhase::Prepass].push_back(std::move(*prepass));
        passes.byCamera[0][R::CameraPhase::Opaque].push_back(std::move(scene));
        std::optional<R::PassFullscreen> taa = R::CameraTaaPass(TestShaderNames(), camera, pictures, textures);
        REQUIRE(taa.has_value());
        passes.byCamera[0][R::CameraPhase::PostProcess].push_back(std::move(*taa));
        R::ExtractedCameras cameras;
        cameras.cameras = {camera};
        R::RenderCommands out;
        R::ComposePasses(cameras, passes, TestShaderNames(), out);
        if (readMotion) {
            R::PassFullscreen read;
            read.shader = TestShader("test_motion_bytes");
            read.inputs = {motion};
            out.passes.push_back(std::move(read));
        }
        return Drawn{Capture(out), taas[0]};
    }

    // The same camera without TAA (no histories, no prepass): the triangle drawn by its view, unjittered.
    Picture Plain(const Corners& corners, const R::Color8 colour) {
        const R::ExtractedCamera camera = CameraOn(picture, std::nullopt, depth);
        R::CameraPasses passes;
        passes.byCamera.resize(1);
        passes.byCamera[0][R::CameraPhase::Opaque].push_back(Triangle(R::PhaseTarget(camera, R::CameraPhase::Opaque), depth, ClipFromWorld(), corners, colour, M::Matrix4{}));
        R::ExtractedCameras cameras;
        cameras.cameras = {camera};
        R::RenderCommands out;
        R::ComposePasses(cameras, passes, TestShaderNames(), out);
        return Capture(out);
    }

    ~TaaCase() {
        static_cast<void>(R::SyncCameraHistories({}, 1, textures, histories));
        if (pictures.pictures[0].picture.second) textures.Release(*pictures.pictures[0].picture.second);
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), size, tally, receipt));
    }
};

// The point (x, y, z) through a matrix, divided by w: x and y in NDC.
std::array<float, 2> Ndc(const M::Matrix4& m, const float x, const float y, const float z) {
    const auto& v = m.values;
    const float cx = v[0] * x + v[4] * y + v[8] * z + v[12];
    const float cy = v[1] * x + v[5] * y + v[9] * z + v[13];
    const float cw = v[3] * x + v[7] * y + v[11] * z + v[15];
    return {cx / cw, cy / cw};
}

// test_motion_bytes' value at a pixel, in pixels.
std::array<float, 2> MotionAt(const Picture& p, const std::uint32_t x, const std::uint32_t y) {
    const R::Color8 c = p.At(x, y);
    const auto lane = [](const std::uint8_t high, const std::uint8_t low) { return static_cast<float>(high * 256 + low) / 4096.0F - 8.0F; };
    return {lane(c.r, c.g), lane(c.b, c.a)};
}

// The CPU reference's picture of this frame's scene: the triangle of corners (world, a unit a pixel) through the view
// the frame drew with, rasterized at the pixels' centres.
TaaReference::Image ReferenceScene(const Corners& corners, const R::Color8 colour, const M::Matrix4& clipFromWorld, const bool hdr) {
    std::array<TaaReference::Point, 3> screen{};
    for (std::size_t i = 0; i < 3; ++i) {
        const std::array<float, 2> ndc = Ndc(clipFromWorld, corners[i][0], corners[i][1], 0.5F);
        screen[i] = {(ndc[0] + 1.0F) * 0.5F * static_cast<float>(kSize), (1.0F - ndc[1]) * 0.5F * static_cast<float>(kSize)};
    }
    // Its colours as the picture holds them: bytes, or their light on a Hdr camera's.
    const auto held = [&](const std::uint8_t byte) { return hdr ? M::DecodeSrgb(byte / 255.0F) : byte / 255.0F; };
    const TaaReference::Colour front{held(colour.r), held(colour.g), held(colour.b), colour.a / 255.0F};
    const TaaReference::Colour back{held(kBlack.r), held(kBlack.g), held(kBlack.b), kBlack.a / 255.0F};
    return TaaReference::Rasterize(kSize, kSize, screen, front, back);
}

// The reference's pixel as the main target holds it: bytes as they are; a Hdr camera's light encoded by its output pass.
R::Color8 OnTarget(const TaaReference::Colour& c, const bool hdr) {
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    const auto lane = [&](const float v) { return byte(hdr ? M::EncodeSrgb(v) : v); };
    return R::Color8{lane(c[0]), lane(c[1]), lane(c[2]), byte(c[3])};
}

// A still edge on a camera (bytes, or Hdr), 32 frames from a reset, each against the CPU reference; the most a pixel is
// off it, and the diagonal pixels' red each frame.
struct StillRun {
    int mostOff = 0;
    std::vector<std::array<int, kSize>> diagonal;
    std::vector<std::array<int, kSize>> referenceDiagonal;
};
StillRun RunStill(const bool hdr) {
    TaaCase c(hdr);
    TaaReference::Taa reference(kSize, kSize, hdr);
    const M::Matrix4 still{};
    StillRun run;
    std::string table;
    for (int frame = 0; frame < 32; ++frame) {
        const TaaCase::Drawn drawn = c.Frame(frame == 0, kDiagonal, kRed, still, still);
        REQUIRE_MESSAGE((drawn.picture.tally.skippedDraws == 0), "[gt-drawn] frame " << frame << ": " << drawn.picture.tally.lastRefusal);
        const TaaReference::Image cpu = reference.Frame(ReferenceScene(kDiagonal, kRed, drawn.taa.jitteredClipFromWorld, hdr), frame == 0);
        int off = 0;
        for (std::uint32_t y = 0; y < kSize; ++y) {
            for (std::uint32_t x = 0; x < kSize; ++x) {
                const R::Color8 expected = OnTarget(cpu.Texel(static_cast<int>(x), static_cast<int>(y)), hdr);
                const int d = Off(drawn.picture.At(x, y), expected);
                if (d > 2) MESSAGE("frame " << frame + 1 << " pixel (" << x << ", " << y << ") is " << Text(drawn.picture.At(x, y)) << ", the CPU's " << Text(expected));
                off = std::max(off, d);
            }
        }
        run.mostOff = std::max(run.mostOff, off);
        table += std::to_string(frame + 1) + ":" + std::to_string(off) + " ";
        std::array<int, kSize> gpuRow{};
        std::array<int, kSize> cpuRow{};
        for (std::uint32_t i = 0; i < kSize; ++i) {
            gpuRow[i] = drawn.picture.At(i, i).r;
            cpuRow[i] = OnTarget(cpu.Texel(static_cast<int>(i), static_cast<int>(i)), hdr).r;
        }
        run.diagonal.push_back(gpuRow);
        run.referenceDiagonal.push_back(cpuRow);
    }
    const std::string camera = hdr ? "Hdr" : "bytes";
    std::string edge;
    for (std::size_t f = 0; f < run.diagonal.size(); ++f) edge += std::to_string(f + 1) + ":" + std::to_string(run.diagonal[f][3]) + "/" + std::to_string(run.referenceDiagonal[f][3]) + " ";
    MESSAGE(camera << ": the most a pixel is off the CPU reference each frame (N:bytes): " << table);
    MESSAGE(camera << ": edge pixel (3, 3)'s red each frame (N:GPU/CPU): " << edge);
    return run;
}

} // namespace

TEST_CASE("sdl_gpu taa: a still edge on a camera of bytes, frame by frame, is the CPU reference's within two; its last eight frames average their jitters' coverage") {
    const StillRun run = RunStill(false);
    CHECK_MESSAGE(run.mostOff <= 2, "[gt-reference] every pixel of every frame the CPU reference's (taa.wesl's steps), within two");
    // The eight jitters' samples inside the triangle at each diagonal pixel, over the eight frames' mean of its red (the
    // picture of bytes blends them as they are).
    std::string means;
    int mostOff = 0;
    for (std::uint32_t i = 0; i < kSize; ++i) {
        int covered = 0;
        for (std::size_t j = 0; j < R::kTaaJitter.size(); ++j) {
            const M::Matrix4 jittered = R::JitterProjection(ClipFromWorld(), R::kTaaJitter[j], {static_cast<float>(kSize), static_cast<float>(kSize)});
            covered += ReferenceScene(kDiagonal, kRed, jittered, false).Texel(static_cast<int>(i), static_cast<int>(i))[0] > 0.5F ? 1 : 0;
        }
        double sum = 0.0;
        for (std::size_t f = run.diagonal.size() - 8; f < run.diagonal.size(); ++f) sum += run.diagonal[f][i];
        const double mean = sum / 8.0;
        const double coverage = 255.0 * covered / static_cast<double>(R::kTaaJitter.size());
        means += "(" + std::to_string(i) + ", " + std::to_string(i) + ") " + std::to_string(mean) + " against " + std::to_string(coverage) + "; ";
        mostOff = std::max(mostOff, static_cast<int>(std::ceil(std::fabs(mean - coverage))));
    }
    MESSAGE("the diagonal's red over frames 25..32 against the jitters' coverage: " << means);
    CHECK_MESSAGE(mostOff <= kCoverageTolerance, "[gt-coverage] the diagonal's mean over the last eight frames within " << kCoverageTolerance << " of its coverage (off by " << mostOff << ")");
}

TEST_CASE("sdl_gpu taa: a still edge on a Hdr camera, frame by frame, is the CPU reference's within two") {
    const StillRun run = RunStill(true);
    CHECK_MESSAGE(run.mostOff <= 2, "[gt-reference-hdr] every pixel of every frame the CPU reference's (tonemapped, half floats), within two");
}

TEST_CASE("sdl_gpu taa: a moving triangle's prepass writes the motion the CPU gives, in pixels; elsewhere none") {
    TaaCase c;
    constexpr Corners kSmall{{{2.0F, 2.0F}, {5.0F, 2.0F}, {2.0F, 5.0F}}};
    const M::Matrix4 before = M::MakeTranslation({0.5F, 0.25F, 0.0F});
    const M::Matrix4 now = M::MakeTranslation({0.87F, 0.04F, 0.0F});
    static_cast<void>(c.Frame(true, kSmall, kRed, before, before));
    // The frame after the reset: jittered (kTaaJitter[1]), its motion by the unjittered views.
    const TaaCase::Drawn drawn = c.Frame(false, kSmall, kRed, now, before, true);
    REQUIRE_MESSAGE((drawn.picture.tally.skippedDraws == 0), "[gt-motion-drawn] " << drawn.picture.tally.lastRefusal);
    CHECK_MESSAGE((drawn.taa.jitter.x != 0.0F || drawn.taa.jitter.y != 0.0F), "a jittered frame");
    // The CPU's: a point of the triangle through this frame's and the frame before's world and view, NDC to uv to pixels.
    const M::Matrix4 clip = ClipFromWorld();
    const std::array<float, 2> a = Ndc(M::Multiply(clip, now), 3.0F, 3.0F, 0.5F);
    const std::array<float, 2> b = Ndc(M::Multiply(clip, before), 3.0F, 3.0F, 0.5F);
    const float expectedX = (a[0] - b[0]) * 0.5F * static_cast<float>(kSize);
    const float expectedY = (a[1] - b[1]) * -0.5F * static_cast<float>(kSize);
    MESSAGE("the CPU's motion: " << expectedX << ", " << expectedY << " pixels");
    int moving = 0;
    bool elsewhereNone = true;
    for (std::uint32_t y = 0; y < kSize; ++y) {
        for (std::uint32_t x = 0; x < kSize; ++x) {
            const std::array<float, 2> m = MotionAt(drawn.picture, x, y);
            if (std::fabs(m[0] - expectedX) <= 0.01F && std::fabs(m[1] - expectedY) <= 0.01F) {
                ++moving;
            } else if (std::fabs(m[0]) > 0.01F || std::fabs(m[1]) > 0.01F) {
                elsewhereNone = false;
                MESSAGE("pixel (" << x << ", " << y << ") motion " << m[0] << ", " << m[1]);
            }
        }
    }
    CHECK_MESSAGE(moving >= 3, "[gt-motion] the triangle's pixels: the CPU's motion within 0.01 pixel (" << moving << " pixels)");
    CHECK_MESSAGE(elsewhereNone, "[gt-motion-elsewhere] every other pixel: none (the target cleared)");
}

TEST_CASE("sdl_gpu taa: a reset frame's picture is its scene's without TAA, whatever its history holds") {
    TaaCase c;
    const M::Matrix4 still{};
    constexpr Corners kOther{{{8.0F, 8.0F}, {0.0F, 8.0F}, {8.0F, 0.0F}}};
    // A history of another picture: the other corner, blue.
    for (int frame = 0; frame < 4; ++frame) static_cast<void>(c.Frame(frame == 0, kOther, kBlue, still, still));
    const TaaCase::Drawn reset = c.Frame(true, kDiagonal, kRed, still, still);
    REQUIRE_MESSAGE(reset.picture.tally.skippedDraws == 0, "[gt-reset-drawn] " << reset.picture.tally.lastRefusal);
    CHECK_MESSAGE((reset.taa.reset && reset.taa.jitter.x == 0.0F && reset.taa.jitter.y == 0.0F), "a reset frame: jitter 0");
    const Picture plain = c.Plain(kDiagonal, kRed);
    for (std::uint32_t y = 0; y < kSize; ++y) {
        for (std::uint32_t x = 0; x < kSize; ++x) {
            if (Off(reset.picture.At(x, y), plain.At(x, y)) > 1) MESSAGE("pixel (" << x << ", " << y << ") is " << Text(reset.picture.At(x, y)) << ", without TAA " << Text(plain.At(x, y)));
        }
    }
    CHECK_MESSAGE(MostOff(reset.picture, plain) <= 1, "[gt-reset] the reset frame is the picture without TAA: no history in it");
    // The frame after blends the reset frame's history: still the red triangle, no blue.
    const TaaCase::Drawn after = c.Frame(false, kDiagonal, kRed, still, still);
    bool noBlue = true;
    for (std::uint32_t y = 0; y < kSize; ++y) {
        for (std::uint32_t x = 0; x < kSize; ++x) noBlue = noBlue && after.picture.At(x, y).b <= 1;
    }
    CHECK_MESSAGE(noBlue, "[gt-reset-history] the history the reset frame wrote is its own picture");
}

} // namespace GYO::Plugins::SDLGPU
