// Full-screen and depth-only passes on a GPU (render-pipeline declaration section 14, A2; label gpu, ctest sdl_gpu.phases
// and sdl_gpu.unwritten). sdl_gpu's adapter draws RenderCommands on an 8 by 8 picture and reads it back
// (GPUDevice::Capture), each pixel compared with its colour; the full-screen passes' shaders are the tests' own
// (shaders/, processed as a game's shaders, TestShaders.hpp). Tags "[gf-...]", "[gd-...]", "[gn-...]" and "[gt-unwritten-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/math/geometry/Plane.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/transform/Transform.hpp"

#include "TestMaterials.hpp"
#include "GPUDevice.hpp"
#include "FrameDraws.hpp"
#include "RenderContracts.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
using GYO::Engine::Math::Rect;

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::Color8 kBlue{0, 0, 255, 255};
constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};
constexpr R::Color8 kYellow{255, 255, 0, 255};
constexpr R::Color8 kCyan{0, 255, 255, 255};

// One device for every case, carrying the tests' own shaders.
G::GPUDevice& Device() {
    static std::unique_ptr<G::GPUDevice> device = [] {
        auto made = G::GPUDevice::Create(nullptr, true);  // SDL's validation on
        REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : std::string(G::ToString(made.error().code)) + ": " + made.error().message));
        return std::move(*made);
    }();
    return *device;
}

void Quad(R::Pass2D& pass, const Rect r, const R::Color8 colour, const R::TextureId texture = {}) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    pass.vertices.push_back({{r.x, r.y}, {0.0F, 0.0F}, colour});
    pass.vertices.push_back({{r.x + r.width, r.y}, {1.0F, 0.0F}, colour});
    pass.vertices.push_back({{r.x + r.width, r.y + r.height}, {1.0F, 1.0F}, colour});
    pass.vertices.push_back({{r.x, r.y + r.height}, {0.0F, 1.0F}, colour});
    const auto first = static_cast<std::uint32_t>(pass.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
    pass.draws.push_back(R::Draw2D{texture, R::BlendMode::Opaque, std::nullopt, first, 6, 0});
}

R::Pass2D On(const std::optional<R::TextureId> target, const R::Color8 clear) {
    R::Pass2D pass;
    pass.target = target;
    pass.clear = clear;
    return pass;
}

// A rectangle of clip space (y up) at depth z, one instance, in a Pass3D or a PassDepth.
template <class Pass>
void ClipQuad(Pass& pass, const float x0, const float x1, const float z, const R::Color8 colour = kWhite) {
    pass.vertices = {{{x0, -1, z}, {}, {}}, {{x1, -1, z}, {}, {}}, {{x1, 1, z}, {}, {}}, {{x0, 1, z}, {}, {}}};
    pass.indices = {0, 1, 2, 0, 2, 3};
    pass.instances.push_back(R::Instance3D{{}, colour});
    // One draw of the pass's own six indices and its one instance (a Draw3D, of the white texture's unlit material, or
    // a MeshDraw).
    pass.draws.emplace_back();
    pass.draws.back().indexCount = 6;
    pass.draws.back().instanceCount = 1;
    if constexpr (std::is_same_v<Pass, R::Pass3D>) pass.draws.back().material = Use(pass, UnlitOf(R::TextureId{}));
}

R::PassFullscreen Fullscreen(const std::optional<R::TextureId> target, const R::ShaderId shader, std::vector<R::TextureId> inputs,
                             std::vector<float> lanes = {}) {
    R::PassFullscreen pass;
    pass.target = target;
    pass.shader = shader;
    pass.inputs = std::move(inputs);
    pass.parameters.resize(lanes.size() * sizeof(float));
    if (!lanes.empty()) std::memcpy(pass.parameters.data(), lanes.data(), pass.parameters.size());
    return pass;
}

