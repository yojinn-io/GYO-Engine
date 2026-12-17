// Depth of field on a GPU (render-pipeline G declaration 1.3, G1-4; label gpu, ctest sdl_gpu.dof). sdl_gpu's adapter
// draws RenderCommands and reads the main target back (GPUDevice::Capture). A camera's frame as camera_render makes it:
// its scene of planes facing it at two distances on its picture and depth, its depth of field passes
// (CameraDepthOfFieldPasses, the Bokeh auxiliary target from a RenderTargetCache), composed by render (ComposePasses).
// Each picture against the tests' CPU reference (tests/common/render/DepthOfFieldReference.hpp), and, apart from it, the
// plane in focus as the same scene drawn without depth of field and a transparent picture's background left transparent.
// The target is 24 x 16: the circle of confusion is in pixels of its height. Tags "[gd-...]" are the mutants'
// expectations.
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
#include "engine/render/Compose.hpp"
#include "engine/render/DepthOfField.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"

#include "DepthOfFieldReference.hpp"
#include "GPUDevice.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace D = GYO::Test::DepthOfField;

namespace {

constexpr std::uint32_t kWidth = 24;
constexpr std::uint32_t kHeight = 16;
constexpr std::uint64_t kCamera = 1;
constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kYellow{255, 220, 0, 255};
constexpr R::Color8 kBlue{0, 40, 255, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};
constexpr R::Color8 kClear{0, 0, 0, 0};
// How far a pixel may be from the reference, in bytes (the GPU's bilinear weights and half floats against double).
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

// A rectangle of pixels [x0, x1) x [y0, y1) of the target, a plane facing the camera at view distance z, of a colour.
struct Plane {
    std::uint32_t x0, y0, x1, y1;
    float z;
    R::Color8 colour;
};

// A scene: its planes, nearest last drawn wins by depth; the camera's projection (its view the identity: it looks
// along +z from the origin).
struct Scene {
    std::vector<Plane> planes;
    M::Matrix4 projection{};
};

// The perspective camera of the scenes: a vertical field of view of 90 degrees, near 0.5, far 50.
M::Matrix4 Perspective() { return M::MakePerspective(1.5707963F, static_cast<float>(kWidth) / static_cast<float>(kHeight), 0.5F, 50.0F); }
// An orthographic one whose world unit is a pixel, near 0.5, far 50.
M::Matrix4 Orthographic() { return M::MakeOrthographic(-12.0F, 12.0F, -8.0F, 8.0F, 0.5F, 50.0F); }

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

// The reference's picture of the scene (the nearest plane at each pixel's centre, else the clear) and its depths
// (the projection's depth of that plane; 1 where none).
struct ReferenceScene {
    D::Image picture{kWidth, kHeight};
    D::Depths depths{kWidth, kHeight, std::vector<double>(static_cast<std::size_t>(kWidth) * kHeight, 1.0)};
};
ReferenceScene Rasterize(const Scene& scene, const bool hdr, const R::Color8 clear) {
    ReferenceScene out;
    const auto held = [&](const std::uint8_t byte) { return hdr ? static_cast<double>(M::DecodeSrgb(byte / 255.0F)) : byte / 255.0; };
    const auto colourOf = [&](const R::Color8 c) { return D::Rgba{held(c.r), held(c.g), held(c.b), c.a / 255.0}; };
    const auto& v = scene.projection.values;
    for (std::uint32_t y = 0; y < kHeight; ++y) {
        for (std::uint32_t x = 0; x < kWidth; ++x) {
            double nearest = 2.0;
            D::Rgba colour = colourOf(clear);
            for (const Plane& plane : scene.planes) {
                if (x < plane.x0 || x >= plane.x1 || y < plane.y0 || y >= plane.y1) continue;
                const double depth = (v[10] * plane.z + v[14]) / (v[11] * plane.z + v[15]);
                if (depth < nearest) {
                    nearest = depth;
                    colour = colourOf(plane.colour);
                }
            }
            out.picture.At(x, y) = colour;
            if (nearest <= 1.0) out.depths.values[static_cast<std::size_t>(y) * kWidth + x] = static_cast<float>(nearest);
        }
    }
    return out;
}

// The reference's pixel as the main target holds it: bytes as they are; a Hdr camera's light encoded by its output
// pass (its scenes here opaque).
R::Color8 OnTarget(const D::Rgba& c, const bool hdr) {
    const auto byte = [](const double v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0)); };
    const auto lane = [&](const double v) { return byte(hdr ? static_cast<double>(M::EncodeSrgb(static_cast<float>(v))) : v); };
    return R::Color8{lane(c[0]), lane(c[1]), lane(c[2]), byte(c[3])};
}

