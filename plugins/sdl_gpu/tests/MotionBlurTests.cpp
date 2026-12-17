// Motion blur on a GPU (render-pipeline G declaration 2.4, G2-5; label gpu, ctest sdl_gpu.motion_blur). sdl_gpu's
// adapter draws RenderCommands and reads the main target back (GPUDevice::Capture). A camera's frame as camera_render
// makes it: its scene of planes facing it, some moved since the frame before, its prepass writing their motion
// (PrepassOf, the frame before's instances moved back), the scene on its picture and depth, its motion blur pass
// (CameraMotionBlurPass), composed by render (ComposePasses). Each picture against the tests' CPU reference
// (tests/common/render/MotionBlurReference.hpp), and, apart from it, a still scene and a cut's frame as the same scene
// drawn without motion blur. The target is 32 x 16, an orthographic camera of a world unit a pixel, so the planes' edges
// are on pixels' edges and a move of 4 pixels is a motion of 1/8 in uv (exact in the Rg16Float motion target). Tags
// "[gm-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/CameraHistory.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/MotionBlur.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"

#include "GPUDevice.hpp"
#include "MotionBlurReference.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace B = GYO::Test::MotionBlur;

namespace {

constexpr std::uint32_t kWidth = 32;
constexpr std::uint32_t kHeight = 16;
constexpr std::uint64_t kCamera = 1;
constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kYellow{255, 220, 0, 255};
constexpr R::Color8 kBlue{0, 40, 255, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};
// How far a pixel may be from the reference, in bytes (the GPU's bilinear weights and half floats against double).
constexpr int kTolerance = 2;
// The noise's frame of the cases (the camera's frames since its history started).
constexpr std::uint64_t kFrame = 5;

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

int Off(const R::Color8 a, const R::Color8 b) {
    const auto d = [](const std::uint8_t x, const std::uint8_t y) { return std::abs(static_cast<int>(x) - static_cast<int>(y)); };
    return std::max({d(a.r, b.r), d(a.g, b.g), d(a.b, b.b), d(a.a, b.a)});
}

std::string Text(const R::Color8 c) {
    return std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a);
}

// A rectangle of pixels [x0, x1) x [y0, y1) of the target, a plane facing the camera at view distance z, of a colour,
// moved right by moved and down by movedDown pixels since the frame before.
struct Plane {
    std::uint32_t x0, y0, x1, y1;
    float z;
    R::Color8 colour;
    float moved = 0.0F;
    float movedDown = 0.0F;
};

// A scene: its planes, nearest last drawn wins by depth; the camera's projection (its view the identity: it looks
// along +z from the origin).
struct Scene {
    std::vector<Plane> planes;
    M::Matrix4 projection{};
};

// The camera of the scenes: orthographic, its world unit a pixel (x right, y up), near 0.5, far 50.
M::Matrix4 Orthographic() { return M::MakeOrthographic(-16.0F, 16.0F, -8.0F, 8.0F, 0.5F, 50.0F); }

// A plane's corner (pixel x, y) in view space at its distance, through the projection's inverse.
M::Vec3 ViewPoint(const M::Matrix4& projection, const float px, const float py, const float z) {
    const float ndcX = px / static_cast<float>(kWidth) * 2.0F - 1.0F;
    const float ndcY = 1.0F - py / static_cast<float>(kHeight) * 2.0F;
    const auto& v = projection.values;
    // clip x = v[0] x + v[12], clip y = v[5] y + v[13], w = v[11] z + v[15] (the projections here: no other terms).
    const float w = v[11] * z + v[15];
    return {(ndcX * w - v[12]) / v[0], (ndcY * w - v[13]) / v[5], z};
}

