// A camera's sky and environment light on a GPU (C declaration 4.4 L4; Design Invariant RD-30; label gpu, ctest
// sdl_gpu.environment). sdl_gpu's adapter draws RenderCommands on an 8 by 8 picture and reads it back
// (GPUDevice::Capture): a 3D pass's sky (Pass3D::skybox) on a cube made in memory, seen along each axis; where it is
// drawn among the pass's draws; StandardMaterial lit by the view's environment cubes (ViewLighting::environment), each
// pixel against the CPU reference of Bevy's formulas (tests/common/render/PbrReference.hpp). The quads are the ones of
// LightingTests.cpp: x 0..8 and y 0..8 the picture, facing -Z, the camera far along -Z. Tags "[ge-...]" are the
// mutants' expectations.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/geometry/Plane.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/transform/Transform.hpp"

#include "GPUDevice.hpp"
#include "PbrReference.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"
#include "TonemappingReference.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace I = GYO::Engine::Image;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace P = GYO::Test::Pbr;
namespace T = GYO::Test::Tonemapping;

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr M::Vec3 kCamera{4.0F, 4.0F, -100.0F};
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

// Red, green and blue within the tolerance (the alpha is the blend's).
bool Close(const R::Color8 a, const R::Color8 b, const int tolerance = kTolerance) {
    const auto off = [&](const std::uint8_t x, const std::uint8_t y) { return std::abs(static_cast<int>(x) - static_cast<int>(y)) > tolerance; };
    return !off(a.r, b.r) && !off(a.g, b.g) && !off(a.b, b.b);
}

std::string Text(const R::Color8 c) {
    return std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a);
}

template <class Expected>
bool Matches(const Picture& p, const std::uint32_t x0, const std::uint32_t row0, const std::uint32_t x1, const std::uint32_t row1, Expected expected) {
    for (std::uint32_t row = row0; row < row1; ++row) {
        for (std::uint32_t x = x0; x < x1; ++x) {
            const R::Color8 got = p.At(x, row);
            const R::Color8 want = expected(x, row);
            if (!Close(got, want)) {
                MESSAGE("pixel (" << x << ", " << row << ") is " << Text(got) << ", not " << Text(want));
                return false;
            }
        }
    }
    return true;
}

struct EnvironmentCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    // A 1 x 1 cube of bytes, each face its colour (+X, -X, +Y, -Y, +Z, -Z).
    // Faces of 4 x 4 texels: a cube's filtering takes texels of the faces beside near an edge (seamless on Direct3D 12
    // and Metal), so a face of 1 texel would not be its own colour even at its centre.
    R::TextureId FacesCube(const std::array<R::Color8, 6>& faces) {
        std::vector<std::uint8_t> bytes;
        for (const R::Color8 c : faces) {
            for (int t = 0; t < 16; ++t) bytes.insert(bytes.end(), {c.r, c.g, c.b, c.a});
        }
        return live.emplace_back(textures.Create(R::TextureDesc{4, 4, R::TextureFilter::Linear, R::TextureFormat::Rgba8Unorm, 1, R::TextureShape::Cube}, bytes));
    }
    // A cube of half floats of size and levels levels, every texel of a level that level's colour (linear light).
    R::TextureId HalfCube(const std::uint32_t size, const std::vector<M::Vec3>& levels) {
        const R::TextureDesc desc{size, size, R::TextureFilter::Linear, R::TextureFormat::Rgba16Float, static_cast<std::uint32_t>(levels.size()),
                                  R::TextureShape::Cube};
        std::vector<std::uint8_t> bytes;
        for (std::uint32_t level = 0; level < desc.levels; ++level) {
            const std::uint32_t extent = R::TextureLevelExtent(size, level);
            const M::Vec3 c = levels[level];
            const std::array<std::uint16_t, 4> texel{I::ToHalf(c.x), I::ToHalf(c.y), I::ToHalf(c.z), I::ToHalf(1.0F)};
            for (std::size_t t = 0; t < std::size_t{I::kCubeFaces} * extent * extent; ++t) {
                // Little-endian, as a texture's bytes are laid out.
                for (const std::uint16_t lane : texel) bytes.insert(bytes.end(), {static_cast<std::uint8_t>(lane & 0xFFU), static_cast<std::uint8_t>(lane >> 8U)});
            }
        }
        return live.emplace_back(textures.Create(desc, bytes));
    }
    R::TextureId Plane(const R::Color8 colour) {
        return live.emplace_back(textures.Create(R::TextureDesc{1, 1, R::TextureFilter::Nearest}, std::vector<std::uint8_t>{colour.r, colour.g, colour.b, colour.a}));
    }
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
    ~EnvironmentCase() {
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

// A 3D pass on target seen through world x 0..8, y 0..8, its camera at kCamera, no curve.
R::Pass3D Scene(const std::optional<R::TextureId> target = std::nullopt) {
    R::Pass3D pass;
    pass.target = target;
    pass.clipFromWorld = M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F}));
    pass.lighting.cameraPosition = kCamera;
    pass.lighting.tonemapping = GYO_TONEMAP_NONE;
    return pass;
}