struct Picture {
    G::CapturedImage image;
    G::FrameTally tally;
    // What the backend got done (render-pipeline declaration 14.13).
    R::RenderFrameReceipt receipt;
    [[nodiscard]] R::Color8 At(const std::uint32_t x, const std::uint32_t y) const {
        const std::size_t i = (static_cast<std::size_t>(y) * image.size.width + x) * 4;
        return R::Color8{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
    }
    [[nodiscard]] bool All(const std::uint32_t x0, const std::uint32_t y0, const std::uint32_t x1, const std::uint32_t y1,
                           const R::Color8 colour) const {
        for (std::uint32_t y = y0; y < y1; ++y) {
            for (std::uint32_t x = x0; x < x1; ++x) {
                if (!(At(x, y) == colour)) {
                    MESSAGE("pixel (" << x << ", " << y << ") is " << int(At(x, y).r) << "," << int(At(x, y).g) << "," << int(At(x, y).b)
                                      << "," << int(At(x, y).a));
                    return false;
                }
            }
        }
        return true;
    }
    // Every pixel's red channel of [x0, x1) x [y0, y1) is within one step of red.
    [[nodiscard]] bool Red(const std::uint32_t x0, const std::uint32_t y0, const std::uint32_t x1, const std::uint32_t y1, const int red) const {
        for (std::uint32_t y = y0; y < y1; ++y) {
            for (std::uint32_t x = x0; x < x1; ++x) {
                if (std::abs(static_cast<int>(At(x, y).r) - red) > 1) {
                    MESSAGE("pixel (" << x << ", " << y << ") has red " << int(At(x, y).r) << ", not " << red);
                    return false;
                }
            }
        }
        return true;
    }
};

// One case's textures on the shared device, let go at its end (as Pass2DTests' TargetCase).
struct PhaseCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    R::TextureId Target(const R::RenderTargetDesc& desc) { return live.emplace_back(textures.CreateTarget(desc)); }
    Picture Frame(const R::RenderCommands& commands) {
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), kSize, picture.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
        picture.image = std::move(*captured);
        // As render_world's Cleanup: the frame ends with the backend's receipt (kept in the picture as it was written).
        picture.receipt = receipt;
        textures.EndFrame(commands, receipt);
        return picture;
    }
    ~PhaseCase() {
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

R::RenderTargetDesc Fixed(const R::RenderTargetFormat format = R::RenderTargetFormat::Rgba8Unorm) {
    return R::RenderTargetDesc{kSize, format, R::TextureFilter::Nearest};
}

} // namespace