// The reference's lens of a DepthOfField on the scene's projection: the view's height from the field of view (90
// degrees) or the orthographic area (16), not from the matrix.
D::Lens LensOf(const R::DepthOfField& dof, const Scene& scene, const bool orthographic) {
    D::Lens lens;
    lens.focalDistance = dof.focalDistance;
    const double viewHeight = orthographic ? 16.0 : D::PerspectiveViewHeight(dof.focalDistance, 1.5707963267948966);
    lens.cocScale = D::CocScale(dof.sensorHeight, dof.apertureFStops, viewHeight);
    lens.maxCoc = dof.maxCircleOfConfusionDiameter;
    lens.maxDepth = dof.maxDepth;
    lens.orthographic = orthographic;
    lens.clipFromView = scene.projection;
    return lens;
}

// One case's camera on the shared device: its picture (linear light when hdr, else bytes) and depth, its second
// picture and the cache's targets, let go at its end.
struct DofCase {
    bool hdr = false;
    R::TargetSize size{kWidth, kHeight};
    R::RenderTextures textures;
    std::vector<R::TextureId> live;
    R::CameraPictures pictures;
    R::RenderTargetCache cache;
    R::TextureId picture{};
    R::TextureId depth{};

    explicit DofCase(const bool linear) : hdr(linear) {
        textures.SetMainSize(size);
        picture = live.emplace_back(textures.CreateTarget(R::PictureDescOf(R::CameraPictureNeed{kCamera, std::nullopt, hdr, 1})));
        depth = live.emplace_back(textures.CreateTarget(R::RenderTargetDesc{.size = size, .format = R::RenderTargetFormat::Depth}));
        pictures.pictures.push_back(R::CameraPictures::Picture{R::CameraPictureNeed{kCamera, std::nullopt, hdr, 1}, R::CameraPicture{picture, std::nullopt, std::nullopt}});
    }

    // The scene drawn by the camera, with its depth of field when dof is given; its picture cleared to clear.
    Picture Draw(const Scene& scene, const std::optional<R::DepthOfField>& dof, const R::Color8 clear = kBlack) {
        R::ExtractedCamera camera;
        camera.entity = kCamera;
        camera.is3d = true;
        camera.hdr = hdr;
        camera.tonemapping = R::Tonemapping::Method::None;  // its output pass encodes its light (no curve between)
        camera.clear = clear;
        camera.picture = R::CameraPicture{picture, std::nullopt, std::nullopt};
        camera.depth = depth;
        camera.computed.viewport = C::Viewport{{0, 0}, {static_cast<int>(kWidth), static_cast<int>(kHeight)}};
        camera.computed.clipFromView = scene.projection;
        camera.view.clipFromWorld = scene.projection;
        if (dof) camera.depthOfField = R::ViewDepthOfFieldOf(*dof, scene.projection);
        R::CameraPasses passes;
        passes.byCamera.resize(1);
        passes.byCamera[0][R::CameraPhase::Opaque].push_back(ScenePass(scene, R::PhaseTarget(camera, R::CameraPhase::Opaque), depth));
        for (R::PassFullscreen& pass : R::CameraDepthOfFieldPasses(TestShaderNames(), camera, pictures, textures, cache)) {
            passes.byCamera[0][R::CameraPhase::PostProcess].push_back(std::move(pass));
        }
        if (dof) REQUIRE_MESSAGE(passes.byCamera[0][R::CameraPhase::PostProcess].size() == 2, "[gd-passes] two passes");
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
        cache.EndFrame(textures);
        REQUIRE_MESSAGE(captured.tally.skippedDraws == 0, "[gd-drawn] " << captured.tally.lastRefusal);
        return captured;
    }

    ~DofCase() {
        for (std::uint32_t frame = 0; frame < R::kCachedTargetFrames; ++frame) cache.EndFrame(textures);
        if (pictures.pictures[0].picture.second) textures.Release(*pictures.pictures[0].picture.second);
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), size, tally, receipt));
    }
};

