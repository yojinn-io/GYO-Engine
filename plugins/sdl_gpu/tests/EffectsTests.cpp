// Effects on a GPU (docs/architecture/target/v2/render-effects-declaration.zh-Hant.md, E.4.3 P5; label gpu, ctest
// sdl_gpu.effects). sdl_gpu's adapter draws RenderCommands on an 8 by 8 picture and reads it back
// (GPUDevice::Capture): BlendMode::Add in the 3D, 2D and full-screen passes, on bytes and on a Hdr camera's picture;
// render's particle vertex stages (ShaderAbi.hpp: particle_billboard.vert, particle_velocity.vert), which turn the
// instances of a particle draw to the pass's camera; and its trail vertex stage (trail.vert, E.5.3 T3), which turns a
// trail's band to the pass's camera. The world is the one of Pass3DTests.cpp: x 0..8 and y 0..8 are the
// picture, one unit a pixel, y 0 at the bottom row (row 7). Tags "[ge-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Effects.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"

#include "TestMaterials.hpp"
#include "GPUDevice.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
using GYO::Engine::Math::Rect;

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::Color8 kBlue{0, 0, 255, 255};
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
    [[nodiscard]] R::Color8 At(const std::uint32_t x, const std::uint32_t y) const {
        const std::size_t i = (static_cast<std::size_t>(y) * image.size.width + x) * 4;
        return R::Color8{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
    }
    // Every pixel of [x0, x1) x [y0, y1) (row 0 on top) within one byte of colour in each channel.
    [[nodiscard]] bool Near(const std::uint32_t x0, const std::uint32_t y0, const std::uint32_t x1, const std::uint32_t y1,
                            const R::Color8 colour) const {
        const auto off = [](const std::uint8_t a, const std::uint8_t b) { return std::abs(static_cast<int>(a) - static_cast<int>(b)) > 1; };
        for (std::uint32_t y = y0; y < y1; ++y) {
            for (std::uint32_t x = x0; x < x1; ++x) {
                const R::Color8 c = At(x, y);
                if (off(c.r, colour.r) || off(c.g, colour.g) || off(c.b, colour.b) || off(c.a, colour.a)) {
                    MESSAGE("pixel (" << x << ", " << y << ") is " << int(c.r) << "," << int(c.g) << "," << int(c.b) << "," << int(c.a)
                                      << ", not " << int(colour.r) << "," << int(colour.g) << "," << int(colour.b) << "," << int(colour.a));
                    return false;
                }
            }
        }
        return true;
    }
    // The pixels of exactly this colour.
    [[nodiscard]] std::uint32_t Count(const R::Color8 colour) const {
        std::uint32_t n = 0;
        for (std::uint32_t y = 0; y < image.size.height; ++y) {
            for (std::uint32_t x = 0; x < image.size.width; ++x) n += At(x, y) == colour ? 1U : 0U;
        }
        return n;
    }
};

// One case's targets on the shared device, let go at its end (as MaterialTests' MaterialCase).
struct EffectCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    // A texture of these bytes, nearest.
    R::TextureId Image(const std::uint32_t width, const std::uint32_t height, std::vector<std::uint8_t> bytes) {
        return live.emplace_back(textures.Create(R::TextureDesc{width, height, R::TextureFilter::Nearest}, std::move(bytes)));
    }
    // A Hdr camera's picture: linear light, the size of the main target.
    R::TextureId HdrPicture() {
        return live.emplace_back(textures.CreateTarget(R::RenderTargetDesc{kSize, R::RenderTargetFormat::Rgba16Float, R::TextureFilter::Nearest}));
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
    ~EffectCase() {
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

R::Pass2D On(const std::optional<R::TextureId> target, const R::Color8 clear) {
    R::Pass2D pass;
    pass.target = target;
    pass.clear = clear;
    return pass;
}

// World x 0..8, y 0..8 to clip -1..1 (y up), z kept as the depth.
M::Matrix4 Ortho() { return M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F})); }