TEST_CASE("sdl_gpu phases: two full-screen passes in a chain: the first inverts a target, the second shifts the result") {
    PhaseCase c;
    const R::TextureId source = c.Target(Fixed());
    const R::TextureId inverted = c.Target(Fixed());
    R::RenderCommands commands;
    // The source: red over x 0..2 of the top half, blue elsewhere.
    R::Pass2D into = On(source, kBlue);
    Quad(into, Rect{0, 0, 2, 4}, kRed);
    commands.passes.push_back(std::move(into));
    // Inverted: red is cyan, blue is yellow. Then onto the main target, moved right by 2 pixels (0.25 in uv): a pixel
    // at x shows x - 2 (the left edge repeated).
    commands.passes.push_back(Fullscreen(inverted, TestShader("test_invert"), {source}));
    commands.passes.push_back(Fullscreen(std::nullopt, TestShader("test_shift"), {inverted}, {0.25F, 0.0F, 0.0F, 0.0F}));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE(p.tally.skippedDraws == 0, "[gf-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE(p.All(0, 0, 4, 4, kCyan), "[gf-chain] the inverted red, shifted right by 2 pixels, still at the top");
    CHECK_MESSAGE((p.All(4, 0, 8, 4, kYellow) && p.All(0, 4, 8, 8, kYellow)), "[gf-chain] the inverted blue around it");
    // The backend's receipt (render-pipeline declaration 14.13): both targets made at their sizes and drawn on.
    const auto applied = p.receipt.AppliedSizes();
    const auto drawn = p.receipt.DrawnTargets();
    const auto appliedAt = [&](const R::TextureId id) {
        return std::count_if(applied.begin(), applied.end(), [&](const R::TextureTargetSize& a) { return a.id == id && a.size == kSize; }) == 1;
    };
    const auto drawnOn = [&](const R::TextureId id) { return std::count(drawn.begin(), drawn.end(), id) == 1; };
    CHECK_MESSAGE((applied.size() == 2 && appliedAt(source) && appliedAt(inverted) && drawn.size() == 2 && drawnOn(source) && drawnOn(inverted)),
                  "[gd-receipt] the receipt holds the two targets' sizes applied and the two targets drawn on");
    CHECK_MESSAGE((c.textures.HasPicture(source) && c.textures.HasPicture(inverted) && c.textures.Pending().empty()),
                  "[gd-receipt-applied] so both have a picture, and no size is asked for again");

    // The next frame retains the inverted target (no pass draws on it): its last picture is sampled.
    R::RenderCommands next;
    next.retained.push_back(inverted);
    next.passes.push_back(Fullscreen(std::nullopt, TestShader("test_shift"), {inverted}, {0.0F, 0.0F, 0.0F, 0.0F}));
    const Picture q = c.Frame(next);
    CHECK_MESSAGE((q.All(0, 0, 2, 4, kCyan) && q.All(2, 0, 8, 4, kYellow) && q.All(0, 4, 8, 8, kYellow)),
                  "[gf-reused-sampled] the inverted picture of the last frame, not moved");

    // One full-screen pass reading what a 2D pass drew (the chain's two passes would turn a wrong uv round twice): the
    // source's red is at the top, so uv runs down the target as a 2D pass's does. The source is reused.
    R::RenderCommands once;
    once.retained.push_back(source);
    once.passes.push_back(Fullscreen(std::nullopt, TestShader("test_invert"), {source}));
    const Picture r = c.Frame(once);
    CHECK_MESSAGE((r.All(0, 0, 2, 4, kCyan) && r.All(0, 4, 2, 8, kYellow)), "[gf-uv-down] uv (0, 0) is the target's top-left");
}

TEST_CASE("sdl_gpu phases: a pass that does not clear draws over a retained target: the last frame's picture stays where it draws nothing") {
    PhaseCase c;
    const R::TextureId target = c.Target(Fixed());
    R::RenderCommands drew;
    drew.passes.push_back(On(target, kRed));
    static_cast<void>(c.Frame(drew));
    // The next frame: a camera that does not clear draws on the target's left half, then the main picture samples it.
    R::RenderCommands next;
    next.retained.push_back(target);
    R::Pass2D over;
    over.target = target;
    Quad(over, Rect{0, 0, 4, 8}, kCyan);
    next.passes.push_back(std::move(over));
    R::Pass2D sampling = On(std::nullopt, kBlue);
    Quad(sampling, Rect{0, 0, 8, 8}, kWhite, target);
    next.passes.push_back(std::move(sampling));
    CHECK_MESSAGE(!R::FirstUnwrittenRead(next, c.textures).has_value(), "[gf-retained-over-written] a retained target is one to sample");
    const Picture p = c.Frame(next);
    REQUIRE_MESSAGE((p.tally.skippedDraws == 0 && p.tally.unmappedPasses == 0), p.tally.lastRefusal);
    CHECK_MESSAGE(p.All(0, 0, 4, 8, kCyan), "[gf-retained-over-new] what this frame drew over it");
    CHECK_MESSAGE(p.All(4, 0, 8, 8, kRed), "[gf-retained-over-kept] beside it the last frame's picture");
}

TEST_CASE("sdl_gpu phases: a full-screen pass whose shader the device does not carry draws nothing and is counted") {
    PhaseCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    commands.passes.push_back(Fullscreen(std::nullopt, TestShaderNames().Named("no_such.frag"), {}));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.All(0, 0, 8, 8, kBlue)), "[gf-unknown-counted] nothing drawn, one skipped draw");
}

