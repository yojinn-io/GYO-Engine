// The prepass and SSAO on a GPU (C declaration 5.4; Design Invariants RD-28, RD-2; label gpu, ctest sdl_gpu.ssao).
// sdl_gpu's adapter draws a 32 by 32 picture and reads it back (GPUDevice::Capture). The world: a camera at the origin
// looking along +Z (render's perspective, a quarter turn of view), a floor at y -1 from z 0.5 to 8 facing up and a wall
// at z 3 up to y 2 facing the camera (nothing drawn above it); their corner runs across the picture. A depth-only pass with a normal target draws the
// prepass, render's SsaoPasses the three compute passes, and full-screen passes put what is to be judged on the
// picture: two depths compared texel by texel (test_depth_equal: white where they differ), a target copied (copy.frag).
// Tags "[ss-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/transform/Transform.hpp"

#include "GPUDevice.hpp"
#include "TestMaterials.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace C = GYO::Engine::Camera;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

constexpr R::TargetSize kSize{32, 32};
constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};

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
    // The pixels whose red is above threshold.
    [[nodiscard]] std::size_t RedAbove(const std::uint8_t threshold) const {
        std::size_t count = 0;
        for (std::uint32_t row = 0; row < image.size.height; ++row) {
            for (std::uint32_t x = 0; x < image.size.width; ++x) count += At(x, row).r > threshold ? 1 : 0;
        }
        return count;
    }
};

// The camera: at the origin looking along +Z, perspective (a quarter turn of view: a point at height y and depth z is
// at y / z of the picture's half height above its middle); on the whole picture or a viewport of it, turned by turn.
R::ExtractedCamera Camera(const std::optional<C::Viewport>& viewport = std::nullopt, const M::Matrix4& turn = M::Matrix4{},
                          const std::optional<M::Plane>& nearPlane = std::nullopt) {
    const C::TargetSize size{{static_cast<int>(kSize.width), static_cast<int>(kSize.height)}, 1.0F};
    C::PerspectiveProjection perspective;
    perspective.verticalFov = 3.14159265F / 2.0F;
    perspective.nearClipPlane = nearPlane;
    C::Camera settings;
    settings.viewport = viewport;
    R::ExtractedCamera camera;
    camera.entity = 1;
    camera.computed = C::Compute(settings, C::Projection{perspective}, &size);
    camera.view = C::ViewOf(camera.computed, T::GlobalTransform{turn});
    camera.is3d = true;
    return camera;
}

// The picture's row of a point straight ahead at height y and depth z (row 0 at the top), inside the picture.
std::uint32_t RowOf(const float y, const float z) {
    const auto row = static_cast<std::uint32_t>((1.0F - y / z) * 0.5F * static_cast<float>(kSize.height));
    REQUIRE(row < kSize.height);
    return row;
}

// A quad of four corners with a normal: its vertices and indices appended to g, its draw's range returned.
template <class Draw>
Draw QuadOf(R::MeshGeometry& g, const std::array<M::Vec3, 4>& corners, const M::Vec3 normal, const M::Matrix4& world = M::Matrix4{}) {
    const auto base = static_cast<std::uint32_t>(g.vertices.size());
    for (const M::Vec3& corner : corners) g.vertices.push_back({corner, normal, {0, 0}, {}});
    Draw draw;
    draw.indexOffset = static_cast<std::uint32_t>(g.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) g.indices.push_back(base + i);
    draw.indexCount = 6;
    draw.instanceOffset = static_cast<std::uint32_t>(g.instances.size());
    draw.instanceCount = 1;
    g.instances.push_back(R::Instance3D{world, kWhite, 0});
    return draw;
}

// A quad in front of the wall whose world turns, scales and moves it (no factor a power of two): a vertex stage that
// multiplied the world into the clip from world first would round its depth differently (with the identity world of
// the floor and wall it would not).
template <class Draw>
void Turned(R::MeshGeometry& g, std::vector<Draw>& draws) {
    const M::Matrix4 world = M::Multiply(M::MakeTranslation({0.3F, 0.2F, 2.1F}),
                                         M::Multiply(M::MakeRotationY(0.61F), M::Multiply(M::MakeRotationX(0.47F), M::MakeScale({0.7F, 0.9F, 1.3F}))));
    draws.push_back(QuadOf<Draw>(g, {M::Vec3{-1, -1, 0}, M::Vec3{1, -1, 0}, M::Vec3{1, 1, 0}, M::Vec3{-1, 1, 0}}, M::Vec3{0, 0, -1}, world));
}