// A pass's sky of cube looking along forward (a unit axis): the pass's view to world turned to it (the axes as columns:
// right, up, forward; left-handed, right = up x forward), a 90 degree perspective undone; after the pass's draws so far.
void SkyAlong(R::Pass3D& pass, const R::TextureId cube, const M::Vec3 forward, const float brightness = 1.0F) {
    const M::Vec3 hint = std::fabs(forward.y) > 0.5F ? M::Vec3{0.0F, 0.0F, 1.0F} : M::Vec3{0.0F, 1.0F, 0.0F};
    const M::Vec3 right = M::Cross(hint, forward);
    const M::Vec3 up = M::Cross(forward, right);
    const std::array<M::Vec3, 3> axes{right, up, forward};
    for (std::size_t c = 0; c < 3; ++c) {
        pass.worldFromView.values[c * 4 + 0] = axes[c].x;
        pass.worldFromView.values[c * 4 + 1] = axes[c].y;
        pass.worldFromView.values[c * 4 + 2] = axes[c].z;
    }
    R::PassSkybox sky;
    sky.cube = cube;
    sky.brightness = brightness;
    sky.viewFromClip = *M::Inverse(M::MakePerspective(std::numbers::pi_v<float> / 2.0F, 1.0F, 0.1F, 100.0F));
    sky.drawsBefore = pass.draws.size();
    pass.skybox = sky;
}

// The rectangle x0..x1, y0..y1 at depth 0.5 facing -Z, one instance.
R::Draw3D& Quad(R::Pass3D& pass, const float x0, const float y0, const float x1, const float y1, const std::uint32_t material) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    const M::Vec3 normal{0, 0, -1};
    const M::Vec4 tangent{1, 0, 0, -1};
    pass.vertices.push_back({{x0, y0, 0.5F}, normal, {0, 1}, tangent});
    pass.vertices.push_back({{x1, y0, 0.5F}, normal, {1, 1}, tangent});
    pass.vertices.push_back({{x1, y1, 0.5F}, normal, {1, 0}, tangent});
    pass.vertices.push_back({{x0, y1, 0.5F}, normal, {0, 0}, tangent});
    R::Draw3D draw;
    draw.indexOffset = static_cast<std::uint32_t>(pass.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
    draw.indexCount = 6;
    draw.material = material;
    draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
    draw.instanceCount = 1;
    pass.instances.push_back(R::Instance3D{M::Matrix4{}, R::Color8{255, 255, 255, 255}});
    pass.draws.push_back(draw);
    return pass.draws.back();
}

R::ExtractedMaterial Standard(const R::StandardMaterial& material) {
    const R::Material3d made = R::StandardMaterialOf(material);
    R::ExtractedMaterial out;
    out.shaders = *R::ShaderIdsOf(made.shader, nullptr, TestShaderNames());
    out.parameters = std::get<std::vector<std::uint8_t>>(made.parameters);
    out.textures.assign(made.textures.size(), R::TextureId{});
    return out;
}