TEST_CASE("sdl_gpu phases: a depth-only pass writes a Depth target; a 3D pass tests against it; a 2D pass samples it") {
    PhaseCase c;
    const R::TextureId depth = c.Target(Fixed(R::RenderTargetFormat::Depth));
    const R::TextureId colour = c.Target(Fixed());
    R::RenderCommands commands;
    // The prepass: the left half of clip space at depth 0.25; the rest stays at the clear, 1.
    R::PassDepth prepass;
    prepass.target = depth;
    ClipQuad(prepass, -1.0F, 0.0F, 0.25F);
    commands.passes.push_back(std::move(prepass));
    // The scene: a yellow quad over clip x -1..0.5 (pixels 0..6) at depth 0.5, tested against the prepass's depth (kept,
    // not cleared) and writing its own.
    commands.passes.push_back(On(colour, kBlue));
    R::Pass3D scene;
    scene.target = colour;
    scene.depth = depth;
    scene.clearDepth = false;
    ClipQuad(scene, -1.0F, 0.5F, 0.5F, kYellow);
    commands.passes.push_back(std::move(scene));
    // The main target: the scene above, the depth below (its first channel as red).
    R::Pass2D main = On(std::nullopt, kWhite);
    Quad(main, Rect{0, 0, 8, 4}, kWhite, colour);
    Quad(main, Rect{0, 4, 8, 4}, kWhite, depth);
    commands.passes.push_back(std::move(main));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE((p.tally.refusedAsks == 0 && p.tally.skippedDraws == 0 && p.tally.unmappedPasses == 0), "[gd-made] " << p.tally.lastRefusal);
    CHECK_MESSAGE(p.All(0, 0, 4, 4, kBlue), "[gd-tested] the scene's quad behind the prepass's depth is hidden");
    CHECK_MESSAGE((p.All(4, 0, 6, 4, kYellow) && p.All(6, 0, 8, 4, kBlue)), "[gd-tested-in-front] and drawn where the prepass left the clear");
    CHECK_MESSAGE(p.Red(0, 4, 4, 8, 64), "[gd-sampled] the depth the prepass wrote, 0.25 (64 of 255)");
    CHECK_MESSAGE(p.Red(4, 4, 6, 8, 128), "[gd-sampled-scene] the depth the 3D pass wrote into it, 0.5");
    CHECK_MESSAGE(p.Red(6, 4, 8, 8, 255), "[gd-sampled-clear] the cleared depth, 1");

    // A 3D pass whose draw samples the depth target it tests and writes reads and writes one texture at once: skipped.
    R::RenderCommands loop;
    R::Pass3D own;
    own.target = colour;
    own.depth = depth;
    ClipQuad(own, -1.0F, 1.0F, 0.5F);
    own.draws.back().material = Use(own, UnlitOf(depth));
    loop.passes.push_back(std::move(own));
    const Picture q = c.Frame(loop);
    CHECK_MESSAGE(q.tally.skippedDraws == 1, "[gd-own-depth-skipped] the draw sampling its pass's depth target is skipped and counted");
}