// The near (z 2) and far (z 20) planes: a red near plane on the left with a yellow square in it, the far one blue with a
// white stripe on it.
Scene TwoPlanes(const M::Matrix4& projection) {
    Scene scene;
    scene.projection = projection;
    scene.planes = {{0, 0, kWidth, kHeight, 20.0F, kBlue}, {15, 0, 18, kHeight, 19.5F, kWhite}, {0, 0, 8, kHeight, 2.0F, kRed}, {2, 4, 5, 8, 1.95F, kYellow}};
    return scene;
}

// The most a GPU picture is off the reference's, and where.
struct Compared {
    int most = 0;
    std::string where;
};
Compared Compare(const Picture& gpu, const D::Image& reference, const bool hdr) {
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

// A lens whose circle is a few pixels across at the far plane when focused on the near one: a sensor of 1, f/0.5 (not
// physical: a 16 pixel high picture needs a strong blur to show).
R::DepthOfField StrongLens(const float focalDistance, const R::DepthOfField::Mode mode = R::DepthOfField::Mode::Gaussian) {
    R::DepthOfField dof;
    dof.mode = mode;
    dof.focalDistance = focalDistance;
    dof.sensorHeight = 1.0F;
    dof.apertureFStops = 0.5F;
    return dof;
}

bool OnNearPlane(const std::uint32_t x, const std::uint32_t) { return x < 8; }
bool OnFarPlane(const std::uint32_t x, const std::uint32_t) { return x >= 8; }

} // namespace

TEST_CASE("sdl_gpu dof: Gaussian focused on the near plane: the near plane as drawn without it, the far blurred as the reference; bytes and Hdr") {
    for (const bool hdr : {false, true}) {
        CAPTURE(hdr);
        DofCase c(hdr);
        const Scene scene = TwoPlanes(Perspective());
        const R::DepthOfField dof = StrongLens(2.0F);
        const Picture plain = c.Draw(scene, std::nullopt);
        const Picture blurred = c.Draw(scene, dof);
        CHECK_MESSAGE(MostOffWhere(blurred, plain, OnNearPlane) == 0, "[gd-gaussian-focus-unchanged] the plane in focus: as without depth of field (+-0)");
        CHECK_MESSAGE(MostOffWhere(blurred, plain, OnFarPlane) > 20, "[gd-gaussian-blurred] the far plane's edges blurred");
        const ReferenceScene ref = Rasterize(scene, hdr, kBlack);
        const Compared compared = Compare(blurred, D::Apply(ref.picture, ref.depths, LensOf(dof, scene, false), false, !hdr), hdr);
        CHECK_MESSAGE(compared.most <= kTolerance, "[gd-gaussian-reference] each pixel within " << kTolerance << " of the reference; most " << compared.most << " at "
                                                                                              << compared.where);
    }
}

TEST_CASE("sdl_gpu dof: Gaussian focused on the far plane: the far plane as drawn without it, the near blurred as the reference") {
    DofCase c(false);
    const Scene scene = TwoPlanes(Perspective());
    const R::DepthOfField dof = StrongLens(20.0F);
    const Picture plain = c.Draw(scene, std::nullopt);
    const Picture blurred = c.Draw(scene, dof);
    const auto farFromNear = [](const std::uint32_t x, const std::uint32_t y) { return OnFarPlane(x, y) && !(x >= 15 && x < 18); };
    CHECK_MESSAGE(MostOffWhere(blurred, plain, farFromNear) <= 1, "[gd-far-focus-unchanged] the far plane, in focus: as without (its stripe's circle under a pixel)");
    CHECK_MESSAGE(MostOffWhere(blurred, plain, OnNearPlane) > 20, "[gd-far-focus-blurred] the near plane's edges blurred");
    const ReferenceScene ref = Rasterize(scene, false, kBlack);
    const Compared compared = Compare(blurred, D::Apply(ref.picture, ref.depths, LensOf(dof, scene, false), false, true), false);
    CHECK_MESSAGE(compared.most <= kTolerance, "[gd-far-focus-reference] most " << compared.most << " at " << compared.where);
}