// The scene's 3D pass: each plane two triangles, an unlit instance of its colour.
R::Pass3D ScenePass(const Scene& scene, const std::optional<R::TextureId> target, const R::TextureId depth) {
    R::Pass3D pass;
    pass.target = target;
    pass.depth = depth;
    pass.clipFromWorld = scene.projection;
    const std::uint32_t material = Use(pass, UnlitOf(R::TextureId{}));
    for (const Plane& plane : scene.planes) {
        const auto base = static_cast<std::uint32_t>(pass.vertices.size());
        for (const auto& [px, py] : {std::array<std::uint32_t, 2>{plane.x0, plane.y0}, std::array<std::uint32_t, 2>{plane.x1, plane.y0},
                                     std::array<std::uint32_t, 2>{plane.x1, plane.y1}, std::array<std::uint32_t, 2>{plane.x0, plane.y1}}) {
            pass.vertices.push_back({ViewPoint(scene.projection, static_cast<float>(px), static_cast<float>(py), plane.z), {0, 0, -1}, {0, 0}});
        }
        R::Draw3D draw;
        draw.indexOffset = static_cast<std::uint32_t>(pass.indices.size());
        draw.indexCount = 6;
        draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
        draw.instanceCount = 1;
        draw.material = material;
        for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
        pass.instances.push_back(R::Instance3D{M::Matrix4{}, plane.colour});
        pass.draws.push_back(draw);
    }
    return pass;
}

// The reference's picture of the scene (the nearest plane at each pixel's centre, else the clear, black), its depths
// (1 where none) and its motions (the nearest plane's move in uv; none where none).
struct ReferenceScene {
    B::Image picture{kWidth, kHeight};
    B::Depths depths{kWidth, kHeight, std::vector<double>(static_cast<std::size_t>(kWidth) * kHeight, 1.0)};
    B::Motions motions{kWidth, kHeight, std::vector<std::array<float, 2>>(static_cast<std::size_t>(kWidth) * kHeight, {0.0F, 0.0F})};
};
ReferenceScene Rasterize(const Scene& scene, const bool hdr) {
    ReferenceScene out;
    const auto held = [&](const std::uint8_t byte) { return hdr ? static_cast<double>(M::DecodeSrgb(byte / 255.0F)) : byte / 255.0; };
    const auto& v = scene.projection.values;
    for (std::uint32_t y = 0; y < kHeight; ++y) {
        for (std::uint32_t x = 0; x < kWidth; ++x) {
            double nearest = 2.0;
            out.picture.At(x, y) = B::Rgba{0.0, 0.0, 0.0, 1.0};
            for (const Plane& plane : scene.planes) {
                if (x < plane.x0 || x >= plane.x1 || y < plane.y0 || y >= plane.y1) continue;
                const double depth = (v[10] * plane.z + v[14]) / (v[11] * plane.z + v[15]);
                if (depth >= nearest) continue;
                nearest = depth;
                out.picture.At(x, y) = B::Rgba{held(plane.colour.r), held(plane.colour.g), held(plane.colour.b), plane.colour.a / 255.0};
                out.motions.values[static_cast<std::size_t>(y) * kWidth + x] = {plane.moved / static_cast<float>(kWidth), plane.movedDown / static_cast<float>(kHeight)};
            }
            if (nearest <= 1.0) out.depths.values[static_cast<std::size_t>(y) * kWidth + x] = static_cast<float>(nearest);
        }
    }
    return out;
}

// The reference's pixel as the main target holds it: bytes as they are; a Hdr camera's light encoded by its output
// pass (its scenes here opaque).
R::Color8 OnTarget(const B::Rgba& c, const bool hdr) {
    const auto byte = [](const double v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0)); };
    const auto lane = [&](const double v) { return byte(hdr ? static_cast<double>(M::EncodeSrgb(static_cast<float>(v))) : v); };
    return R::Color8{lane(c[0]), lane(c[1]), lane(c[2]), byte(c[3])};
}