TEST_CASE("sdl_gpu phases: a wall between the eye and a camera's nearClipPlane does not hide what stands past the plane; without the plane it does") {
    PhaseCase c;
    const R::TextureId depth = c.Target(Fixed(R::RenderTargetFormat::Depth));
    // Across the whole view, at a distance along it.
    const auto wall = [](const std::uint64_t entity, const float z, const R::Color8 colour) {
        R::Extracted3dItem item;
        item.entity = entity;
        item.color = colour;
        item.vertices = {{{-9, -9, z}, {}, {}}, {{9, -9, z}, {}, {}}, {{9, 9, z}, {}, {}}, {{-9, 9, z}, {}, {}}};
        item.indices = {0, 1, 2, 0, 2, 3};
        return item;
    };
    const std::vector<R::Extracted3dItem> walls{wall(1, 2.0F, kRed), wall(2, 6.0F, kCyan)};
    // A floor 1 below the eye, from before the eye to far past every plane, and a wall at its end.
    R::Extracted3dItem ground = wall(1, 0.0F, kYellow);
    ground.vertices = {{{-90, -1, 0.5F}, {}, {}}, {{90, -1, 0.5F}, {}, {}}, {{90, -1, 90}, {}, {}}, {{-90, -1, 90}, {}, {}}};
    R::Extracted3dItem end = wall(2, 90.0F, kCyan);
    for (R::Vertex3D& v : end.vertices) v.position = {v.position.x * 20.0F, v.position.y * 20.0F, v.position.z};
    const std::vector<R::Extracted3dItem> floor{ground, end};
    const std::vector<R::ExtractedMaterial> materials{UnlitOf(R::TextureId{})};
    // The passes render makes of a camera at the origin along +Z, a quarter turn of view.
    const auto seen = [&](const std::vector<R::Extracted3dItem>& items, const std::optional<M::Plane>& nearPlane, const float nearClip, const bool withPrepass) {
        const C::TargetSize size{{static_cast<int>(kSize.width), static_cast<int>(kSize.height)}, 1.0F};
        C::PerspectiveProjection perspective;
        perspective.verticalFov = M::Pi / 2.0F;
        perspective.nearClip = nearClip;
        perspective.nearClipPlane = nearPlane;
        R::ExtractedCamera camera;
        camera.computed = C::Compute(C::Camera{}, C::Projection{perspective}, &size);
        camera.view = C::ViewOf(camera.computed, GYO::Engine::Transform::GlobalTransform{});
        camera.is3d = true;
        if (withPrepass) {
            camera.prepass = true;
            camera.depth = depth;
        }
        std::optional<R::Pass3D> pass = R::Queue3d(camera, items, materials, {});
        REQUIRE((pass.has_value() && pass->draws.size() == 2));
        R::RenderCommands commands;
        commands.passes.push_back(On(std::nullopt, kBlue));
        if (withPrepass) {
            std::optional<R::PassDepth> prepass = R::PrepassOf(camera, *pass);
            REQUIRE((prepass.has_value() && prepass->draws.size() == 2));
            commands.passes.push_back(std::move(*prepass));
            pass->clearDepth = false;
        }
        commands.passes.push_back(std::move(*pass));
        const Picture picture = c.Frame(commands);
        REQUIRE_MESSAGE(picture.tally.skippedDraws == 0, picture.tally.lastRefusal);
        return picture;
    };
    const M::Plane square = M::MakePlane(M::Vec3{0.0F, 0.0F, 4.0F}, M::Vec3{0.0F, 0.0F, 1.0F});
    const M::Plane slanted = M::MakePlane(M::Vec3{0.0F, 0.0F, 4.0F}, M::Vec3{0.28F, 0.0F, 0.96F});
    for (const bool withPrepass : {false, true}) {
        CAPTURE(withPrepass);
        CHECK_MESSAGE(seen(walls, square, 0.1F, withPrepass).All(0, 0, 8, 8, kCyan), "[gn-square] a plane square to the view");
        CHECK_MESSAGE(seen(walls, slanted, 0.1F, withPrepass).All(0, 0, 8, 8, kCyan), "[gn-slanted] a slanted plane");
        CHECK_MESSAGE(seen(walls, std::nullopt, 0.1F, withPrepass).All(0, 0, 8, 8, kRed), "[gn-none] no plane: the wall hides it");
        CHECK_MESSAGE(seen(walls, std::nullopt, 4.0F, withPrepass).All(0, 0, 8, 8, kRed), "[gn-ordinary-clamps] a wall before an ordinary near plane is drawn at it");
        // Of a mesh across the plane only the part past it is left. Row 4's middle meets the floor 8 away, row 5's 2.7.
        const Picture whole = seen(floor, std::nullopt, 0.1F, withPrepass);
        CHECK_MESSAGE((whole.All(0, 0, 8, 4, kCyan) && whole.All(0, 4, 8, 8, kYellow)), "[gn-across-control] the floor from below the eye to the wall at its end");
        const Picture cut = seen(floor, square, 0.1F, withPrepass);
        CHECK_MESSAGE((cut.All(0, 0, 8, 4, kCyan) && cut.All(0, 4, 8, 5, kYellow)), "[gn-across-kept] the floor past the plane stays");
        CHECK_MESSAGE(cut.All(0, 5, 8, 8, kCyan), "[gn-across-cut] before it the floor is gone: the wall behind shows");
    }
}