// A perspective camera at the origin looking along +z, 90 degrees, square: the world's (x, y) at z d is on the picture
// at 4 + 4 x / d, 4 + 4 y / d.
M::Matrix4 Perspective() { return M::MakePerspective(M::HalfPi, 1.0F, 0.5F, 100.0F); }

// An orthographic camera placed below the scene, at (4, -100, 0.5) with Ortho's axes (looking along +z): seen through
// Ortho, an off-centre frustum, the same picture as Ortho's camera; to its position, a point's line goes along +y.
M::Matrix4 Below() { return M::MakeTranslation({4.0F, -100.0F, 0.5F}); }

// A 3D pass on target seen through Ortho, its material 0 the unlit one of the white texture.
R::Pass3D Scene(const std::optional<R::TextureId> target = std::nullopt) {
    R::Pass3D pass;
    pass.target = target;
    pass.clipFromWorld = Ortho();
    pass.materials.push_back(UnlitOf(R::TextureId{}));
    return pass;
}

// A draw of the rectangle x0..x1, y0..y1 (world) at depth 0.5 with material 0 and blend, one instance of colour.
R::Draw3D& Quad(R::Pass3D& pass, const float x0, const float y0, const float x1, const float y1, const R::Color8 colour, const R::BlendMode blend) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    pass.vertices.push_back({{x0, y0, 0.5F}, {0, 0, -1}, {0, 1}});
    pass.vertices.push_back({{x1, y0, 0.5F}, {0, 0, -1}, {1, 1}});
    pass.vertices.push_back({{x1, y1, 0.5F}, {0, 0, -1}, {1, 0}});
    pass.vertices.push_back({{x0, y1, 0.5F}, {0, 0, -1}, {0, 0}});
    R::Draw3D draw;
    draw.indexOffset = static_cast<std::uint32_t>(pass.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
    draw.indexCount = 6;
    draw.blend = blend;
    draw.depthWrite = false;
    draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
    draw.instanceCount = 1;
    pass.instances.push_back(R::Instance3D{{}, colour});
    pass.draws.push_back(draw);
    return pass.draws.back();
}

// The unlit material of the white texture with render's particle vertex stage of a facing (as effect_render gives a
// material without a vertex stage of its own).
R::ExtractedMaterial ParticleMaterial(const R::ParticleFacing facing) {
    namespace Abi = R::ShaderAbi;
    R::ExtractedMaterial material = UnlitOf(R::TextureId{});
    const std::string_view source = facing == R::ParticleFacing::Velocity ? Abi::kParticleVelocityVertexSource : Abi::kParticleBillboardVertexSource;
    R::SetShader(material, R::VertexKey(), TestShaderNames().Named(Abi::ShaderName(source)));
    return material;
}

// A particle's instance: its 3x3 the columns c0, c1, c2, its position p, white.
R::Instance3D Particle(const M::Vec3 c0, const M::Vec3 c1, const M::Vec3 c2, const M::Vec3 p) {
    R::Instance3D instance;
    instance.world = M::Matrix4{{c0.x, c0.y, c0.z, 0.0F, c1.x, c1.y, c1.z, 0.0F, c2.x, c2.y, c2.z, 0.0F, p.x, p.y, p.z, 1.0F}};
    instance.color = kWhite;
    return instance;
}

// A pass of one particle draw (render's quad, as effect_render queues it) of these instances, material 0 the particle
// material of facing, its camera at worldFromView, seen through clipFromWorld (by default Ortho: an orthographic camera
// looking along +z, whose view is the picture whatever its position along z).
R::Pass3D Particles(const R::ParticleFacing facing, const std::vector<R::Instance3D>& instances, const M::Matrix4& worldFromView,
                    const M::Matrix4& clipFromWorld = Ortho()) {
    R::Pass3D pass;
    pass.clipFromWorld = clipFromWorld;
    pass.worldFromView = worldFromView;
    pass.lodPosition = M::TransformPoint(worldFromView, M::Vec3{});
    pass.materials.push_back(ParticleMaterial(facing));
    pass.vertices = R::ParticleQuadVertices();
    pass.indices = R::ParticleQuadIndices();
    R::Draw3D draw;
    draw.indexCount = static_cast<std::uint32_t>(pass.indices.size());
    draw.blend = R::BlendMode::Alpha;
    draw.depthWrite = false;
    draw.instanceCount = static_cast<std::uint32_t>(instances.size());
    pass.instances = instances;
    pass.draws.push_back(draw);
    return pass;
}