// A lit pixel under the view's lights and an environment whose cubes are uniform: irradiance the diffuse cube's colour,
// radiance the specular cube's at the level the surface's roughness takes, both times the intensity; the exposure, the
// view's curve, encoded.
R::Color8 EnvironmentLit(const R::StandardMaterial& material, const R::ViewLighting& view, const std::uint32_t x, const std::uint32_t row,
                         const P::D3 irradiance, const P::D3 radiance) {
    const P::D3 point{x + 0.5, 8.0 - (row + 0.5), 0.5};
    const P::D3 normal{0, 0, -1};
    const P::D3 base{material.baseColor[0], material.baseColor[1], material.baseColor[2]};
    const P::Surface s = P::SurfaceOf(point, normal, P::Normalize(P::Of(view.cameraPosition) - point), base, material.perceptualRoughness, material.metallic,
                                      material.reflectance);
    const double intensity = view.environment ? view.environment->intensity : 0.0;
    const P::D3 light = (P::Light(s, view, 1.0) + P::EnvironmentLight(s, irradiance * intensity, radiance * intensity, 1.0, 1.0)) * view.exposure;
    return T::TonemapToBytes(static_cast<T::Method>(view.tonemapping), M::Vec3{float(light.x), float(light.y), float(light.z)}, 1.0F);
}

constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kGreen{0, 255, 0, 255};
constexpr R::Color8 kBlue{0, 0, 255, 255};
constexpr R::Color8 kYellow{255, 255, 0, 255};
constexpr R::Color8 kMagenta{255, 0, 255, 255};
constexpr R::Color8 kCyan{0, 255, 255, 255};

} // namespace

TEST_CASE("sdl_gpu shaders: the sky's stages: its vertex stage reads nothing; each fragment stage its cube and its parameters") {
    namespace Abi = GYO::Engine::Render::ShaderAbi;
    const G::EmbeddedShader* vertex = G::FindEmbeddedShader(Abi::ShaderName(Abi::kSkyboxVertexSource));
    REQUIRE(vertex != nullptr);
    CHECK_MESSAGE((vertex->stage == G::ShaderStage::Vertex && vertex->resources.samplers == 0 && vertex->resources.uniformBuffers == 0),
                  "[ge-sky-abi-vertex] one triangle of no input");
    for (const std::string_view source : {Abi::kSkyboxFragmentSource, Abi::kSkyboxLinearFragmentSource}) {
        const G::EmbeddedShader* fragment = G::FindEmbeddedShader(Abi::ShaderName(source));
        REQUIRE(fragment != nullptr);
        CHECK_MESSAGE((fragment->stage == G::ShaderStage::Fragment && fragment->resources.samplers == 1 && fragment->resources.uniformBuffers == 1 &&
                       fragment->resources.storageBuffers == 0),
                      "[ge-sky-abi-fragment] " << source << ": the cube and the parameters");
    }
}

TEST_CASE("sdl_gpu environment: a sky's six faces: along +X, -X, +Y, -Y, +Z and -Z the camera sees that face; turned by its rotation") {
    EnvironmentCase c;
    const R::TextureId cube = c.FacesCube({kRed, kGreen, kBlue, kYellow, kMagenta, kCyan});
    const auto look = [&](const M::Vec3 forward, const M::Quaternion cubeFromWorld = {}) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        SkyAlong(pass, cube, forward);
        pass.skybox->cubeFromWorld = cubeFromWorld;
        commands.passes.push_back(std::move(pass));
        const Picture picture = c.Frame(commands);
        REQUIRE_MESSAGE(picture.tally.skippedDraws == 0, picture.tally.lastRefusal);
        return picture.At(4, 4);
    };
    const std::array<std::pair<M::Vec3, R::Color8>, 6> faces{{{{1, 0, 0}, kRed}, {{-1, 0, 0}, kGreen}, {{0, 1, 0}, kBlue},
                                                              {{0, -1, 0}, kYellow}, {{0, 0, 1}, kMagenta}, {{0, 0, -1}, kCyan}}};
    for (const auto& [forward, colour] : faces) {
        const R::Color8 got = look(forward);
        CHECK_MESSAGE(Close(got, colour), "[ge-sky-faces] along (" << forward.x << ", " << forward.y << ", " << forward.z << "): " << Text(got) << ", not "
                                                                   << Text(colour) << " (the cube's order; z not mirrored)");
    }
    // cubeFromWorld a quarter turn about +Y: the world's +Z is the cube's +X.
    const M::Quaternion turn = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float> / 2.0F);
    CHECK_MESSAGE(Close(look({0, 0, 1}, turn), kRed), "[ge-sky-rotation] the sky's rotation turns the direction into the cube");
}