TEST_CASE("sdl_gpu phases: a 3D pass on the main target, its depth target following the main target at the data side's size, the picture another: draws skipped, counted") {
    PhaseCase c;
    // The data side's window is 16 x 16 a frame before the window's picture (8 x 8) is.
    c.textures.SetMainSize(R::TargetSize{16, 16});
    const R::TextureId depth = c.Target(R::RenderTargetDesc{R::FollowTarget{}, R::RenderTargetFormat::Depth});
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D scene;
    scene.depth = depth;
    ClipQuad(scene, -1.0F, 1.0F, 0.5F, kYellow);
    commands.passes.push_back(std::move(scene));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.All(0, 0, 8, 8, kBlue)), "[gd-depth-size-skipped] its draws skipped and counted, not a Programmer Error");
}

TEST_CASE("sdl_gpu phases: a target the program drew on whose frame the GPU did not get: retaining it is no error, its sampling skipped and counted") {
    PhaseCase c;
    const R::TextureId target = c.Target(Fixed());
    // The first frame: its size applied; the program drew on it, the GPU did not get that (as a frame whose upload or
    // submission failed: the backend's receipt has the size, no drawing).
    R::RenderCommands drew;
    drew.passes.push_back(On(target, kRed));
    R::RenderFrameReceipt receipt;
    G::FrameTally tally;
    REQUIRE(static_cast<bool>(Device().Capture(c.textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt)));
    c.textures.EndFrame(drew, receipt);
    REQUIRE((c.textures.WasDrawn(target) && !c.textures.HasPicture(target)));
    // The next frame retains it and samples it.
    R::RenderCommands next;
    next.retained.push_back(target);
    R::Pass2D sampling = On(std::nullopt, kBlue);
    Quad(sampling, Rect{0, 0, 8, 8}, kWhite, target);
    next.passes.push_back(std::move(sampling));
    CHECK_MESSAGE(!R::FirstUnwrittenRead(next, c.textures).has_value(), "[gd-unconfirmed-no-error] the program drew on it: no Programmer Error");
    const Picture p = c.Frame(next);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.All(0, 0, 8, 8, kBlue)), "[gd-unconfirmed-skipped] the draw sampling a picture the GPU does not have: skipped, counted");
}

TEST_CASE("sdl_gpu phases: a target asked to be made again (render asks again whole for one whose size was not applied) keeps its texture and picture") {
    PhaseCase c;
    const R::TextureId target = c.Target(Fixed());
    R::RenderCommands drew;
    drew.passes.push_back(On(target, kRed));
    static_cast<void>(c.Frame(drew));
    // The next frame's asks hold its making again (the backend has it), and a pass samples what it kept.
    const std::vector<R::TextureOp> again{R::TextureTargetCreate{target, Fixed()}};
    R::RenderCommands next;
    next.retained.push_back(target);
    R::Pass2D sampling = On(std::nullopt, kBlue);
    Quad(sampling, Rect{0, 0, 8, 8}, kWhite, target);
    next.passes.push_back(std::move(sampling));
    Picture p;
    auto captured = Device().Capture(again, {}, next, TestShaderNames(), kSize, p.tally, p.receipt);
    REQUIRE(static_cast<bool>(captured));
    p.image = std::move(*captured);
    CHECK_MESSAGE((p.tally.skippedDraws == 0 && p.tally.unmappedPasses == 0 && p.All(0, 0, 8, 8, kRed)),
                  "[gd-target-made-again-kept] making a target it has is nothing to do: the picture is sampled");
}