// The floor (y -1, facing up) and the wall (z 3, facing the camera), wall moved along z by wallShift.
template <class Draw>
void FloorAndWall(R::MeshGeometry& g, std::vector<Draw>& draws, const float wallShift = 0.0F, const M::Matrix4& world = M::Matrix4{}) {
    draws.push_back(QuadOf<Draw>(g, {M::Vec3{-8, -1, 0.5F}, M::Vec3{8, -1, 0.5F}, M::Vec3{8, -1, 8}, M::Vec3{-8, -1, 8}}, M::Vec3{0, 1, 0}, world));
    const float z = 3.0F + wallShift;
    draws.push_back(QuadOf<Draw>(g, {M::Vec3{-8, -1, z}, M::Vec3{8, -1, z}, M::Vec3{8, 2, z}, M::Vec3{-8, 2, z}}, M::Vec3{0, 0, -1}, world));
}

R::PassFullscreen Fullscreen(const R::ShaderId shader, std::vector<R::TextureId> inputs) {
    R::PassFullscreen pass;
    pass.shader = shader;
    pass.inputs = std::move(inputs);
    return pass;
}

R::ShaderId CopyShader() { return TestShaderNames().Named(Abi::ShaderName(Abi::kCopyFragmentSource)); }

// One case's targets (let go when it ends) and its frames.
struct SsaoCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> made;
    R::PrepassTargets prepass;

    SsaoCase() { textures.SetMainSize(kSize); }

    R::TextureId Target(const R::RenderTargetFormat format, const R::TextureFilter filter = R::TextureFilter::Nearest) {
        R::RenderTargetDesc desc;
        desc.size = kSize;
        desc.format = format;
        desc.filter = filter;
        made.push_back(textures.CreateTarget(desc));
        return made.back();
    }

    // The SSAO targets of the camera (render's, as camera_render makes them).
    R::SsaoPictures SsaoTargets(const R::TargetSize viewport = kSize) {
        const R::PrepassNeed need = *R::PrepassNeedOf(1, std::nullopt, 1, false, false, true, viewport);
        R::SyncPrepassTargets(std::vector<R::PrepassNeed>{need}, textures, prepass);
        return *prepass.Of(1)->pictures.ssao;
    }

    Picture Frame(const R::RenderCommands& commands) {
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), kSize, picture.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
        picture.image = std::move(*captured);
        textures.EndFrame(commands, receipt);
        return picture;
    }

    ~SsaoCase() {
        for (const R::TextureId id : made) textures.Release(id);
        R::SyncPrepassTargets({}, textures, prepass);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

R::Pass2D Clear(const R::Color8 colour) {
    R::Pass2D clear;
    clear.clear = colour;
    return clear;
}

// Whether the camera's passes cut at its near plane, as Queue3d's do: it was made with one of its own.
bool Clips(const R::ExtractedCamera& camera) { return camera.computed.clipFromView.values != camera.computed.ordinaryClipFromView.values; }

// The prepass of the floor and the wall on depth (and normals).
R::PassDepth Prepass(const R::ExtractedCamera& camera, const R::TextureId depth, const std::optional<R::TextureId> normals, const bool turned = false,
                     const float wallShift = 0.0F) {
    R::PassDepth prepass;
    prepass.target = depth;
    prepass.normals = normals;
    prepass.clipFromWorld = camera.view.clipFromWorld;
    prepass.clipDepth = Clips(camera);
    FloorAndWall(prepass, prepass.draws, wallShift);
    if (turned) Turned(prepass, prepass.draws);
    return prepass;
}

// The 3D pass of the floor and the wall (the unlit white material) on colour, its depth its own (cleared).
R::Pass3D Scene(const R::ExtractedCamera& camera, const R::TextureId colour, const R::TextureId depth, const float wallShift = 0.0F,
                const bool turned = false) {
    R::Pass3D scene;
    scene.target = colour;
    scene.depth = depth;
    scene.clipFromWorld = camera.view.clipFromWorld;
    scene.clipDepth = Clips(camera);
    scene.materials.push_back(UnlitOf(R::TextureId{}));
    FloorAndWall(scene, scene.draws, wallShift);
    if (turned) Turned(scene, scene.draws);
    return scene;
}

// The material of the tests' shader with a vertex stage (test_material_vertex): its vertices moved by offset.
R::ExtractedMaterial Moved(const M::Vec3 offset) {
    R::ExtractedMaterial material;
    for (const R::ShaderVariantKey key : {R::VertexKey(), R::FragmentKey(R::ColourSpace::Encoded), R::FragmentKey(R::ColourSpace::Linear)}) {
        R::SetShader(material, key, TestShader("test_material_vertex", key));
    }
    material.fromContent = true;
    material.textures = {R::TextureId{}};
    const std::array<float, 8> parameters{offset.x, offset.y, offset.z, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F};
    material.parameters.resize(sizeof(parameters));
    std::memcpy(material.parameters.data(), parameters.data(), sizeof(parameters));
    return material;
}

// Whether two pictures are the same, byte for byte.
bool Same(const Picture& a, const Picture& b) { return a.image.pixels == b.image.pixels; }

// StandardMaterial of a grey base colour (Bevy's defaults otherwise), as mesh_render makes it: a white surface
// bounces most of its occlusion back (multibounce, ssao/utils.wesl:5-11), a dark one little.
R::ExtractedMaterial Standard(const float base) {
    R::StandardMaterial grey;
    grey.baseColor = {base, base, base, 1.0F};
    const R::Material3d made = R::StandardMaterialOf(grey);
    R::ExtractedMaterial out;
    out.shaders = *R::ShaderIdsOf(made.shader, nullptr, TestShaderNames());
    out.parameters = std::get<std::vector<std::uint8_t>>(made.parameters);
    out.textures.assign(made.textures.size(), R::TextureId{});
    return out;
}

// The prepass and SSAO of the camera (its depth, normals and SSAO targets set) after a clear of the main target.
R::RenderCommands SsaoFrame(const R::ExtractedCamera& camera, const float wallShift = 0.0F) {
    R::RenderCommands commands;
    commands.passes.push_back(Clear(kBlack));
    commands.passes.push_back(Prepass(camera, *camera.depth, camera.normals, false, wallShift));
    for (R::PassCompute& pass : R::SsaoPasses(TestShaderNames(), camera)) commands.passes.push_back(std::move(pass));
    return commands;
}

} // namespace