R::RenderCommands Over(R::Pass3D pass) {
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    commands.passes.push_back(std::move(pass));
    return commands;
}

// A pass of one trail draw (render's TrailVertices of line, as effect_render queues it: one instance, the identity,
// white), material 0 the unlit one of texture with render's trail vertex stage, its camera at worldFromView, seen
// through clipFromWorld.
R::Pass3D Band(const std::vector<R::TrailPoint>& line, const R::Trail& trail, const M::Matrix4& worldFromView, const M::Matrix4& clipFromWorld,
               const R::TextureId texture = {}) {
    namespace Abi = R::ShaderAbi;
    R::Pass3D pass;
    pass.clipFromWorld = clipFromWorld;
    pass.worldFromView = worldFromView;
    pass.lodPosition = M::TransformPoint(worldFromView, M::Vec3{});
    R::ExtractedMaterial material = UnlitOf(texture);
    R::SetShader(material, R::VertexKey(), TestShaderNames().Named(Abi::ShaderName(Abi::kTrailVertexSource)));
    pass.materials.push_back(std::move(material));
    R::TrailMesh mesh = R::TrailVertices(line, trail);
    pass.vertices = std::move(mesh.vertices);
    pass.indices = std::move(mesh.indices);
    R::Draw3D draw;
    draw.indexCount = static_cast<std::uint32_t>(pass.indices.size());
    draw.blend = R::BlendMode::Alpha;
    draw.depthWrite = false;
    draw.instanceCount = 1;
    pass.instances.push_back(R::Instance3D{{}, kWhite});
    pass.draws.push_back(draw);
    return pass;
}

// A trail 2 across that lives a second.
R::Trail Wide(const float width = 2.0F) {
    R::Trail t;
    t.lifetime = 1.0F;
    t.width = width;
    return t;
}

std::uint8_t Byte(const float unit) { return static_cast<std::uint8_t>(std::lround(std::fmin(std::fmax(unit, 0.0F), 1.0F) * 255.0F)); }

} // namespace

TEST_CASE("sdl_gpu effects: Add on bytes: the colour times its alpha plus what is there, clamped; the alpha is what was there") {
    EffectCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, R::Color8{64, 64, 64, 100}));
    R::Pass3D pass = Scene();
    Quad(pass, 0, 0, 3, 8, R::Color8{128, 128, 128, 255}, R::BlendMode::Add);
    Quad(pass, 3, 0, 6, 8, R::Color8{128, 128, 128, 128}, R::BlendMode::Add);
    Quad(pass, 6, 0, 8, 8, R::Color8{200, 200, 200, 255}, R::BlendMode::Add);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    CHECK_MESSAGE(p.Near(0, 0, 3, 8, R::Color8{192, 192, 192, 100}), "[ge-add-sum] 128 added to 64 is 192; the alpha stays 100");
    CHECK_MESSAGE(p.Near(3, 0, 6, 8, R::Color8{128, 128, 128, 100}), "[ge-add-src-alpha] the colour times its alpha (128 x 128 / 255) is added");
    CHECK_MESSAGE(p.Near(6, 0, 8, 8, R::Color8{255, 255, 255, 100}), "[ge-add-clamp] 200 added to 64 stops at 255");
}