TEST_CASE("sdl_gpu dof: Bokeh: the plane in focus as drawn without it, the other blurred as the reference; bytes and Hdr") {
    for (const bool hdr : {false, true}) {
        CAPTURE(hdr);
        DofCase c(hdr);
        const Scene scene = TwoPlanes(Perspective());
        const R::DepthOfField dof = StrongLens(2.0F, R::DepthOfField::Mode::Bokeh);
        const Picture plain = c.Draw(scene, std::nullopt);
        const Picture blurred = c.Draw(scene, dof);
        CHECK_MESSAGE(MostOffWhere(blurred, plain, OnNearPlane) == 0, "[gd-bokeh-focus-unchanged] the plane in focus: as without (+-0)");
        const ReferenceScene ref = Rasterize(scene, hdr, kBlack);
        const Compared compared = Compare(blurred, D::Apply(ref.picture, ref.depths, LensOf(dof, scene, false), true, !hdr), hdr);
        CHECK_MESSAGE(compared.most <= kTolerance, "[gd-bokeh-reference] most " << compared.most << " at " << compared.where);
    }
}

TEST_CASE("sdl_gpu dof: maxDepth and maxCircleOfConfusionDiameter bound the far plane's blur as the reference") {
    DofCase c(false);
    const Scene scene = TwoPlanes(Perspective());
    R::DepthOfField nearer = StrongLens(2.0F);
    nearer.maxDepth = 10.0F;
    R::DepthOfField smaller = StrongLens(2.0F);
    smaller.maxCircleOfConfusionDiameter = 2.5F;
    const ReferenceScene ref = Rasterize(scene, false, kBlack);
    const Compared byDepth = Compare(c.Draw(scene, nearer), D::Apply(ref.picture, ref.depths, LensOf(nearer, scene, false), false, true), false);
    CHECK_MESSAGE(byDepth.most <= kTolerance, "[gd-max-depth] the far plane taken at 10: most " << byDepth.most << " at " << byDepth.where);
    const Compared byCircle = Compare(c.Draw(scene, smaller), D::Apply(ref.picture, ref.depths, LensOf(smaller, scene, false), false, true), false);
    CHECK_MESSAGE(byCircle.most <= kTolerance, "[gd-max-coc] the circle at most 2.5 pixels: most " << byCircle.most << " at " << byCircle.where);
}

TEST_CASE("sdl_gpu dof: an orthographic camera's circle grows with the distance from the focal plane alone, as the reference") {
    DofCase c(false);
    const Scene scene = TwoPlanes(Orthographic());
    const R::DepthOfField dof = StrongLens(2.0F);
    const Picture plain = c.Draw(scene, std::nullopt);
    const Picture blurred = c.Draw(scene, dof);
    CHECK_MESSAGE(MostOffWhere(blurred, plain, OnNearPlane) == 0, "[gd-orthographic-focus-unchanged] the plane in focus: as without");
    const ReferenceScene ref = Rasterize(scene, false, kBlack);
    const Compared compared = Compare(blurred, D::Apply(ref.picture, ref.depths, LensOf(dof, scene, true), false, true), false);
    CHECK_MESSAGE(compared.most <= kTolerance, "[gd-orthographic] most " << compared.most << " at " << compared.where);
}

TEST_CASE("sdl_gpu dof: a transparent picture's coverage is blurred with its colour; its background stays transparent") {
    DofCase c(false);
    Scene scene = TwoPlanes(Perspective());
    scene.planes = {{0, 0, 8, kHeight, 2.0F, kRed}, {2, 4, 5, 8, 1.95F, kYellow}};
    const R::DepthOfField dof = StrongLens(20.0F);
    const Picture blurred = c.Draw(scene, dof, kClear);
    CHECK_MESSAGE((blurred.At(20, 8).a == 0 && blurred.At(12, 2).a == 0), "[gd-alpha] the background far from the plane: still transparent (Bevy writes 1)");
    CHECK_MESSAGE((blurred.At(7, 8).a > 0 && blurred.At(7, 8).a < 255),
                  "[gd-alpha-edge] the plane's last column, blurred by its own circle over the transparent background: part covered");
    const ReferenceScene ref = Rasterize(scene, false, kClear);
    const Compared compared = Compare(blurred, D::Apply(ref.picture, ref.depths, LensOf(dof, scene, false), false, true), false);
    CHECK_MESSAGE(compared.most <= kTolerance, "[gd-alpha-reference] most " << compared.most << " at " << compared.where);
}

} // namespace GYO::Plugins::SDLGPU