TEST_CASE("sdl_gpu ssao: the prepass's depth is the 3D pass's, texel for texel; its normals are the surfaces'") {
    SsaoCase c;
    const R::ExtractedCamera camera = Camera();
    const R::TextureId prepassDepth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId sceneDepth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    const R::TextureId colour = c.Target(R::RenderTargetFormat::Rgba8Unorm);
    // withNormals: the prepass draws normals too (its vertex stage mesh3d.vert's, as the 3D pass's), else depth alone
    // (depth.vert's).
    const auto compare = [&](const float wallShift, const bool prepassTurned = true, const bool withNormals = true) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(kBlack));
        commands.passes.push_back(Prepass(camera, prepassDepth, withNormals ? std::optional<R::TextureId>(normals) : std::nullopt, prepassTurned));
        commands.passes.push_back(Scene(camera, colour, sceneDepth, wallShift, true));
        commands.passes.push_back(Fullscreen(TestShader("test_depth_equal"), {prepassDepth, sceneDepth}));
        return c.Frame(commands);
    };
    REQUIRE_MESSAGE(compare(0.0F, false).RedAbove(0) > 0, "[ss-depth-turned-drawn] the turned quad is in the picture (its depth is the wall's without it)");
    const Picture same = compare(0.0F);
    REQUIRE_MESSAGE((same.tally.skippedDraws == 0 && same.tally.refusedAsks == 0 && same.tally.unmappedPasses == 0), "[ss-drawn] " << same.tally.lastRefusal);
    CHECK_MESSAGE(same.RedAbove(0) == 0, "[ss-depth-equal] the normal prepass's depth is the 3D pass's at every texel");
    CHECK_MESSAGE(compare(0.0F, true, false).RedAbove(0) == 0, "[ss-depth-equal] the depth prepass's depth (depth.vert) is the 3D pass's (mesh3d.vert) at every texel");
    {
        // Its normal target with no GPU texture (an id never asked): the normals are not drawn (counted), the depth is.
        R::RenderCommands commands;
        commands.passes.push_back(Clear(kBlack));
        commands.passes.push_back(Prepass(camera, prepassDepth, R::TextureId{9999}, true));
        commands.passes.push_back(Scene(camera, colour, sceneDepth, 0.0F, true));
        commands.passes.push_back(Fullscreen(TestShader("test_depth_equal"), {prepassDepth, sceneDepth}));
        const Picture missing = c.Frame(commands);
        CHECK_MESSAGE((missing.tally.skippedDraws > 0 && missing.RedAbove(0) == 0),
                      "[ss-normals-missing-depth] without its normal target the prepass still draws the depth the 3D pass keeps");
    }
    CHECK_MESSAGE(compare(0.001F).RedAbove(0) > 0, "[ss-depth-differs] the comparison sees a wall a thousandth of a unit back");

    // The scene on the main target: its own depth cleared, or the prepass's kept (LESS_OR_EQUAL): the same picture.
    const auto scene = [&](const bool withPrepass) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(kBlack));
        if (withPrepass) commands.passes.push_back(Prepass(camera, prepassDepth, normals));
        R::Pass3D pass = Scene(camera, colour, withPrepass ? prepassDepth : sceneDepth);
        pass.target.reset();
        pass.clearDepth = !withPrepass;
        commands.passes.push_back(std::move(pass));
        return c.Frame(commands);
    };
    const Picture without = scene(false);
    const Picture with = scene(true);
    CHECK_MESSAGE((with.tally.skippedDraws == 0 && Same(with, without)), "[ss-prepass-same-picture] keeping the prepass's depth draws every pixel the 3D pass draws alone");

    R::RenderCommands copy;
    copy.passes.push_back(Clear(kBlack));
    copy.passes.push_back(Prepass(camera, prepassDepth, normals));
    copy.passes.push_back(Fullscreen(CopyShader(), {normals}));
    const Picture n = c.Frame(copy);
    const auto close = [](const R::Color8 got, const R::Color8 want) {
        return std::abs(got.r - want.r) <= 2 && std::abs(got.g - want.g) <= 2 && std::abs(got.b - want.b) <= 2;
    };
    const R::Color8 floor = n.At(16, RowOf(-1.0F, 1.5F));
    const R::Color8 wall = n.At(16, RowOf(1.0F, 3.0F));
    CHECK_MESSAGE(close(floor, R::Color8{128, 255, 128, 255}), "[ss-normals-floor] the floor's normal, up: n * 0.5 + 0.5 (" << int(floor.r) << "," << int(floor.g) << "," << int(floor.b) << ")");
    CHECK_MESSAGE(close(wall, R::Color8{128, 128, 0, 255}), "[ss-normals-wall] the wall's, toward the camera (" << int(wall.r) << "," << int(wall.g) << "," << int(wall.b) << ")");
    CHECK_MESSAGE(close(n.At(16, 0), R::Color8{0, 0, 0, 255}), "[ss-normals-cleared] where nothing is drawn: cleared to 0");
}

