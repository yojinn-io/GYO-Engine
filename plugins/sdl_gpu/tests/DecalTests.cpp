// Forward decals on a GPU (render-effects declaration E.6.3 D2 and D4; Design Invariants RD-29, RD-4; label gpu, ctest
// sdl_gpu.decals; the shaders' resources in sdl_gpu.shaders). sdl_gpu's adapter draws a 32 by 32 picture and reads it
// back (GPUDevice::Capture). The world: a camera at the origin looking along +Z (a quarter turn of view), a grey wall
// at z 3 facing it, drawn in a depth prepass that copies its depth (PassDepth::depthCopy) and then in the 3D pass, and
// render's decal quad (ForwardDecalModel) turned to face the camera, 2 by 2, its plane `offset` in front of the wall
// (behind it when negative), drawn with ForwardDecalMaterialOf. Its picture: a 4 by 4 texture whose middle 2 by 2 is
// opaque red and whose ring is transparent. Tags "[gd-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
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
constexpr R::Color8 kWall{128, 128, 128, 255};
constexpr float kWallZ = 3.0F;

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

int Off(const R::Color8 a, const R::Color8 b) {
    return std::max({std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)});
}

// The camera: at the origin looking along +Z. Perspective, a quarter turn of view (a point at x and depth z is x / z of
// the picture's half width from its middle); orthographic, 4 by 4 world units (8 pixels each, whatever the depth).
R::ExtractedCamera Camera(const bool orthographic = false, const std::optional<M::Plane>& nearPlane = std::nullopt) {
    const C::TargetSize size{{static_cast<int>(kSize.width), static_cast<int>(kSize.height)}, 1.0F};
    C::PerspectiveProjection perspective;
    perspective.verticalFov = 3.14159265F / 2.0F;
    perspective.nearClipPlane = nearPlane;
    C::OrthographicProjection ortho;
    ortho.scalingMode = C::ScalingFixed{4.0F, 4.0F};
    R::ExtractedCamera camera;
    camera.entity = 1;
    camera.computed = orthographic ? C::Compute(C::Camera{}, C::Projection{ortho}, &size) : C::Compute(C::Camera{}, C::Projection{perspective}, &size);
    camera.view = C::ViewOf(camera.computed, T::GlobalTransform{});
    camera.is3d = true;
    return camera;
}

// The wall: z kWallZ, facing the camera, wider than the picture; its right edge at x right.
template <class Draw>
Draw Wall(R::MeshGeometry& g, const float right) {
    const auto base = static_cast<std::uint32_t>(g.vertices.size());
    for (const M::Vec3 corner : {M::Vec3{-8, -8, kWallZ}, M::Vec3{right, -8, kWallZ}, M::Vec3{right, 8, kWallZ}, M::Vec3{-8, 8, kWallZ}}) {
        g.vertices.push_back({corner, {0, 0, -1}, {0, 0}, {}});
    }
    Draw draw;
    draw.indexOffset = static_cast<std::uint32_t>(g.indices.size());
    // Both windings: whichever face the camera sees is drawn.
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U, 0U, 2U, 1U, 0U, 3U, 2U}) g.indices.push_back(base + i);
    draw.indexCount = 12;
    draw.instanceOffset = static_cast<std::uint32_t>(g.instances.size());
    draw.instanceCount = 1;
    g.instances.push_back(R::Instance3D{M::Matrix4{}, kWall, 0});
    return draw;
}

// The decal's world: render's quad turned so its normal (+Y) faces the camera (-Z), 2 by 2, its plane at kWallZ - offset.
M::Matrix4 DecalWorld(const float offset) {
    return M::Multiply(M::MakeTranslation({0.0F, 0.0F, kWallZ - offset}), M::Multiply(M::MakeRotationX(-1.5707963F), M::MakeScale({2.0F, 1.0F, 2.0F})));
}

// render's decal quad as the pass's own geometry, one instance of world, with material.
R::Draw3D Decal(R::Pass3D& pass, const M::Matrix4& world, const std::uint32_t material, const R::BlendMode blend) {
    const std::shared_ptr<const GYO::Engine::Model::ModelData> model = R::ForwardDecalModel();
    const GYO::Engine::Model::Mesh& mesh = model->meshes.front();
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    for (std::size_t v = 0; v < mesh.positions.size(); ++v) {
        const std::array<float, 4>& t = mesh.tangents[v];
        pass.vertices.push_back({mesh.positions[v], mesh.normals[v], mesh.uvs[v], M::Vec4{t[0], t[1], t[2], t[3]}});
    }
    R::Draw3D draw;
    draw.indexOffset = static_cast<std::uint32_t>(pass.indices.size());
    for (const std::uint32_t i : mesh.indices) pass.indices.push_back(base + i);
    draw.indexCount = static_cast<std::uint32_t>(mesh.indices.size());
    draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
    draw.instanceCount = 1;
    pass.instances.push_back(R::Instance3D{world, R::Color8{255, 255, 255, 255}, 0});
    draw.material = material;
    draw.blend = blend;
    // The material's (ForwardDecalMaterialOf of a StandardMaterial): no depth test, no depth write, Back culled.
    draw.depthTest = false;
    draw.depthWrite = false;
    draw.cull = R::CullMode::Back;
    return draw;
}