TEST_CASE("sdl_gpu environment: the sky where nothing opaque is drawn; a transparent draw over it; its brightness; a plane as a sky not drawn") {
    EnvironmentCase c;
    const R::TextureId cube = c.FacesCube({kBlue, kBlue, kBlue, kBlue, kBlue, kBlue});
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene();
    pass.materials = {UnlitOf(R::TextureId{}), UnlitOf(R::TextureId{})};
    // Left: an opaque red quad. Right half's top: a white quad at alpha 0.5, blended.
    Quad(pass, 0, 0, 4, 8, 0);
    pass.instances.back().color = kRed;
    R::Draw3D& glass = Quad(pass, 4, 4, 8, 8, 1);
    glass.blend = R::BlendMode::Alpha;
    glass.depthWrite = false;
    pass.instances.back().color = R::Color8{255, 255, 255, 128};
    // After the opaque draw, before the blended one (render's Queue3d puts it there: PassSkybox::drawsBefore).
    SkyAlong(pass, cube, {0, 0, 1});
    pass.skybox->drawsBefore = 1;
    commands.passes.push_back(std::move(pass));
    const Picture picture = c.Frame(commands);
    REQUIRE_MESSAGE(picture.tally.skippedDraws == 0, picture.tally.lastRefusal);
    CHECK_MESSAGE(Matches(picture, 0, 0, 4, 8, [](std::uint32_t, std::uint32_t) { return kRed; }), "[ge-sky-behind] not over the opaque draw");
    CHECK_MESSAGE(Matches(picture, 4, 4, 8, 8, [](std::uint32_t, std::uint32_t) { return kBlue; }), "[ge-sky-open] the sky where nothing is drawn");
    CHECK_MESSAGE(Matches(picture, 4, 0, 8, 4, [](std::uint32_t, std::uint32_t) { return R::Color8{128, 128, 255, 255}; }),
                  "[ge-sky-before-transparent] the transparent draw blended over the sky (rows 0..4 are the top: y 4..8)");

    // Only a blended draw: the sky before it (drawsBefore 0, the first draw of the render pass), the draw over it.
    R::RenderCommands first;
    first.passes.push_back(Clear(std::nullopt));
    R::Pass3D firstPass = Scene();
    firstPass.materials = {UnlitOf(R::TextureId{})};
    SkyAlong(firstPass, cube, {0, 0, 1});
    R::Draw3D& alone = Quad(firstPass, 4, 4, 8, 8, 0);
    alone.blend = R::BlendMode::Alpha;
    alone.depthWrite = false;
    firstPass.instances.back().color = R::Color8{255, 255, 255, 128};
    first.passes.push_back(std::move(firstPass));
    const Picture skyFirst = c.Frame(first);
    REQUIRE_MESSAGE(skyFirst.tally.skippedDraws == 0, skyFirst.tally.lastRefusal);
    CHECK_MESSAGE(Matches(skyFirst, 4, 0, 8, 4, [](std::uint32_t, std::uint32_t) { return R::Color8{128, 128, 255, 255}; }),
                  "[ge-sky-first] the sky as the pass's first draw, the blended draw over it");

    // Half the brightness: the sky's light halved, then encoded.
    R::RenderCommands dim;
    dim.passes.push_back(Clear(std::nullopt));
    R::Pass3D dimPass = Scene();
    SkyAlong(dimPass, cube, {0, 0, 1}, 0.5F);
    dim.passes.push_back(std::move(dimPass));
    const R::Color8 half = T::TonemapToBytes(T::Method::None, M::Vec3{0.0F, 0.0F, 0.5F}, 1.0F);
    CHECK_MESSAGE(Close(c.Frame(dim).At(4, 4), half), "[ge-sky-brightness] the cube's light times the brightness");

    R::RenderCommands plane;
    plane.passes.push_back(Clear(std::nullopt));
    R::Pass3D planePass = Scene();
    SkyAlong(planePass, c.Plane(kGreen), {0, 0, 1});
    plane.passes.push_back(std::move(planePass));
    const Picture refused = c.Frame(plane);
    CHECK_MESSAGE((refused.tally.skippedDraws == 1 && Close(refused.At(4, 4), kBlack)), "[ge-sky-not-cube] a plane picture is no sky: not drawn, counted");
}