TEST_CASE("sdl_gpu ssao: the corner between floor and wall is darker than open floor and open wall") {
    SsaoCase c;
    R::ExtractedCamera camera = Camera();
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    camera.depth = depth;
    camera.normals = normals;
    camera.ssao = R::ScreenSpaceAmbientOcclusion{};
    camera.ssaoPictures = c.SsaoTargets();
    R::RenderCommands commands;
    commands.passes.push_back(Clear(kBlack));
    commands.passes.push_back(Prepass(camera, depth, normals));
    for (R::PassCompute& pass : R::SsaoPasses(TestShaderNames(), camera)) commands.passes.push_back(std::move(pass));
    REQUIRE(commands.passes.size() == 5);
    commands.passes.push_back(Fullscreen(CopyShader(), {camera.ssaoPictures->occlusion}));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE((p.tally.skippedDraws == 0 && p.tally.refusedAsks == 0 && p.tally.unmappedPasses == 0), "[ss-ssao-drawn] " << p.tally.lastRefusal);
    // Along the middle column: the open floor near the camera, the open wall high up, the corner where they meet.
    const auto visibility = [&](const std::uint32_t row) { return p.At(16, row).r; };
    const std::uint8_t floor = visibility(RowOf(-1.0F, 1.5F));
    const std::uint8_t wall = visibility(RowOf(1.0F, 3.0F));
    const std::uint32_t cornerRow = RowOf(-1.0F, 3.0F);
    const std::uint8_t corner = std::min(visibility(cornerRow), visibility(cornerRow - 1));
    MESSAGE("visibility: open floor " << int(floor) << ", open wall " << int(wall) << ", corner " << int(corner));
    CHECK_MESSAGE((floor > 200 && wall > 200), "[ss-open] the open floor and wall are hardly occluded");
    CHECK_MESSAGE((corner + 25 < floor && corner + 25 < wall), "[ss-corner] the corner is darker than either");
    CHECK_MESSAGE(Same(c.Frame(commands), p), "[ss-fixed-noise] the same scene twice: the same occlusion, bit for bit (no jitter before TAA)");
}