struct DecalCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;
    R::TextureId depth;
    R::TextureId depthCopy;
    R::TextureId ring;

    DecalCase() {
        textures.SetMainSize(kSize);
        depth = Target(R::RenderTargetFormat::Depth);
        depthCopy = Target(R::RenderTargetFormat::Depth);
        // 4 by 4, sRGB: the middle 2 by 2 opaque red, the ring transparent.
        std::vector<std::uint8_t> pixels;
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                const bool middle = x >= 1 && x <= 2 && y >= 1 && y <= 2;
                for (const std::uint8_t b : {std::uint8_t{255}, std::uint8_t{0}, std::uint8_t{0}, middle ? std::uint8_t{255} : std::uint8_t{0}}) pixels.push_back(b);
            }
        }
        ring = live.emplace_back(textures.Create(R::TextureDesc{4, 4, R::TextureFilter::Nearest, R::TextureFormat::Rgba8UnormSrgb}, pixels));
    }

    R::TextureId Target(const R::RenderTargetFormat format) {
        R::RenderTargetDesc desc;
        desc.size = kSize;
        desc.format = format;
        desc.filter = R::TextureFilter::Nearest;
        return live.emplace_back(textures.CreateTarget(desc));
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

    ~DecalCase() {
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

// ForwardDecalMaterialOf of a StandardMaterial whose base colour picture is texture, as mesh_render extracts it.
R::ExtractedMaterial DecalMaterial(const R::TextureId texture, const bool unlit, const float fade) {
    R::StandardMaterial standard;
    standard.unlit = unlit;
    standard.blend = R::BlendMode::Alpha;
    standard.filter = R::TextureFilter::Nearest;
    const R::Material3d made = R::ForwardDecalMaterialOf(standard, fade);
    R::ExtractedMaterial out;
    out.shaders = *R::ShaderIdsOf(made.shader, nullptr, TestShaderNames());
    out.parameters = std::get<std::vector<std::uint8_t>>(made.parameters);
    out.textures.assign(made.textures.size(), R::TextureId{});
    out.textures[Abi::kStandardBaseColorTexture] = texture;
    return out;
}

struct Scene {
    float offset = 0.0F;
    float fade = 2.0F;
    bool unlit = true;
    // The camera has a depth prepass (and its copy): the decal reads it.
    bool prepass = true;
    // On a Hdr picture put on the main target by the output pass (no curve), not on the main target itself.
    bool hdr = false;
    float ambient = 1.0F;
    bool orthographic = false;
    std::optional<M::Plane> nearPlane = std::nullopt;
    float wallRight = 8.0F;
};

// The frame: the clear, the prepass of the wall copying its depth, the 3D pass of the wall and the decal.
Picture Draw(DecalCase& c, const Scene& s) {
    const R::ExtractedCamera camera = Camera(s.orthographic, s.nearPlane);
    const std::optional<R::TextureId> picture = s.hdr ? std::optional<R::TextureId>{c.Target(R::RenderTargetFormat::Rgba16Float)} : std::nullopt;
    R::RenderCommands commands;
    R::Pass2D clear;
    clear.target = picture;
    clear.clear = kBlack;
    commands.passes.push_back(clear);
    R::PassDepth prepass;
    prepass.target = c.depth;
    prepass.clipFromWorld = camera.view.clipFromWorld;
    prepass.clipDepth = s.nearPlane.has_value();  // as Queue3d's passes
    if (s.prepass) prepass.depthCopy = c.depthCopy;
    prepass.draws.push_back(Wall<R::DepthDraw>(prepass, s.wallRight));
    commands.passes.push_back(std::move(prepass));
    R::Pass3D pass;
    pass.target = picture;
    pass.depth = c.depth;
    pass.clearDepth = false;
    pass.clipFromWorld = camera.view.clipFromWorld;
    pass.clipDepth = s.nearPlane.has_value();
    pass.lighting = R::ViewLightingOf(camera);
    pass.lighting.tonemapping = GYO_TONEMAP_NONE;
    pass.lighting.exposure = 1.0F;
    pass.lighting.ambient = {s.ambient, s.ambient, s.ambient};
    if (s.prepass) pass.lighting.prepassDepth = c.depthCopy;
    pass.materials.push_back(UnlitOf(R::TextureId{}));
    pass.draws.push_back(Wall<R::Draw3D>(pass, s.wallRight));
    pass.materials.push_back(DecalMaterial(c.ring, s.unlit, s.fade));
    pass.draws.push_back(Decal(pass, DecalWorld(s.offset), 1, R::BlendMode::Alpha));
    commands.passes.push_back(std::move(pass));
    if (picture) {
        commands.passes.push_back(R::OutputPass(TestShaderNames(), *picture, R::ColourSpace::Linear, std::nullopt, std::nullopt, R::BlendMode::Opaque));
    }
    return c.Frame(commands);
}

// The picture's middle column and row.
constexpr std::uint32_t kMiddle = 16;

} // namespace

TEST_CASE("sdl_gpu shaders: the forward decal's shaders read StandardMaterial's and the view's prepass depth") {
    struct Expected {
        std::string_view name;
        std::uint32_t textures;
        std::uint32_t viewTextures;
        std::uint32_t storageBuffers;
    };
    constexpr std::uint32_t kDepth = Abi::ViewTextureBit(Abi::kViewPrepassDepthTexture);
    constexpr std::uint32_t kLit = Abi::ViewTextureBit(Abi::kViewShadowsTexture) | Abi::ViewTextureBit(Abi::kViewPointShadowsTexture) |
                                   Abi::ViewTextureBit(Abi::kViewEnvironmentDiffuseTexture) | Abi::ViewTextureBit(Abi::kViewEnvironmentSpecularTexture) |
                                   Abi::ViewTextureBit(Abi::kViewAmbientOcclusionTexture) | kDepth;
    // Unlit: the view's shadows too, for the fog's inscattering (render-pipeline D declaration 6.3, Q-RC-D1-2-1 A).
    constexpr std::uint32_t kUnlit = Abi::ViewTextureBit(Abi::kViewShadowsTexture) | kDepth;
    for (const Expected& e : {Expected{"standard_decal.frag", Abi::kStandardTextures, kLit, 2}, Expected{"standard_decal_linear.frag", Abi::kStandardTextures, kLit, 2},
                              Expected{"standard_unlit_decal.frag", 1, kUnlit, 1}, Expected{"standard_unlit_decal_linear.frag", 1, kUnlit, 1}}) {
        const G::EmbeddedShader* shader = G::FindEmbeddedShader(e.name);
        REQUIRE_MESSAGE(shader != nullptr, "[gd-abi-carried] " << e.name);
        CHECK_MESSAGE((shader->stage == G::ShaderStage::Fragment && shader->resources.samplers == Abi::MaterialSamplers(e.textures, e.viewTextures) &&
                       shader->resources.viewTextures == e.viewTextures && shader->resources.uniformBuffers == 1 &&
                       shader->resources.storageTextures == 0 && shader->resources.storageBuffers == e.storageBuffers),
                      "[gd-abi-resources] " << e.name << ": StandardMaterial's, and the view's prepass depth after them");
    }
}

TEST_CASE("sdl_gpu decals: the wall within the decal's square takes its colour; outside it, and past the fade, the wall") {
    DecalCase c;
    const Picture plain = [&] {
        Scene s;
        s.offset = 100.0F;  // far past the fade: nothing of it
        return Draw(c, s);
    }();
    REQUIRE_MESSAGE(Off(plain.At(kMiddle, kMiddle), kWall) <= 1, "the wall alone is grey");
    const Picture on = Draw(c, Scene{});
    REQUIRE_MESSAGE((on.tally.skippedDraws == 0 && on.tally.unmappedPasses == 0), "[gd-drawn] " << on.tally.lastRefusal);
    const R::Color8 middle = on.At(kMiddle, kMiddle);
    MESSAGE("middle " << int(middle.r) << "," << int(middle.g) << "," << int(middle.b));
    CHECK_MESSAGE(Off(middle, R::Color8{255, 0, 0, 255}) <= 2, "[gd-inside] on the wall within the square: the decal's red");
    CHECK_MESSAGE(Off(on.At(2, kMiddle), kWall) <= 1, "[gd-outside] the wall beside the square is untouched");
    CHECK_MESSAGE(Off(on.At(kMiddle, 2), kWall) <= 1, "[gd-outside] the wall above the square is untouched");
    CHECK_MESSAGE(Off(Draw(c, Scene{.offset = 2.5F}).At(kMiddle, kMiddle), kWall) <= 1, "[gd-past-fade] past the fade distance in front of the wall: the wall");
    CHECK_MESSAGE(Off(Draw(c, Scene{.offset = -2.5F}).At(kMiddle, kMiddle), kWall) <= 1, "[gd-past-fade] past it behind the wall: the wall");
}

TEST_CASE("sdl_gpu decals: within the fade distance, the farther the wall from the decal's plane, the fainter; either side alike") {
    DecalCase c;
    // fade 2: alpha 1 - |offset| / 2 over the grey wall, the red channel's complement in green: 128 (1 - alpha).
    std::vector<int> green;
    for (const float offset : {0.0F, 0.5F, 1.0F, 1.5F}) {
        const Picture p = Draw(c, Scene{.offset = offset});
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
        green.push_back(p.At(kMiddle, kMiddle).g);
        const int expected = static_cast<int>(std::lround(128.0F * offset / 2.0F));
        CHECK_MESSAGE(std::abs(green.back() - expected) <= 3, "[gd-fade] offset " << offset << ": green " << green.back() << ", Bevy's alpha gives " << expected);
    }
    CHECK_MESSAGE((green[0] < green[1] && green[1] < green[2] && green[2] < green[3]), "[gd-fade-monotonic] fainter as the wall goes farther");
    const int behind = Draw(c, Scene{.offset = -1.0F}).At(kMiddle, kMiddle).g;
    CHECK_MESSAGE(std::abs(behind - green[2]) <= 2, "[gd-fade-behind] the wall 1 behind the plane as faint as 1 in front (drawn without the depth test)");
}

TEST_CASE("sdl_gpu decals: the wall takes the square projected along the decal's normal, not the quad seen from the camera") {
    DecalCase c;
    // The plane 1.5 in front of the wall, no fade to speak of within it (fade 1000). Column 11's wall point is x 0.84
    // off the middle, past the opaque middle (|x| 0.5 at the decal's size 2), while the quad's own point there is within
    // it (and a parallax the wrong way lands within it too); column 13's wall point is x 0.47 off, within it, where a
    // parallax not over the decal's size would land past it. Rows likewise along v.
    const Picture p = Draw(c, Scene{.offset = 1.5F, .fade = 1000.0F});
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    // The same along the rows (v): the square and its picture are the same both ways.
    for (const std::uint32_t at : {11U, 20U}) {
        CHECK_MESSAGE(Off(p.At(at, kMiddle), kWall) <= 1, "[gd-parallax] column " << at << ": the wall point is past the square: untouched");
        CHECK_MESSAGE(Off(p.At(kMiddle, at), kWall) <= 1, "[gd-parallax] row " << at << ": the wall point is past the square: untouched");
    }
    for (const std::uint32_t at : {13U, 18U}) {
        CHECK_MESSAGE(Off(p.At(at, kMiddle), R::Color8{255, 0, 0, 255}) <= 2,
                      "[gd-parallax-scale] column " << at << ": the wall point is within the square, its uv over the decal's size");
        CHECK_MESSAGE(Off(p.At(kMiddle, at), R::Color8{255, 0, 0, 255}) <= 2,
                      "[gd-parallax-scale] row " << at << ": the wall point is within the square, its uv over the decal's size");
    }
}

TEST_CASE("sdl_gpu decals: an orthographic camera's wall takes the square along its forward axis, not toward its position") {
    DecalCase c;
    // The plane 1.5 in front of the wall, facing the camera: every view ray is parallel to the decal's normal, so the
    // red square (|x| 0.5) is columns 12 to 19 whatever the offset. Taken toward the camera's position, columns 12 and
    // 13 (x -0.44, -0.31 on the quad) would land at x -0.88, -0.63 on the wall, past the square.
    const Picture p = Draw(c, Scene{.offset = 1.5F, .fade = 1000.0F, .orthographic = true});
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    for (const std::uint32_t at : {12U, 13U, 18U, 19U}) {
        CHECK_MESSAGE(Off(p.At(at, kMiddle), R::Color8{255, 0, 0, 255}) <= 2, "[gd-ortho] column " << at << ": within the square, as the quad's own point");
        CHECK_MESSAGE(Off(p.At(kMiddle, at), R::Color8{255, 0, 0, 255}) <= 2, "[gd-ortho] row " << at << ": within the square, as the quad's own point");
    }
    for (const std::uint32_t at : {10U, 21U}) {
        CHECK_MESSAGE(Off(p.At(at, kMiddle), kWall) <= 1, "[gd-ortho-outside] column " << at << ": past the square, the wall");
    }
}

TEST_CASE("sdl_gpu decals: a camera's slanted nearClipPlane does not move the decal: its depths are not distances by themselves") {
    DecalCase c;
    Scene scene{.offset = 0.5F};
    const Picture plain = Draw(c, scene);
    // In front of the wall and the decal over the whole picture, 1.5 ahead in its middle.
    scene.nearPlane = M::MakePlane(M::Vec3{0.0F, 0.0F, 1.5F}, M::Vec3{0.28F, 0.0F, 0.96F});
    const Picture slanted = Draw(c, scene);
    REQUIRE_MESSAGE((plain.tally.skippedDraws == 0 && slanted.tally.skippedDraws == 0), slanted.tally.lastRefusal);
    // Within the square on either side of the middle, where a depth taken as the middle's gives another distance.
    for (const std::uint32_t at : {14U, 15U, 16U, 17U}) {
        CHECK_MESSAGE(Off(plain.At(at, kMiddle), slanted.At(at, kMiddle)) <= 2, "[gd-near-plane] column " << at << ": as without the plane");
    }
    CHECK_MESSAGE(Off(slanted.At(2, kMiddle), kWall) <= 1, "[gd-near-plane] the wall beside it is not cut");
    // The wall ending left of the decal (x -2 at z 3, column 5): nothing behind the square within its fade of 100.
    scene.wallRight = -2.0F;
    scene.fade = 100.0F;
    const Picture slantedNothing = Draw(c, scene);
    scene.nearPlane.reset();
    const Picture plainNothing = Draw(c, scene);
    for (const std::uint32_t at : {14U, 15U, 16U, 17U}) {
        CHECK_MESSAGE(Off(plainNothing.At(at, kMiddle), kBlack) == 0, "[gd-near-plane-nothing] column " << at << ": no surface, no decal");
        CHECK_MESSAGE(Off(slantedNothing.At(at, kMiddle), kBlack) == 0, "[gd-near-plane-nothing] column " << at << ": nor with the plane");
    }
}

TEST_CASE("sdl_gpu decals: a camera without a depth prepass does not draw the decal, counted once") {
    DecalCase c;
    const Picture p = Draw(c, Scene{.prepass = false});
    CHECK_MESSAGE(p.tally.skippedDraws == 1, "[gd-no-prepass-counted] the decal skipped, once (" << p.tally.lastRefusal << ")");
    CHECK_MESSAGE(Off(p.At(kMiddle, kMiddle), kWall) <= 1, "[gd-no-prepass] the wall untouched");
}

TEST_CASE("sdl_gpu decals: lit and unlit, on a Hdr picture the linear variant is the picture of bytes within 2") {
    DecalCase c;
    for (const bool unlit : {true, false}) {
        // On the wall (offset 0): the decal opaque or transparent, no blend between (bytes and linear light blend apart).
        const Picture bytes = Draw(c, Scene{.unlit = unlit});
        const Picture linear = Draw(c, Scene{.unlit = unlit, .hdr = true});
        REQUIRE_MESSAGE((bytes.tally.skippedDraws == 0 && linear.tally.skippedDraws == 0), "[gd-variants-drawn] " << bytes.tally.lastRefusal << linear.tally.lastRefusal);
        int worst = 0;
        for (std::uint32_t row = 0; row < kSize.height; ++row) {
            for (std::uint32_t x = 0; x < kSize.width; ++x) worst = std::max(worst, Off(bytes.At(x, row), linear.At(x, row)));
        }
        CHECK_MESSAGE(worst <= 2, "[gd-hdr] " << (unlit ? "unlit" : "lit") << ": the linear variant within 2 of the bytes' (" << worst << ")");
    }
    // Lit by the ambient light: the red decal over the wall, darker without it.
    const R::Color8 lit = Draw(c, Scene{.unlit = false, .ambient = 2.0F}).At(kMiddle, kMiddle);
    const R::Color8 dark = Draw(c, Scene{.unlit = false, .ambient = 0.0F}).At(kMiddle, kMiddle);
    MESSAGE("lit " << int(lit.r) << "," << int(lit.g) << "," << int(lit.b) << "; dark " << int(dark.r));
    CHECK_MESSAGE((lit.r > lit.g + 40 && lit.r > dark.r + 40), "[gd-lit] the lit decal is red where the ambient light reaches it");
}

} // namespace GYO::Plugins::SDLGPU