TEST_CASE("sdl_gpu environment: a camera's slanted nearClipPlane leaves its sky as it is") {
    EnvironmentCase c;
    const R::TextureId cube = c.FacesCube({kRed, kGreen, kBlue, kYellow, kMagenta, kCyan});
    // At the origin along +Z, wide enough to see the faces beside +Z's too; its pass is the one render makes of it.
    const auto sky = [&](const std::optional<M::Plane>& nearPlane) {
        const C::TargetSize size{{static_cast<int>(kSize.width), static_cast<int>(kSize.height)}, 1.0F};
        C::PerspectiveProjection perspective;
        perspective.verticalFov = 2.4F;
        perspective.nearClipPlane = nearPlane;
        R::ExtractedCamera camera;
        camera.entity = 1;
        camera.computed = C::Compute(C::Camera{}, C::Projection{perspective}, &size);
        camera.view = C::ViewOf(camera.computed, GYO::Engine::Transform::GlobalTransform{M::Matrix4{}});
        camera.is3d = true;
        camera.exposure = 1.0F;  // the cube's colours as they are, no curve
        camera.tonemapping = R::Tonemapping::Method::None;
        camera.skybox = R::CameraSkybox{cube, 1.0F, {}};
        std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, {}, {});
        REQUIRE((pass.has_value() && pass->skybox.has_value()));
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        commands.passes.push_back(std::move(*pass));
        const Picture picture = c.Frame(commands);
        REQUIRE_MESSAGE(picture.tally.skippedDraws == 0, picture.tally.lastRefusal);
        return picture;
    };
    const Picture plain = sky(std::nullopt);
    // As a portal's door seen from 2 before it, aside: the plane slanted both ways, some directions never meeting it.
    const Picture slanted = sky(M::MakePlane(M::Vec3{0.0F, 0.0F, 2.0F}, M::Normalize(M::Vec3{0.6F, 0.3F, 0.75F})));
    CHECK_MESSAGE((Close(plain.At(4, 4), kMagenta) && Close(plain.At(7, 4), kRed) && Close(plain.At(0, 4), kGreen) && Close(plain.At(4, 0), kBlue)),
                  "[ge-sky-near-plane-control] the picture holds +Z's face and those right, left and above it");
    CHECK_MESSAGE(Matches(slanted, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return plain.At(x, row); }),
                  "[ge-sky-near-plane] each pixel's direction as without the plane");
}