TEST_CASE("sdl_gpu ssao: StandardMaterial's ambient light takes the occlusion; its direct light and a blended draw do not") {
    SsaoCase c;
    R::ExtractedCamera camera = Camera();
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth);
    camera.depth = depth;
    camera.normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    camera.ssao = R::ScreenSpaceAmbientOcclusion{};
    camera.ssaoPictures = c.SsaoTargets();
    // The lit scene on the main target with the prepass's depth: the sun from above and behind the camera, and the
    // ambient light; occluded: the view reads the occlusion.
    struct Lit {
        bool occluded = false;
        float ambient = 4.0F;
        bool blended = false;
        // A blended draw writes depth all the same (its material's depthWrite).
        bool blendedWritesDepth = false;
        float base = 0.2F;
        float sun = 0.4F;
    };
    const auto lit = [&](const Lit& l) {
        R::RenderCommands commands = SsaoFrame(camera);
        R::Pass3D pass;
        pass.depth = depth;
        pass.clearDepth = false;
        pass.clipFromWorld = camera.view.clipFromWorld;
        pass.lighting.cameraPosition = {0.0F, 0.0F, 0.0F};
        pass.lighting.tonemapping = GYO_TONEMAP_NONE;
        pass.lighting.ambient = {l.ambient, l.ambient, l.ambient};
        R::ViewDirectionalLight sun;
        sun.towardLight = {0.0F, 0.8F, -0.6F};
        sun.colour = {l.sun, l.sun, l.sun};
        pass.lighting.directional.push_back(sun);
        if (l.occluded) pass.lighting.ambientOcclusion = camera.ssaoPictures->occlusion;
        pass.materials.push_back(Standard(l.base));
        FloorAndWall(pass, pass.draws);
        for (R::Draw3D& draw : pass.draws) {
            if (!l.blended) continue;
            draw.blend = R::BlendMode::Alpha;
            draw.depthWrite = l.blendedWritesDepth;
        }
        commands.passes.push_back(std::move(pass));
        return c.Frame(commands);
    };
    const Picture open = lit({});
    const Picture occluded = lit({.occluded = true});
    REQUIRE_MESSAGE((occluded.tally.skippedDraws == 0 && occluded.tally.unmappedPasses == 0), "[ss-lit-drawn] " << occluded.tally.lastRefusal);
    const std::uint32_t cornerRow = RowOf(-1.0F, 3.0F);
    const auto darker = [&](const std::uint32_t row) { return occluded.At(16, row).g + 10 < open.At(16, row).g; };
    MESSAGE("corner: open " << int(open.At(16, cornerRow).g) << ", occluded " << int(occluded.At(16, cornerRow).g));
    CHECK_MESSAGE((darker(cornerRow) || darker(cornerRow - 1)), "[ss-ao-applied] the corner's ambient light is occluded");
    CHECK_MESSAGE(Same(lit({.occluded = true, .ambient = 0.0F}), lit({.ambient = 0.0F})),
                  "[ss-ao-indirect-only] no ambient light: the occlusion changes nothing (the sun is not occluded)");
    CHECK_MESSAGE(Same(lit({.occluded = true, .blended = true}), lit({.blended = true})), "[ss-ao-blended] a draw that writes no depth reads no occlusion");
    CHECK_MESSAGE(Same(lit({.occluded = true, .blended = true, .blendedWritesDepth = true}), lit({.blended = true, .blendedWritesDepth = true})),
                  "[ss-ao-blended-writing] a blended draw writing depth reads none either: it is not in the prepass (render's InPrepass)");
    // The ambient light alone, as bright on a white surface as on the grey one: the share of it the corner keeps.
    const auto kept = [&](const float base, const float ambient) {
        const std::uint8_t lit0 = lit({.ambient = ambient, .base = base, .sun = 0.0F}).At(16, cornerRow).g;
        const std::uint8_t lit1 = lit({.occluded = true, .ambient = ambient, .base = base, .sun = 0.0F}).At(16, cornerRow).g;
        REQUIRE_MESSAGE((lit0 > 60 && lit0 < 250), "[ss-ao-multibounce-lit] the open corner is lit, not clipped (" << int(lit0) << ")");
        return static_cast<float>(lit1) / static_cast<float>(lit0);
    };
    const float white = kept(1.0F, 0.6F);
    const float grey = kept(0.2F, 2.4F);
    MESSAGE("corner keeps: white " << white << ", grey " << grey);
    CHECK_MESSAGE(white > grey + 0.08F, "[ss-ao-multibounce] a white surface bounces most of its occlusion back, a grey one little (Jimenez's multibounce)");
}