TEST_CASE("sdl_gpu frame draws: a frame's drawings are the receipt's, and a target's picture, only once the frame is handed to the GPU") {
    // No GPU: the adapter's account of one frame (FrameDraws.hpp).
    G::FrameDraws draws;
    CHECK_MESSAGE((draws.Begin(1, 0, false) && !draws.Begin(1, 0, false)), "[gd-draws-first-clears] a target without a picture: its first pass of the frame clears it, the next keeps it");
    CHECK_MESSAGE(!draws.Begin(2, 0, true), "[gd-draws-picture-kept] a target with a picture is kept");
    CHECK_MESSAGE((draws.Begin(4, 0, false) && draws.Begin(4, 1, false) && !draws.Begin(4, 1, false) && !draws.Begin(4, 2, true)),
                  "[gd-draws-layer-clears] an array's layers apart: a layer this frame has not drawn on, without a picture, is cleared by its first pass");
    CHECK_MESSAGE((draws.Drew(1) && draws.Drew(2) && !draws.Drew(3)), "[gd-draws-drew] what this frame drew on may be sampled");
    // Not handed to the GPU: forgotten, nothing in the receipt.
    R::RenderFrameReceipt receipt;
    draws.Clear();
    CHECK_MESSAGE((!draws.Drew(1) && receipt.Empty() && draws.Begin(1, 0, false) && draws.Begin(4, 1, false)),
                  "[gd-draws-not-handed] a frame not handed leaves nothing: the next one clears again");
    // Handed: in the receipt, given back for the picture, and cleared.
    const std::vector<G::FrameDraws::Layer> committed = draws.Commit(receipt);
    CHECK_MESSAGE((committed == std::vector<G::FrameDraws::Layer>{{1, 0}, {4, 1}} && receipt.DrawnTargets().size() == 2 && receipt.DrawnTargets()[0] == R::TextureId{1} &&
                   receipt.DrawnTargets()[1] == R::TextureId{4} && !draws.Drew(1)),
                  "[gd-draws-committed] handed: each target in the receipt, each layer given back, cleared");
}

TEST_CASE("sdl_gpu contracts: a frame whose sampled target is drawn this frame, then retained, passes the backend's checks") {
    // No GPU: the checks are the frame's data (RP-3; a 3D pass's depth target of its target's size).
    R::RenderTextures textures;
    const R::TextureId target = textures.CreateTarget(Fixed());
    R::RenderCommands drawn;
    drawn.passes.push_back(On(target, kBlue));
    R::Pass2D main = On(std::nullopt, kWhite);
    Quad(main, Rect{0, 0, 8, 8}, kWhite, target);
    drawn.passes.push_back(main);
    G::RequireRenderContracts(drawn, textures);
    // The backend's receipt of that frame: its size applied, drawn on.
    R::RenderFrameReceipt receipt;
    receipt.RecordApplied(target, *textures.SizeOf(target));
    receipt.RecordDrawn(target);
    textures.EndFrame(drawn, receipt);
    R::RenderCommands retained;
    retained.retained.push_back(target);
    retained.passes.push_back(std::move(main));
    G::RequireRenderContracts(retained, textures);
    CHECK_MESSAGE(textures.HasPicture(target), "[gt-contracts-kept] the target drawn on the frame before keeps its picture");
}

TEST_CASE("sdl_gpu unwritten: sampling a render target neither drawn on nor retained with a picture this frame is a Programmer Error (RP-3)" * doctest::skip()) {
    // The assertion fails in what the backend checks before it draws: the handler tells it and ends the process (ctest
    // sdl_gpu.unwritten passes on the tag). No GPU: the check is the frame's data.
    GYO::Engine::Base::SetAssertionHandler([](const GYO::Engine::Base::AssertionFailure& failure) {
        std::printf("[gt-unwritten-asserted] %s\n", failure.expression);
        std::fflush(stdout);
        std::_Exit(0);
    });
    R::RenderTextures textures;
    const R::TextureId target = textures.CreateTarget(Fixed());
    R::RenderCommands commands;
    R::Pass2D main = On(std::nullopt, kWhite);
    Quad(main, Rect{0, 0, 8, 8}, kWhite, target);
    commands.passes.push_back(std::move(main));
    // Retained, but it has no picture (made and never drawn on): nothing stands for this frame's.
    commands.retained.push_back(target);
    G::RequireRenderContracts(commands, textures);
    GYO::Engine::Base::SetAssertionHandler(nullptr);
    FAIL("[gt-unwritten-not-asserted] the target neither drawn on nor retained with a picture was sampled without a Programmer Error");
}

} // namespace GYO::Plugins::SDLGPU