// One case's camera on the shared device: its picture (linear light when hdr, else bytes), depth and motion target, its
// second picture, let go at its end.
struct BlurCase {
    bool hdr = false;
    R::TargetSize size{kWidth, kHeight};
    R::RenderTextures textures;
    std::vector<R::TextureId> live;
    R::CameraPictures pictures;
    R::TextureId picture{};
    R::TextureId depth{};
    R::TextureId motion{};

    explicit BlurCase(const bool linear) : hdr(linear) {
        textures.SetMainSize(size);
        picture = live.emplace_back(textures.CreateTarget(R::PictureDescOf(R::CameraPictureNeed{kCamera, std::nullopt, hdr, 1})));
        depth = live.emplace_back(textures.CreateTarget(R::RenderTargetDesc{.size = size, .format = R::RenderTargetFormat::Depth}));
        motion = live.emplace_back(
            textures.CreateTarget(R::RenderTargetDesc{.size = size, .format = R::RenderTargetFormat::Rg16Float, .filter = R::TextureFilter::Nearest}));
        pictures.pictures.push_back(R::CameraPictures::Picture{R::CameraPictureNeed{kCamera, std::nullopt, hdr, 1}, R::CameraPicture{picture, std::nullopt, std::nullopt}});
    }

    // The scene drawn by the camera, its prepass writing each plane's motion; with its motion blur when blur is given (none
    // on a reset: CameraMotionBlurPass).
    Picture Draw(const Scene& scene, const std::optional<R::MotionBlur>& blur, const bool reset = false) {
        R::ExtractedCamera camera;
        camera.entity = kCamera;
        camera.is3d = true;
        camera.hdr = hdr;
        camera.tonemapping = R::Tonemapping::Method::None;  // its output pass encodes its light (no curve between)
        camera.clear = kBlack;
        camera.picture = R::CameraPicture{picture, std::nullopt, std::nullopt};
        camera.depth = depth;
        camera.prepass = true;
        camera.motion = motion;
        camera.computed.viewport = C::Viewport{{0, 0}, {static_cast<int>(kWidth), static_cast<int>(kHeight)}};
        camera.computed.clipFromView = scene.projection;
        camera.view.clipFromWorld = scene.projection;
        R::CameraHistory history;
        history.reset = reset;
        history.frame = reset ? 0 : kFrame;
        history.previousClipFromWorld = scene.projection;
        camera.history = history;
        camera.motionBlur = blur;
        R::Pass3D pass = ScenePass(scene, R::PhaseTarget(camera, R::CameraPhase::Opaque), depth);
        R::PreviousGeometry previous{pass.instances, pass.vertices};
        for (std::size_t i = 0; i < scene.planes.size(); ++i) previous.instances[i].world = M::MakeTranslation(M::Vec3{-scene.planes[i].moved, scene.planes[i].movedDown, 0.0F});
        std::optional<R::PassDepth> prepass = R::PrepassOf(camera, pass, std::move(previous));
        REQUIRE(prepass.has_value());
        pass.clearDepth = false;
        R::CameraPasses passes;
        passes.byCamera.resize(1);
        passes.byCamera[0][R::CameraPhase::Prepass].push_back(std::move(*prepass));
        passes.byCamera[0][R::CameraPhase::Opaque].push_back(std::move(pass));
        std::optional<R::PassFullscreen> blurPass = R::CameraMotionBlurPass(TestShaderNames(), camera, pictures, textures);
        CHECK_MESSAGE(blurPass.has_value() == (blur.has_value() && !reset), "[gm-pass] a pass with MotionBlur, none on a reset");
        if (blurPass) passes.byCamera[0][R::CameraPhase::PostProcess].push_back(std::move(*blurPass));
        R::ExtractedCameras cameras;
        cameras.cameras = {camera};
        R::RenderCommands out;
        R::ComposePasses(cameras, passes, TestShaderNames(), out);
        Picture captured;
        R::RenderFrameReceipt receipt;
        auto image = Device().Capture(textures.Pending(), {}, out, TestShaderNames(), size, captured.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(image), (image ? std::string() : image.error().message));
        captured.image = std::move(*image);
        textures.EndFrame(out, receipt);
        REQUIRE_MESSAGE(captured.tally.skippedDraws == 0, "[gm-drawn] " << captured.tally.lastRefusal);
        return captured;
    }