TEST_CASE("sdl_gpu ssao: a camera on part of its target: its occlusion read and written at its viewport, the rest untouched") {
    SsaoCase c;
    // The right half of the picture; the floor and the wall seen as through the whole one, half as wide.
    R::ExtractedCamera camera = Camera(C::Viewport{{16, 0}, {16, 32}});
    camera.depth = c.Target(R::RenderTargetFormat::Depth);
    camera.normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    camera.ssao = R::ScreenSpaceAmbientOcclusion{};
    camera.ssaoPictures = c.SsaoTargets(R::TargetSize{16, 32});
    R::RenderCommands commands;
    commands.passes.push_back(Clear(kBlack));
    // The occlusion target white beforehand: what SSAO leaves alone stays so.
    R::Pass2D white = Clear(kWhite);
    white.target = camera.ssaoPictures->occlusion;
    commands.passes.push_back(std::move(white));
    R::PassDepth prepass = Prepass(camera, *camera.depth, camera.normals);
    prepass.viewport = R::PixelRect{16, 0, 16, 32};
    commands.passes.push_back(std::move(prepass));
    for (R::PassCompute& pass : R::SsaoPasses(TestShaderNames(), camera)) commands.passes.push_back(std::move(pass));
    commands.passes.push_back(Fullscreen(CopyShader(), {camera.ssaoPictures->occlusion}));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE((p.tally.skippedDraws == 0 && p.tally.refusedAsks == 0 && p.tally.unmappedPasses == 0), "[ss-viewport-drawn] " << p.tally.lastRefusal);
    const std::uint32_t cornerRow = RowOf(-1.0F, 3.0F);
    const std::uint8_t floor = p.At(24, RowOf(-1.0F, 1.5F)).r;
    const std::uint8_t corner = std::min(p.At(24, cornerRow).r, p.At(24, cornerRow - 1).r);
    MESSAGE("viewport: open floor " << int(floor) << ", corner " << int(corner));
    CHECK_MESSAGE(corner + 25 < floor, "[ss-viewport-corner] the corner, in the viewport, is darker than the open floor");
    bool untouched = true;
    for (std::uint32_t y = 0; y < kSize.height; ++y) {
        for (std::uint32_t x = 0; x < 16; ++x) untouched = untouched && p.At(x, y).r == 255;
    }
    CHECK_MESSAGE(untouched, "[ss-viewport-outside] the occlusion outside the viewport is not written");
}

TEST_CASE("sdl_gpu ssao: the arc cosine of a cosine a rounding past 1 is that of 1, not a NaN") {
    SsaoCase c;
    R::RenderCommands commands;
    commands.passes.push_back(Clear(kBlack));
    commands.passes.push_back(Fullscreen(TestShader("test_ssao_acos"), {}));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    CHECK_MESSAGE(p.RedAbove(0) == 0, "[ss-acos-past-one] " << p.RedAbove(0) << " of " << kSize.width * kSize.height << " pixels");
}