TEST_CASE("sdl_gpu effects: Add on a Hdr camera's picture adds light: two overlapping quads are the sum of their light") {
    EffectCase c;
    const R::TextureId picture = c.HdrPicture();
    constexpr R::Color8 kGrey{64, 64, 64, 255};
    R::RenderCommands commands;
    commands.passes.push_back(On(picture, R::Color8{0, 0, 0, 255}));
    R::Pass3D pass = Scene(picture);
    Quad(pass, 0, 0, 6, 8, kGrey, R::BlendMode::Add);
    Quad(pass, 2, 0, 8, 8, kGrey, R::BlendMode::Add);
    commands.passes.push_back(std::move(pass));
    commands.passes.push_back(R::TonemappingPass(TestShaderNames(), picture, std::nullopt, std::nullopt, R::Tonemapping::Method::None, R::ViewColorGrading{},
                                                 R::BlendMode::Opaque));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    const std::uint8_t sum = Byte(M::EncodeSrgb(2.0F * M::DecodeSrgb(64.0F / 255.0F)));
    CHECK_MESSAGE((p.Near(0, 0, 2, 8, kGrey) && p.Near(6, 0, 8, 8, kGrey)), "[ge-add-hdr-one] where one quad is, its light");
    CHECK_MESSAGE(p.Near(2, 0, 6, 8, R::Color8{sum, sum, sum, 255}), "[ge-add-hdr-sum] where both are, the sum of their light (" << int(sum) << ")");
}

TEST_CASE("sdl_gpu effects: Add in a 2D pass and in a full-screen pass is the same blend") {
    EffectCase c;
    R::RenderCommands commands;
    R::Pass2D flat = On(std::nullopt, R::Color8{64, 64, 64, 100});
    flat.vertices = {{{0.0F, 0.0F}, {0.0F, 0.0F}, R::Color8{128, 128, 128, 255}},
                     {{4.0F, 0.0F}, {1.0F, 0.0F}, R::Color8{128, 128, 128, 255}},
                     {{4.0F, 8.0F}, {1.0F, 1.0F}, R::Color8{128, 128, 128, 255}},
                     {{0.0F, 8.0F}, {0.0F, 1.0F}, R::Color8{128, 128, 128, 255}}};
    flat.indices = {0, 1, 2, 0, 2, 3};
    flat.draws.push_back(R::Draw2D{{}, R::BlendMode::Add, std::nullopt, 0, 6, 0});
    commands.passes.push_back(std::move(flat));
    // The right half: a full-screen pass of a constant colour 0.5 added.
    R::PassFullscreen full;
    full.shader = TestShader("test_constant");
    full.viewport = R::PixelRect{4, 0, 4, 8};
    const std::array<float, 4> half{0.5F, 0.5F, 0.5F, 1.0F};
    full.parameters.resize(sizeof(half));
    std::memcpy(full.parameters.data(), half.data(), sizeof(half));
    full.blend = R::BlendMode::Add;
    commands.passes.push_back(std::move(full));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    CHECK_MESSAGE(p.Near(0, 0, 4, 8, R::Color8{192, 192, 192, 100}), "[ge-add-2d] a 2D draw of Add: 64 + 128, the alpha kept");
    CHECK_MESSAGE(p.Near(4, 0, 8, 8, R::Color8{192, 192, 192, 100}), "[ge-add-fullscreen] a full-screen pass of Add: 64 + 127.5, the alpha kept");
}