    ~BlurCase() {
        if (pictures.pictures[0].picture.second) textures.Release(*pictures.pictures[0].picture.second);
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), size, tally, receipt));
    }
};

// The most a GPU picture is off the reference's, and where.
struct Compared {
    int most = 0;
    std::string where;
};
Compared Compare(const Picture& gpu, const B::Image& reference, const bool hdr) {
    Compared c;
    for (std::uint32_t y = 0; y < kHeight; ++y) {
        for (std::uint32_t x = 0; x < kWidth; ++x) {
            const R::Color8 want = OnTarget(reference.At(x, y), hdr);
            const int off = Off(gpu.At(x, y), want);
            if (off > c.most) {
                c.most = off;
                c.where = "(" + std::to_string(x) + ", " + std::to_string(y) + ") gpu " + Text(gpu.At(x, y)) + " reference " + Text(want);
            }
        }
    }
    return c;
}

// The most two GPU pictures differ by over the pixels where in(x, y) holds.
template <class Where>
int MostOffWhere(const Picture& a, const Picture& b, Where in) {
    int most = 0;
    for (std::uint32_t y = 0; y < kHeight; ++y) {
        for (std::uint32_t x = 0; x < kWidth; ++x) {
            if (in(x, y)) most = std::max(most, Off(a.At(x, y), b.At(x, y)));
        }
    }
    return most;
}

bool Everywhere(const std::uint32_t, const std::uint32_t) { return true; }

// The reference of a scene's motion blur on a camera's picture (bytes rounded to bytes first).
B::Image Expected(const Scene& scene, const bool hdr, const R::MotionBlur& blur) {
    const ReferenceScene ref = Rasterize(scene, hdr);
    return B::Apply(hdr ? ref.picture : GYO::Test::DepthOfField::AsBytes(ref.picture), ref.motions, ref.depths, blur.shutterAngle, blur.samples, static_cast<std::uint32_t>(kFrame));
}

// On the clear (no plane: depth 1, the sky), a still white stripe, a red square (z 5) with a blue stripe on it, both
// moved right 4 pixels, and a small yellow one moved half a pixel (under a pixel: as it is). The blue stripe is what
// the square's own far samples land on (kept or not by its speed).
Scene MovingSquare() {
    Scene scene;
    scene.projection = Orthographic();
    scene.planes = {{24, 0, 26, kHeight, 19.5F, kWhite}, {8, 4, 16, 12, 5.0F, kRed, 4.0F}, {11, 4, 12, 12, 4.9F, kBlue, 4.0F},
                    {1, 1, 5, 3, 5.0F, kYellow, 0.5F}};
    return scene;
}

} // namespace

TEST_CASE("sdl_gpu motion blur: a still scene is drawn as without motion blur") {
    BlurCase c(false);
    Scene scene = MovingSquare();
    for (Plane& plane : scene.planes) plane.moved = 0.0F;
    const Picture plain = c.Draw(scene, std::nullopt);
    const Picture blurred = c.Draw(scene, R::MotionBlur{0.5F, 3});
    CHECK_MESSAGE(MostOffWhere(blurred, plain, Everywhere) == 0, "[gm-still] nothing moved: every pixel as without motion blur (+-0)");
}