TEST_CASE("sdl_gpu environment: in a uniform white environment a white rough dielectric is the environment's light; the ambient light added besides") {
    EnvironmentCase c;
    const R::TextureId white = c.HalfCube(4, {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}});
    R::StandardMaterial rough;
    rough.baseColor = {1.0F, 1.0F, 1.0F, 1.0F};
    rough.perceptualRoughness = 1.0F;
    rough.metallic = 0.0F;
    const auto frame = [&](const M::Vec3 ambient) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.exposure = 0.0005F;
        pass.lighting.ambient = ambient;
        pass.lighting.environment = R::ViewEnvironment{white, white, 3, 1000.0F, M::Quaternion{}};
        pass.materials = {Standard(rough)};
        Quad(pass, 0, 0, 8, 8, 0);
        const R::ViewLighting view = pass.lighting;
        commands.passes.push_back(std::move(pass));
        return std::make_pair(c.Frame(commands), view);
    };
    const auto [furnace, view] = frame({0.0F, 0.0F, 0.0F});
    REQUIRE_MESSAGE(furnace.tally.skippedDraws == 0, furnace.tally.lastRefusal);
    // White furnace: all the light the surface does not reflect specularly it reflects diffusely (Fdez-Aguera's energy
    // compensation): albedo 1 x intensity x exposure, 0.5.
    const R::Color8 analytic = T::TonemapToBytes(T::Method::None, M::Vec3{0.5F, 0.5F, 0.5F}, 1.0F);
    CHECK_MESSAGE(Matches(furnace, 0, 0, 8, 8, [&](std::uint32_t, std::uint32_t) { return analytic; }),
                  "[ge-furnace] albedo x intensity x exposure (render-pipeline declaration 5.1)");
    CHECK_MESSAGE(Matches(furnace, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return EnvironmentLit(rough, view, x, row, {1, 1, 1}, {1, 1, 1}); }),
                  "[ge-furnace-reference] Bevy's formulas");
    const auto [lit, ambientView] = frame({200.0F, 100.0F, 0.0F});
    CHECK_MESSAGE(Matches(lit, 0, 0, 8, 8,
                          [&](const std::uint32_t x, const std::uint32_t row) { return EnvironmentLit(rough, ambientView, x, row, {1, 1, 1}, {1, 1, 1}); }),
                  "[ge-ambient-kept] the ambient light added besides the environment's (pbr_functions.wesl:735-756)");
    CHECK_MESSAGE(lit.At(4, 4).r > furnace.At(4, 4).r, "[ge-ambient-brighter] brighter with the ambient light");
}

TEST_CASE("sdl_gpu environment: a mirror metal takes the specular cube's first level; a rough one its last; the diffuse cube along the normal") {
    EnvironmentCase c;
    const R::TextureId black = c.HalfCube(4, {{0, 0, 0}});
    const R::TextureId levels = c.HalfCube(4, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}});
    R::StandardMaterial metal;
    metal.baseColor = {1.0F, 1.0F, 1.0F, 1.0F};
    metal.metallic = 1.0F;
    const auto frame = [&](const float roughness, const R::TextureId diffuse, const R::TextureId specular) {
        metal.perceptualRoughness = roughness;
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.exposure = 0.0005F;
        pass.lighting.environment = R::ViewEnvironment{diffuse, specular, 3, 1000.0F, M::Quaternion{}};
        pass.materials = {Standard(metal)};
        Quad(pass, 0, 0, 8, 8, 0);
        const R::ViewLighting view = pass.lighting;
        commands.passes.push_back(std::move(pass));
        return std::make_pair(c.Frame(commands), view);
    };
    const auto [mirror, mirrorView] = frame(0.0F, black, levels);
    REQUIRE_MESSAGE(mirror.tally.skippedDraws == 0, mirror.tally.lastRefusal);
    CHECK_MESSAGE(Matches(mirror, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return EnvironmentLit(metal, mirrorView, x, row, {0, 0, 0}, {1, 0, 0}); }),
                  "[ge-specular-first] roughness 0: level 0 (red)");
    const auto [rough, roughView] = frame(1.0F, black, levels);
    CHECK_MESSAGE(Matches(rough, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return EnvironmentLit(metal, roughView, x, row, {0, 0, 0}, {0, 0, 1}); }),
                  "[ge-specular-last] roughness 1: the last level (blue), perceptual roughness x (levels - 1)");
    // A dielectric between: the diffuse cube's level 0 (red), whatever its roughness.
    metal.metallic = 0.0F;
    const auto [plastic, plasticView] = frame(1.0F, levels, black);
    CHECK_MESSAGE(Matches(plastic, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return EnvironmentLit(metal, plasticView, x, row, {1, 0, 0}, {0, 0, 0}); }),
                  "[ge-diffuse-first] the diffuse cube's level 0");
}