TEST_CASE("sdl_gpu effects: a particle facing the camera is a square on each camera's picture, whichever way the camera turns") {
    EffectCase c;
    // One particle of size 2 at the world's (4, 4, 0.5); each camera sees it at its view's (4, 4).
    const M::Vec3 at{4.0F, 4.0F, 0.5F};
    const std::vector<R::Instance3D> one{Particle({2, 0, 0}, {0, 2, 0}, {0, 0, 2}, at)};
    // Camera A looks along +z; camera B is turned a quarter round y (it looks along +x), placed so that the particle is
    // at its view's (4, 4, 0.5) too.
    const M::Matrix4 a = M::MakeTranslation({0.0F, 0.0F, 0.0F});
    const M::Matrix4 turn = M::MakeRotationY(M::HalfPi);
    const M::Vec3 off = M::TransformPoint(turn, at);
    const M::Matrix4 b = M::Multiply(M::MakeTranslation({at.x - off.x, at.y - off.y, at.z - off.z}), turn);
    const std::optional<M::Matrix4> viewFromWorldB = M::Inverse(b);
    REQUIRE(viewFromWorldB.has_value());
    const Picture pa = c.Frame(Over(Particles(R::ParticleFacing::Camera, one, a)));
    const Picture pb = c.Frame(Over(Particles(R::ParticleFacing::Camera, one, b, M::Multiply(Ortho(), *viewFromWorldB))));
    REQUIRE_MESSAGE((pa.tally.skippedDraws == 0 && pb.tally.skippedDraws == 0), pa.tally.lastRefusal << pb.tally.lastRefusal);
    CHECK_MESSAGE((pa.Near(3, 3, 5, 5, kWhite) && pa.Count(kWhite) == 4), "[ge-billboard-square] camera A: the 2 x 2 square at the centre");
    CHECK_MESSAGE((pb.Near(3, 3, 5, 5, kWhite) && pb.Count(kWhite) == 4),
                  "[ge-billboard-view] camera B, turned: the same square (the quad turns to the pass's camera axes)");
    // Its front faces the camera: a material that culls back faces draws it the same.
    R::Pass3D culled = Particles(R::ParticleFacing::Camera, one, b, M::Multiply(Ortho(), *viewFromWorldB));
    culled.draws[0].cull = R::CullMode::Back;
    const Picture pc = c.Frame(Over(std::move(culled)));
    CHECK_MESSAGE((pc.Near(3, 3, 5, 5, kWhite) && pc.Count(kWhite) == 4), "[ge-billboard-front] with cull Back: its front faces the camera");
}