TEST_CASE("sdl_gpu motion blur: a square moving right over the sky is blurred along its motion as the reference; samples 1 (shutter 0.5) and 3 (1.5), bytes and Hdr") {
    for (const bool hdr : {false, true}) {
        for (const R::MotionBlur blur : {R::MotionBlur{0.5F, 1}, R::MotionBlur{1.5F, 3}}) {
            CAPTURE(hdr);
            CAPTURE(blur.samples);
            BlurCase c(hdr);
            const Scene scene = MovingSquare();
            const Picture plain = c.Draw(scene, std::nullopt);
            const Picture blurred = c.Draw(scene, blur);
            CHECK_MESSAGE(MostOffWhere(blurred, plain, [](const std::uint32_t x, const std::uint32_t y) { return x >= 8 && x < 16 && y >= 4 && y < 12; }) > 20,
                          "[gm-blurred] the square's edges along its motion blurred");
            CHECK_MESSAGE(MostOffWhere(blurred, plain, [](const std::uint32_t x, const std::uint32_t) { return x >= 20; }) == 0,
                          "[gm-background-still] the still background as it was (+-0)");
            const Compared compared = Compare(blurred, Expected(scene, hdr, blur), hdr);
            CHECK_MESSAGE(compared.most <= kTolerance, "[gm-reference] each pixel within " << kTolerance << " of the reference; most " << compared.most << " at "
                                                                                             << compared.where);
        }
    }
}

TEST_CASE("sdl_gpu motion blur: a still square in front of a moving background is not bled into; the background beside it as the reference") {
    BlurCase c(false);
    Scene scene;
    scene.projection = Orthographic();
    // A white stripe on the left edge: the samples off the picture left out.
    scene.planes = {{0, 0, kWidth, kHeight, 20.0F, kBlue, 4.0F}, {0, 0, 2, kHeight, 19.5F, kWhite, 4.0F}, {20, 0, 22, kHeight, 19.5F, kWhite, 4.0F},
                    {12, 4, 18, 12, 2.0F, kYellow}};
    const R::MotionBlur blur{1.0F, 3};
    const Picture plain = c.Draw(scene, std::nullopt);
    const Picture blurred = c.Draw(scene, blur);
    CHECK_MESSAGE(MostOffWhere(blurred, plain, [](const std::uint32_t x, const std::uint32_t y) { return x >= 12 && x < 18 && y >= 4 && y < 12; }) == 0,
                  "[gm-foreground-still] the still square as it was (+-0): the moving background does not bleed over it");
    const Compared compared = Compare(blurred, Expected(scene, false, blur), false);
    CHECK_MESSAGE(compared.most <= kTolerance, "[gm-foreground-reference] each pixel within " << kTolerance << " of the reference; most " << compared.most << " at "
                                                                                                << compared.where);
}

TEST_CASE("sdl_gpu motion blur: a square moving down in front of a background moving right: neither takes the other's samples (their motions unlike), as the reference") {
    BlurCase c(false);
    Scene scene;
    scene.projection = Orthographic();
    scene.planes = {{0, 0, kWidth, kHeight, 20.0F, kBlue, 4.0F}, {20, 0, 22, kHeight, 19.5F, kWhite, 4.0F}, {12, 4, 18, 12, 2.0F, kYellow, 0.0F, 4.0F}};
    const R::MotionBlur blur{1.0F, 3};
    const Compared compared = Compare(c.Draw(scene, blur), Expected(scene, false, blur), false);
    CHECK_MESSAGE(compared.most <= kTolerance, "[gm-unlike-reference] each pixel within " << kTolerance << " of the reference; most " << compared.most << " at "
                                                                                             << compared.where);
}

TEST_CASE("sdl_gpu motion blur: the frame a camera's history starts (a cut) is drawn as without motion blur") {
    BlurCase c(false);
    const Scene scene = MovingSquare();
    const Picture plain = c.Draw(scene, std::nullopt);
    const Picture cut = c.Draw(scene, R::MotionBlur{1.0F, 3}, true);
    CHECK_MESSAGE(MostOffWhere(cut, plain, Everywhere) == 0, "[gm-reset] its history starts: no motion blur (+-0)");
}

} // namespace GYO::Plugins::SDLGPU