TEST_CASE("sdl_gpu ssao: a camera's slanted nearClipPlane in front of all it sees leaves the occlusion as it is") {
    SsaoCase c;
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    const R::SsaoPictures pictures = c.SsaoTargets();
    // The two cameras' depths of the wall round apart, and the depth chain keeps them in 16-bit floats, 1/512 apart
    // here. At z 3, a value of the chain itself, a chain that rounds down would put the whole wall a step nearer for the
    // least error of one camera's depth. 3.0005 is a quarter of a step past it: as far from where rounding down changes
    // the value (3) as from where rounding to the nearest does (half a step past 3).
    constexpr float kWallShift = 0.0005F;
    const auto occlusion = [&](const std::optional<M::Plane>& nearPlane) {
        R::ExtractedCamera camera = Camera(std::nullopt, M::Matrix4{}, nearPlane);
        camera.depth = depth;
        camera.normals = normals;
        camera.ssao = R::ScreenSpaceAmbientOcclusion{};
        camera.ssaoPictures = pictures;
        R::RenderCommands commands = SsaoFrame(camera, kWallShift);
        commands.passes.push_back(Fullscreen(CopyShader(), {pictures.occlusion}));
        return c.Frame(commands);
    };
    const Picture plain = occlusion(std::nullopt);
    const Picture slanted = occlusion(M::MakePlane(M::Vec3{0.0F, 0.0F, 0.4F}, M::Vec3{0.28F, 0.0F, 0.96F}));
    REQUIRE_MESSAGE((slanted.tally.skippedDraws == 0 && slanted.tally.unmappedPasses == 0), slanted.tally.lastRefusal);
    const std::uint32_t wallTop = RowOf(2.0F, 3.0F);  // above it nothing is drawn
    long total = 0;
    long background = 0;  // of total, above wallTop
    int most = 0;
    int apart = 0;
    for (std::uint32_t y = 0; y < kSize.height; ++y) {
        for (std::uint32_t x = 0; x < kSize.width; ++x) {
            const int d = std::abs(int(plain.At(x, y).r) - int(slanted.At(x, y).r));
            total += d;
            background += y < wallTop ? d : 0;
            most = std::max(most, d);
            apart += d > 8 ? 1 : 0;
        }
    }
    // The two depths round apart: the mean, not each texel.
    const double mean = double(total) / (kSize.width * kSize.height);
    MESSAGE("slanted: most " << most << ", texels apart by more than 8: " << apart << ", mean " << mean << ", sum " << total << ", of it background " << background);
    CHECK_MESSAGE(mean <= 2.0, "[ss-near-plane] mean " << mean);
    // Where nothing is drawn, by itself: the slanted far plane's distance there would hide in the whole picture's mean.
    const double backgroundMean = double(background) / (wallTop * kSize.width);
    CHECK_MESSAGE(backgroundMean <= 2.0, "[ss-near-plane-background] mean " << backgroundMean);
}

TEST_CASE("sdl_gpu ssao: the camera and the world turned together: the same occlusion (the normals taken to view space)") {
    SsaoCase c;
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    const R::SsaoPictures pictures = c.SsaoTargets();
    const auto occlusion = [&](const M::Matrix4& turn) {
        R::ExtractedCamera camera = Camera(std::nullopt, turn);
        camera.depth = depth;
        camera.normals = normals;
        camera.ssao = R::ScreenSpaceAmbientOcclusion{};
        camera.ssaoPictures = pictures;
        R::RenderCommands commands;
        commands.passes.push_back(Clear(kBlack));
        R::PassDepth prepass;
        prepass.target = depth;
        prepass.normals = normals;
        prepass.clipFromWorld = camera.view.clipFromWorld;
        FloorAndWall(prepass, prepass.draws, 0.0F, turn);
        commands.passes.push_back(std::move(prepass));
        for (R::PassCompute& pass : R::SsaoPasses(TestShaderNames(), camera)) commands.passes.push_back(std::move(pass));
        commands.passes.push_back(Fullscreen(CopyShader(), {pictures.occlusion}));
        return c.Frame(commands);
    };
    const Picture straight = occlusion(M::Matrix4{});
    const Picture turned = occlusion(M::Multiply(M::MakeRotationY(0.5F), M::MakeRotationX(0.3F)));
    REQUIRE_MESSAGE((turned.tally.skippedDraws == 0 && turned.tally.unmappedPasses == 0), "[ss-view-drawn] " << turned.tally.lastRefusal);
    int most = 0;
    int apart = 0;
    long total = 0;
    for (std::uint32_t y = 0; y < kSize.height; ++y) {
        for (std::uint32_t x = 0; x < kSize.width; ++x) {
            const int d = std::abs(int(straight.At(x, y).r) - int(turned.At(x, y).r));
            most = std::max(most, d);
            apart += d > 8 ? 1 : 0;
            total += d;
        }
    }
    MESSAGE("turned: most " << most << ", texels apart by more than 8: " << apart << ", mean " << double(total) / (kSize.width * kSize.height));
    // A texel on the floor's far edge or the wall's top may be covered in one and not the other: the mean, not the most.
    CHECK_MESSAGE(double(total) / (kSize.width * kSize.height) <= 5.0, "[ss-view-normals] the world's normals are taken to the view's space: a turned view of a turned world occludes alike");
}