TEST_CASE("sdl_gpu effects: a particle's angle turns it on the picture; particles of one draw stand each at its own place") {
    EffectCase c;
    // Size 4 turned 45 degrees round the camera's z at (4, 4): a diamond reaching 2.83 from its centre.
    const float k = 4.0F * std::cos(0.78539816F);
    const std::vector<R::Instance3D> turned{Particle({k, k, 0}, {-k, k, 0}, {0, 0, 4}, {4.0F, 4.0F, 0.5F})};
    const Picture p = c.Frame(Over(Particles(R::ParticleFacing::Camera, turned, M::MakeTranslation({0, 0, 0}))));
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    CHECK_MESSAGE((p.Near(3, 3, 5, 5, kWhite) && p.Near(2, 3, 3, 4, kWhite) && p.Near(5, 4, 6, 5, kWhite)), "[ge-angle-diamond] the diamond's middle and its points");
    CHECK_MESSAGE((p.Near(2, 2, 3, 3, kBlue) && p.Near(5, 5, 6, 6, kBlue) && p.Near(2, 5, 3, 6, kBlue) && p.Near(5, 2, 6, 3, kBlue)),
                  "[ge-angle-diamond] where a square's corners would be, nothing");

    // Three particles of size 1 in one draw: a pixel each, nothing between them.
    const std::vector<R::Instance3D> three{Particle({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.5F, 0.5F, 0.5F}),
                                           Particle({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {3.5F, 4.5F, 0.5F}),
                                           Particle({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {7.5F, 7.5F, 0.5F})};
    const Picture q = c.Frame(Over(Particles(R::ParticleFacing::Camera, three, M::MakeTranslation({0, 0, 0}))));
    CHECK_MESSAGE((q.Near(0, 7, 1, 8, kWhite) && q.Near(3, 3, 4, 4, kWhite) && q.Near(7, 0, 8, 1, kWhite) && q.Count(kWhite) == 3),
                  "[ge-instances-placed] each instance of the draw at its own position, nothing elsewhere");
}

TEST_CASE("sdl_gpu effects: a particle along its velocity is long along it and turned to the camera (its position; an orthographic one's forward axis)") {
    EffectCase c;
    // Width 2, its y axis along +x, 6 long, at (4, 4); the camera at (4, 4, -100) looking along +z.
    const M::Matrix4 camera = M::MakeTranslation({4.0F, 4.0F, -100.0F});
    const std::vector<R::Instance3D> along{Particle({0, 2, 0}, {6, 0, 0}, {0, 0, 2}, {4.0F, 4.0F, 0.5F})};
    const Picture p = c.Frame(Over(Particles(R::ParticleFacing::Velocity, along, camera)));
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    CHECK_MESSAGE((p.Near(1, 3, 7, 5, kWhite) && p.Count(kWhite) == 12), "[ge-velocity-long] 6 along x, 2 across: columns 1..7, rows 3..5");
    // Its front faces the camera too (x across, y along: the Camera facing's turn, not its mirror).
    R::Pass3D culled = Particles(R::ParticleFacing::Velocity, along, camera);
    culled.draws[0].cull = R::CullMode::Back;
    const Picture pc = c.Frame(Over(std::move(culled)));
    CHECK_MESSAGE(pc.Count(kWhite) == 12, "[ge-velocity-front] with cull Back: its front faces the camera");

    // Its velocity along the line of sight: no axis across it; drawn as a square of its width facing the camera.
    const std::vector<R::Instance3D> towards{Particle({2, 0, 0}, {0, 0, 6}, {0, 0, 0}, {4.0F, 4.0F, 0.5F})};
    const Picture q = c.Frame(Over(Particles(R::ParticleFacing::Velocity, towards, camera)));
    REQUIRE_MESSAGE(q.tally.skippedDraws == 0, q.tally.lastRefusal);
    CHECK_MESSAGE((q.Near(3, 3, 5, 5, kWhite) && q.Count(kWhite) == 4), "[ge-velocity-fallback] along the line of sight: the 2 x 2 square facing the camera");

    // An orthographic camera's position does not turn it: placed below it (Below), the quad still faces against the
    // camera's forward axis, the line of sight of every point.
    const Picture s = c.Frame(Over(Particles(R::ParticleFacing::Velocity, along, Below())));
    REQUIRE_MESSAGE(s.tally.skippedDraws == 0, s.tally.lastRefusal);
    CHECK_MESSAGE((s.Near(1, 3, 7, 5, kWhite) && s.Count(kWhite) == 12),
                  "[ge-velocity-orthographic] an orthographic camera: its across axis faces against the forward axis, wherever the camera is");

    // A perspective camera at the origin looking along +z, 90 degrees; the particle at (2, 0, 4), 6 long along +z (the
    // line of sight's direction, not the line to the camera), 2 across. Turned to the camera's position, its across
    // axis is vertical: the quad stands in x 2 from z 1 to 7, reaching column 7 (rows 2..6) on the picture. Turned to
    // the forward axis instead, it would be a 2 x 2 square facing the camera, columns 5..7 alone. Its pixels: column 5
    // and 6 rows 3..5, column 7 rows 2..6, 8 in all.
    const std::vector<R::Instance3D> receding{Particle({2, 0, 0}, {0, 0, 6}, {0, 0, 2}, {2.0F, 0.0F, 4.0F})};
    const Picture v = c.Frame(Over(Particles(R::ParticleFacing::Velocity, receding, M::Matrix4{}, Perspective())));
    REQUIRE_MESSAGE(v.tally.skippedDraws == 0, v.tally.lastRefusal);
    CHECK_MESSAGE((v.Near(7, 2, 8, 6, kWhite) && v.Count(kWhite) == 8),
                  "[ge-velocity-camera-position] a perspective camera: its across axis faces the camera's position");
    // Its front faces the camera's position (not its mirror): with cull Back, the same.
    R::Pass3D culledV = Particles(R::ParticleFacing::Velocity, receding, M::Matrix4{}, Perspective());
    culledV.draws[0].cull = R::CullMode::Back;
    const Picture vc = c.Frame(Over(std::move(culledV)));
    CHECK_MESSAGE(vc.Count(kWhite) == 8, "[ge-velocity-perspective-front] a perspective camera, cull Back: its front faces the camera's position");
}

TEST_CASE("sdl_gpu effects: a trail's band along its way, its width across and nothing beyond; its front faces the camera; its tail fades by the texture") {
    EffectCase c;
    // From its head at (1, 4) to its tail at (7, 4); the camera at (4, 4, -100) looking along +z.
    const std::vector<R::TrailPoint> line{{{1.0F, 4.0F, 0.5F}, 0.0F}, {{7.0F, 4.0F, 0.5F}, 1.0F}};
    const M::Matrix4 camera = M::MakeTranslation({4.0F, 4.0F, -100.0F});
    const Picture p = c.Frame(Over(Band(line, Wide(), camera, Ortho())));
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    CHECK_MESSAGE((p.Near(1, 3, 7, 5, kWhite) && p.Count(kWhite) == 12), "[ge-trail-band] columns 1..7 along it, rows 3..5 across, nothing else");
    R::Pass3D culled = Band(line, Wide(), camera, Ortho());
    culled.draws[0].cull = R::CullMode::Back;
    const Picture pc = c.Frame(Over(std::move(culled)));
    CHECK_MESSAGE(pc.Count(kWhite) == 12, "[ge-trail-front] with cull Back: its front faces the camera");
    // A texture opaque on its left half (u < 0.5, the head's) and clear on its right: the tail's half is gone.
    const R::TextureId fade = c.Image(2, 1, {255, 255, 255, 255, 255, 255, 255, 0});
    const Picture pf = c.Frame(Over(Band(line, Wide(), camera, Ortho(), fade)));
    REQUIRE_MESSAGE(pf.tally.skippedDraws == 0, pf.tally.lastRefusal);
    CHECK_MESSAGE((pf.Near(1, 3, 4, 5, kWhite) && pf.Near(4, 3, 7, 5, kBlue)), "[ge-trail-fade] u goes from the head (0) to the tail (1)");
}

TEST_CASE("sdl_gpu effects: the same trail vertices on two cameras: the band turns to each; a perspective camera draws it nearer, wider, turned to its position") {
    EffectCase c;
    const std::vector<R::TrailPoint> line{{{1.0F, 4.0F, 0.5F}, 0.0F}, {{7.0F, 4.0F, 0.5F}, 1.0F}};
    // Camera A looks along +z from (4, 4, -100).
    const Picture pa = c.Frame(Over(Band(line, Wide(), M::MakeTranslation({4.0F, 4.0F, -100.0F}), Ortho())));
    // Camera B looks down (along -y) from (0, 100, -3.5): its view x is the world's x, its view y the world's z less
    // -3.5, so the band is at its view's y 4 too; depth 0..200 to 0..1.
    const M::Matrix4 down = M::Multiply(M::MakeTranslation({0.0F, 100.0F, -3.5F}), M::MakeRotationX(M::HalfPi));
    const std::optional<M::Matrix4> viewFromWorld = M::Inverse(down);
    REQUIRE(viewFromWorld.has_value());
    const M::Matrix4 deep = M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F / 200.0F}));
    const Picture pb = c.Frame(Over(Band(line, Wide(), down, M::Multiply(deep, *viewFromWorld))));
    REQUIRE_MESSAGE((pa.tally.skippedDraws == 0 && pb.tally.skippedDraws == 0), pa.tally.lastRefusal << pb.tally.lastRefusal);
    CHECK((pa.Near(1, 3, 7, 5, kWhite) && pa.Count(kWhite) == 12));
    CHECK_MESSAGE((pb.Near(1, 3, 7, 5, kWhite) && pb.Count(kWhite) == 12),
                  "[ge-trail-view] camera B, looking down: the same band (it turns across the line to the pass's camera)");

    // A perspective camera at the origin looking along +z, 90 degrees: a band 2 across, 4 away, is 2 pixels across; 2
    // away, 4.
    const std::vector<R::TrailPoint> distant{{{-3.0F, 0.0F, 4.0F}, 0.0F}, {{3.0F, 0.0F, 4.0F}, 1.0F}};
    const std::vector<R::TrailPoint> close{{{-1.5F, 0.0F, 2.0F}, 0.0F}, {{1.5F, 0.0F, 2.0F}, 1.0F}};
    const Picture pf = c.Frame(Over(Band(distant, Wide(), M::Matrix4{}, Perspective())));
    const Picture pn = c.Frame(Over(Band(close, Wide(), M::Matrix4{}, Perspective())));
    CHECK_MESSAGE((pf.Near(1, 3, 7, 5, kWhite) && pf.Count(kWhite) == 12), "[ge-trail-perspective] 4 away: columns 1..7, rows 3..5");
    CHECK_MESSAGE((pn.Near(1, 2, 7, 6, kWhite) && pn.Count(kWhite) == 24), "[ge-trail-perspective] 2 away: rows 2..6");

    // A band along the line of sight's direction (+z) at x 2, z 3..6: to the camera's position its side is vertical,
    // a band standing in x 2, columns 5..7 and rows 3..5 on the picture; to the forward axis it would lie flat in y 0,
    // edge-on to the camera at y 0.
    const std::vector<R::TrailPoint> receding{{{2.0F, 0.0F, 3.0F}, 0.0F}, {{2.0F, 0.0F, 6.0F}, 1.0F}};
    const Picture pr = c.Frame(Over(Band(receding, Wide(), M::Matrix4{}, Perspective())));
    CHECK_MESSAGE((pr.Near(5, 3, 7, 5, kWhite) && pr.Count(kWhite) == 4),
                  "[ge-trail-perspective-position] a perspective camera: the side is across the line to its position");
    // Its front faces the camera's position (not its mirror): with cull Back, the same.
    R::Pass3D culledR = Band(receding, Wide(), M::Matrix4{}, Perspective());
    culledR.draws[0].cull = R::CullMode::Back;
    const Picture prc = c.Frame(Over(std::move(culledR)));
    CHECK_MESSAGE(prc.Count(kWhite) == 4, "[ge-trail-perspective-front] a perspective camera, cull Back: its front faces the camera's position");
    // An orthographic camera placed below the band (Below): the band still faces against its forward axis (to its
    // position it would lie flat, edge-on).
    const Picture po = c.Frame(Over(Band(line, Wide(), Below(), Ortho())));
    CHECK_MESSAGE((po.Near(1, 3, 7, 5, kWhite) && po.Count(kWhite) == 12),
                  "[ge-trail-orthographic] an orthographic camera: the side is across its forward axis, wherever the camera is");
}

TEST_CASE("sdl_gpu effects: a trail point whose direction is along the line of sight takes the camera's right axis: drawn, not lost") {
    EffectCase c;
    // Along x from (1, 4) to (4, 4), then away from the camera (along +z): the last point's direction is the line of
    // sight, so its side is the camera's right axis and its vertices are (2, 4) and (6, 4). The pixel at (4.5, 3.5) is
    // covered by the last segment alone (the first ends at x 4).
    const std::vector<R::TrailPoint> line{{{1.0F, 4.0F, 0.25F}, 0.0F}, {{4.0F, 4.0F, 0.25F}, 0.5F}, {{4.0F, 4.0F, 0.75F}, 1.0F}};
    const Picture p = c.Frame(Over(Band(line, Wide(4.0F), M::MakeTranslation({4.0F, 4.0F, -100.0F}), Ortho())));
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    CHECK(p.Near(1, 2, 4, 6, kWhite));
    CHECK_MESSAGE(p.Near(4, 4, 5, 5, kWhite), "[ge-trail-sight] the segment to the point along the line of sight is drawn");
}

} // namespace GYO::Plugins::SDLGPU