TEST_CASE("sdl_gpu environment: the environment's cubes are read along the normal turned by its rotation; z not mirrored") {
    EnvironmentCase c;
    const R::TextureId black = c.HalfCube(4, {{0, 0, 0}});
    // The diffuse cube's faces: -Z green, -X yellow (the rest black).
    const R::TextureId faces = c.FacesCube({kBlack, R::Color8{255, 255, 0, 255}, kBlack, kBlack, kBlack, kGreen});
    R::StandardMaterial rough;
    rough.perceptualRoughness = 1.0F;
    const auto frame = [&](const M::Quaternion cubeFromWorld) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.exposure = 0.0005F;
        pass.lighting.environment = R::ViewEnvironment{faces, black, 1, 1000.0F, cubeFromWorld};
        pass.materials = {Standard(rough)};
        Quad(pass, 0, 0, 8, 8, 0);
        const R::ViewLighting view = pass.lighting;
        commands.passes.push_back(std::move(pass));
        return std::make_pair(c.Frame(commands), view);
    };
    // The quads' normal is -Z.
    const auto [straight, straightView] = frame(M::Quaternion{});
    REQUIRE_MESSAGE(straight.tally.skippedDraws == 0, straight.tally.lastRefusal);
    CHECK_MESSAGE(Matches(straight, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return EnvironmentLit(rough, straightView, x, row, {0, 1, 0}, {0, 0, 0}); }),
                  "[ge-env-direction] along -Z: the -Z face (z not mirrored)");
    // cubeFromWorld a quarter turn about +Y: the world's -Z is the cube's -X.
    const M::Quaternion turn = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float> / 2.0F);
    const auto [turned, turnedView] = frame(turn);
    CHECK_MESSAGE(Matches(turned, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return EnvironmentLit(rough, turnedView, x, row, {1, 1, 0}, {0, 0, 0}); }),
                  "[ge-env-rotation] turned: the -X face");
}

TEST_CASE("sdl_gpu environment: on a Hdr picture the sky and the environment's light are linear, the tonemapping and output passes encode them: as on bytes") {
    EnvironmentCase c;
    const R::TextureId picture = c.HdrPicture();
    const R::TextureId sky = c.FacesCube({kBlue, kBlue, kBlue, kBlue, kBlue, kBlue});
    const R::TextureId white = c.HalfCube(4, {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}});
    R::StandardMaterial rough;
    rough.perceptualRoughness = 1.0F;
    const auto scene = [&](const std::optional<R::TextureId> target) {
        R::Pass3D pass = Scene(target);
        pass.lighting.tonemapping = GYO_TONEMAP_REINHARD;
        pass.lighting.exposure = 0.0005F;
        pass.lighting.environment = R::ViewEnvironment{white, white, 3, 1000.0F, M::Quaternion{}};
        SkyAlong(pass, sky, {0, 0, 1}, 2.0F);
        pass.materials = {Standard(rough)};
        Quad(pass, 0, 0, 4, 8, 0);
        return pass;
    };
    R::RenderCommands direct;
    direct.passes.push_back(Clear(std::nullopt));
    direct.passes.push_back(scene(std::nullopt));
    const Picture bytes = c.Frame(direct);
    REQUIRE_MESSAGE(bytes.tally.skippedDraws == 0, bytes.tally.lastRefusal);
    R::RenderCommands hdr;
    hdr.passes.push_back(Clear(picture));
    hdr.passes.push_back(scene(picture));
    AppendTonemapped(hdr, picture, c.HdrPicture(), R::Tonemapping::Method::Reinhard, R::ViewColorGrading{});
    const Picture throughPass = c.Frame(hdr);
    REQUIRE_MESSAGE(throughPass.tally.skippedDraws == 0, throughPass.tally.lastRefusal);
    const R::Color8 skyBytes = T::TonemapToBytes(T::Method::Reinhard, M::Vec3{0.0F, 0.0F, 2.0F}, 1.0F);
    CHECK_MESSAGE((Close(bytes.At(6, 4), skyBytes) && Close(throughPass.At(6, 4), skyBytes)),
                  "[ge-sky-curve] the sky through the camera's curve once: in its shader on bytes, in the tonemapping pass on a Hdr picture");
    CHECK_MESSAGE(Matches(throughPass, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return bytes.At(x, row); }),
                  "[ge-hdr-as-bytes] the same picture both ways");
}

} // namespace GYO::Plugins::SDLGPU