TEST_CASE("sdl_gpu compute: a compute pass writes a storage target's level; the depth chain's level 0 is the view depth") {
    SsaoCase c;
    R::ExtractedCamera camera = Camera();
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth);
    camera.depth = depth;
    camera.normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    camera.ssao = R::ScreenSpaceAmbientOcclusion{};
    camera.ssaoPictures = c.SsaoTargets();
    // A quad over the whole picture half a unit ahead: its view depth 0.5 everywhere.
    R::RenderCommands commands;
    commands.passes.push_back(Clear(kBlack));
    R::PassDepth prepass;
    prepass.target = depth;
    prepass.clipFromWorld = camera.view.clipFromWorld;
    prepass.draws.push_back(QuadOf<R::DepthDraw>(prepass, {M::Vec3{-1, -1, 0.5F}, M::Vec3{1, -1, 0.5F}, M::Vec3{1, 1, 0.5F}, M::Vec3{-1, 1, 0.5F}}, M::Vec3{0, 0, -1}));
    commands.passes.push_back(std::move(prepass));
    std::vector<R::PassCompute> ssao = R::SsaoPasses(TestShaderNames(), camera);
    REQUIRE(!ssao.empty());
    commands.passes.push_back(std::move(ssao.front()));
    commands.passes.push_back(Fullscreen(CopyShader(), {camera.ssaoPictures->depthChain}));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE((p.tally.skippedDraws == 0 && p.tally.unmappedPasses == 0), "[sc-drawn] " << p.tally.lastRefusal);
    std::size_t off = 0;
    for (std::uint32_t row = 0; row < kSize.height; ++row) {
        for (std::uint32_t x = 0; x < kSize.width; ++x) off += std::abs(p.At(x, row).r - 128) > 1 ? 1 : 0;
    }
    CHECK_MESSAGE(off == 0, "[sc-level0] every texel of level 0 holds the view depth 0.5 (" << off << " do not)");
}

TEST_CASE("sdl_gpu ssao: a material's own vertex stage moves the mesh in the prepass as in the 3D pass; the Engine's does not") {
    SsaoCase c;
    const R::ExtractedCamera camera = Camera();
    const R::TextureId prepassDepth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId sceneDepth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    const R::TextureId colour = c.Target(R::RenderTargetFormat::Rgba8Unorm);
    const R::ExtractedMaterial moved = Moved(M::Vec3{0.0F, 0.0F, 0.5F});
    const auto compare = [&](const bool withMaterial, const std::optional<R::TextureId> prepassNormals) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(kBlack));
        R::PassDepth prepass = Prepass(camera, prepassDepth, prepassNormals);
        prepass.materials = {moved};
        for (R::DepthDraw& draw : prepass.draws) draw.material = withMaterial ? std::optional<std::uint32_t>{0} : std::nullopt;
        commands.passes.push_back(std::move(prepass));
        R::Pass3D scene = Scene(camera, colour, sceneDepth);
        scene.materials = {moved};
        commands.passes.push_back(std::move(scene));
        commands.passes.push_back(Fullscreen(TestShader("test_depth_equal"), {prepassDepth, sceneDepth}));
        return c.Frame(commands);
    };
    const Picture own = compare(true, normals);
    REQUIRE_MESSAGE(own.tally.skippedDraws == 0, "[ss-vertex-drawn] " << own.tally.lastRefusal);
    CHECK_MESSAGE(own.RedAbove(0) == 0, "[ss-vertex-prepass] the material's vertex stage in the prepass (with normals): the 3D pass's depth");
    CHECK_MESSAGE(compare(true, std::nullopt).RedAbove(0) == 0, "[ss-vertex-depth-only] and in a depth-only pass without normals (a shadow pass's)");
    CHECK_MESSAGE(compare(false, normals).RedAbove(0) > 0, "[ss-vertex-engine] the Engine's vertex stage does not move it: other depths");
}

TEST_CASE("sdl_gpu ssao: a compute pass whose shader the device does not carry runs nothing and is counted") {
    SsaoCase c;
    R::RenderTargetDesc desc;
    desc.size = kSize;
    desc.format = R::RenderTargetFormat::R16Float;
    desc.storage = true;
    const R::TextureId target = c.textures.CreateTarget(desc);
    c.made.push_back(target);
    R::RenderCommands commands;
    commands.passes.push_back(Clear(kBlack));
    R::PassCompute unknown;
    unknown.shader = TestShaderNames().Named("no_such.comp");
    unknown.outputs = {R::ComputeOutput{target, 0}};
    commands.passes.push_back(unknown);
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.At(0, 0).r == 0), "[ss-compute-unknown] nothing run, one skipped");
}

} // namespace GYO::Plugins::SDLGPU
