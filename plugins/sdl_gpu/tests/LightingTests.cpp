// Lights and StandardMaterial on a GPU (render-pipeline declaration 19.4 L6; Design Invariants RD-17, RD-18; label gpu,
// ctest sdl_gpu.lighting). sdl_gpu's adapter draws RenderCommands on an 8 by 8 picture and reads it back
// (GPUDevice::Capture): 3D draws of StandardMaterial (the embedded standard*.frag shaders, its parameters as render's
// StandardMaterialOf packs them) under a view's lights (Pass3D::lighting), each pixel compared with the CPU reference
// of Bevy's formulas (tests/common/render/PbrReference.hpp) at the pixel's centre. The world is the one of
// Pass3DTests.cpp: x 0..8 and y 0..8 are the picture, one unit a pixel, y 0 at the bottom row; the quads face -Z, the
// camera far along -Z. Tags "[gl-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/image/ImageData.hpp"

#include "GPUDevice.hpp"
#include "PbrReference.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"
#include "TonemappingReference.hpp"
#include "ColorGradingReference.hpp"
#include "engine/render/Lights.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace P = GYO::Test::Pbr;
namespace T = GYO::Test::Tonemapping;

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};
// Far along -Z, so the view direction is nearly the same at every pixel (it is computed at each one all the same).
constexpr M::Vec3 kCamera{4.0F, 4.0F, -100.0F};
// The tolerance of a lit pixel against the reference, in bytes (render-pipeline declaration 19.4).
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

// The world point at a pixel's centre on the plane z 0.5.
P::D3 PixelPoint(const std::uint32_t x, const std::uint32_t row) { return {x + 0.5, 8.0 - (row + 0.5), 0.5}; }

struct LightingCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    R::TextureId Pixel(const R::Color8 colour, const R::TextureFormat format = R::TextureFormat::Rgba8Unorm) {
        const std::vector<std::uint8_t> pixel{colour.r, colour.g, colour.b, colour.a};
        return live.emplace_back(textures.Create(R::TextureDesc{1, 1, R::TextureFilter::Nearest, format}, pixel));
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
    ~LightingCase() {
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

// The rectangle x0..x1, y0..y1 at depth 0.5 facing -Z (normal given), uv upright, tangent where u grows (w: -1, so
// w * cross(N, T) is up: Model::GenerateTangents's on this quad), one instance of world and colour.
R::Draw3D& Quad(R::Pass3D& pass, const float x0, const float y0, const float x1, const float y1, const std::uint32_t material,
                const M::Matrix4& world = {}, const R::Color8 colour = kWhite, const M::Vec3 normal = {0, 0, -1},
                const M::Vec4 tangent = {1, 0, 0, -1}) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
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
    pass.instances.push_back(R::Instance3D{world, colour});
    pass.draws.push_back(draw);
    return pass.draws.back();
}

// StandardMaterial as a frame draws it: render's StandardMaterialOf's shaders and parameters, the given textures (in
// its order; TextureId{} the white one).
R::ExtractedMaterial Standard(const R::StandardMaterial& material, const std::array<R::TextureId, 4>& textures = {}) {
    const R::Material3d made = R::StandardMaterialOf(material);
    R::ExtractedMaterial out;
    out.shaders = *R::ShaderIdsOf(made.shader, nullptr, TestShaderNames());
    out.parameters = std::get<std::vector<std::uint8_t>>(made.parameters);
    out.textures.assign(textures.begin(), textures.begin() + static_cast<std::ptrdiff_t>(made.textures.size()));
    return out;
}

// A StandardMaterial that has a normal map: its flag comes from the picture being there (any picture; the one drawn is
// given to Standard as a TextureId).
R::StandardMaterial WithNormalMap(R::StandardMaterial material) {
    material.normalMapTexture = std::make_shared<const Engine::Image::ImageData>(1, 1, Engine::Image::ColorSpace::Linear,
                                                                                  std::vector<std::uint8_t>{128, 128, 255, 255});
    return material;
}

P::D3 Linear(const R::Color8 c) {
    return {M::DecodeSrgb(c.r / 255.0F), M::DecodeSrgb(c.g / 255.0F), M::DecodeSrgb(c.b / 255.0F)};
}
P::D3 Unorm(const R::Color8 c) { return {c.r / 255.0, c.g / 255.0, c.b / 255.0}; }

// What one lit pixel is: the material (its parameters), the base texel (linear), the ORM texel, the normal (unit, in
// the world), at a point, under the view's lights, the exposure applied and the view's curve, encoded.
struct Shading {
    R::StandardMaterial material;
    P::D3 baseTexel{1, 1, 1};
    P::D3 orm{1, 1, 1};
    P::D3 instance{1, 1, 1};
    P::D3 emissiveTexel{1, 1, 1};
};
R::Color8 Lit(const Shading& s, const R::ViewLighting& view, const P::D3 point, const P::D3 normal) {
    const P::D3 base = P::D3{s.material.baseColor[0], s.material.baseColor[1], s.material.baseColor[2]} * s.baseTexel * s.instance;
    const P::D3 V = P::Normalize(P::Of(view.cameraPosition) - point);
    const P::Surface surface = P::SurfaceOf(point, normal, V, base, s.material.perceptualRoughness * s.orm.y, s.material.metallic * s.orm.z,
                                            s.material.reflectance);
    const double exposure = view.exposure;
    const double emissiveScale = 1.0 + (exposure - 1.0) * s.material.emissiveExposureWeight;
    const P::D3 emitted = P::D3{s.material.emissive[0], s.material.emissive[1], s.material.emissive[2]} * s.emissiveTexel *
                          (s.material.baseColor[3] * emissiveScale);
    const P::D3 light = P::Light(surface, view, s.orm.x) * exposure + emitted;
    return T::TonemapToBytes(static_cast<T::Method>(view.tonemapping), M::Vec3{float(light.x), float(light.y), float(light.z)},
                             s.material.baseColor[3]);
}

} // namespace

TEST_CASE("sdl_gpu shaders: StandardMaterial's shaders use what render's material and lighting ABI says") {
    namespace Abi = GYO::Engine::Render::ShaderAbi;
    struct Expected {
        std::string_view name;
        std::uint32_t textures;
        std::uint32_t viewTextures;
        std::uint32_t storageBuffers;
    };
    // Lit: its four textures and the view's shadows, point shadows, environment cubes and ambient occlusion, the view
    // textures it reads (C declaration 1.2 point 1; the user's Q3 C; C2 3.3 point 7; C3 4.3 point 4; C4 5.3), the lights' two buffers.
    // Unlit: its base colour texture, the view's (directional) shadows and the view's buffer alone, for the camera's fog and its
    // shadowed inscattering (D declaration 1.3 point 3, Q-D1-1 A; 6.3, Q-RC-D1-2-1 A; the view's buffer without the point lights, Q-B4-4).
    constexpr std::uint32_t kLit = Abi::ViewTextureBit(Abi::kViewShadowsTexture) | Abi::ViewTextureBit(Abi::kViewPointShadowsTexture) |
                                   Abi::ViewTextureBit(Abi::kViewEnvironmentDiffuseTexture) |
                                   Abi::ViewTextureBit(Abi::kViewEnvironmentSpecularTexture) | Abi::ViewTextureBit(Abi::kViewAmbientOcclusionTexture);
    constexpr std::uint32_t kUnlit = Abi::ViewTextureBit(Abi::kViewShadowsTexture);
    for (const Expected& e : {Expected{"standard.frag", Abi::kStandardTextures, kLit, 2}, Expected{"standard_linear.frag", Abi::kStandardTextures, kLit, 2},
                              Expected{"standard_unlit.frag", 1, kUnlit, 1}, Expected{"standard_unlit_linear.frag", 1, kUnlit, 1}}) {
        const G::EmbeddedShader* shader = G::FindEmbeddedShader(e.name);
        REQUIRE_MESSAGE(shader != nullptr, "[gl-abi-carried] " << e.name);
        const std::uint32_t textures = e.textures;
        CHECK_MESSAGE((shader->stage == G::ShaderStage::Fragment && shader->resources.samplers == Abi::MaterialSamplers(textures, e.viewTextures) &&
                       shader->resources.viewTextures == e.viewTextures && shader->resources.uniformBuffers == 1 &&
                       shader->resources.storageTextures == 0 && shader->resources.storageBuffers == e.storageBuffers),
                      "[gl-abi-resources] " << e.name << ": its textures (and the view's shadows, with its point shadows, environment and occlusion when lit), its parameters, the lights when lit (the view's alone when unlit), no linear colour");
    }
    CHECK_MESSAGE((Abi::LightingStorageBuffersAccepted(0) && Abi::LightingStorageBuffersAccepted(1) && Abi::LightingStorageBuffersAccepted(2) &&
                   !Abi::LightingStorageBuffersAccepted(3)),
                  "[gl-abi-accepted] a shader declares none of the lights' buffers, the view's, or both");
    const G::EmbeddedShader* vertex = G::FindEmbeddedShader("mesh3d.vert");
    REQUIRE(vertex != nullptr);
    CHECK_MESSAGE((vertex->resources.uniformBuffers == Abi::kMesh3DVertexUniformBuffers && vertex->resources.storageBuffers == 0),
                  "[gl-abi-vertex] the 3D vertex stage still takes the view alone");
}

TEST_CASE("sdl_gpu lighting: a directional; a point; a spot and an ambient light each light a surface as Bevy's formulas do") {
    LightingCase c;
    const Shading shading{};
    struct Light {
        std::string tag;
        R::ViewLighting lighting;
    };
    std::vector<Light> lights;
    {
        R::ViewLighting l;
        l.directional.push_back(R::ViewDirectionalLight{M::Normalize(M::Vec3{0.3F, 0.5F, -0.8F}), {1.2F, 1.0F, 0.8F}, std::nullopt});
        l.ambient = {0.02F, 0.02F, 0.02F};
        lights.push_back({"[gl-directional]", l});
    }
    {
        R::ViewLighting l;
        R::ViewPointLight p;
        p.position = {2.0F, 6.0F, -1.5F};
        p.inverseSquareRange = 1.0F / 36.0F;
        p.colour = {4.0F, 3.5F, 3.0F};
        l.points.push_back(p);
        l.ambient = {0.02F, 0.02F, 0.02F};
        lights.push_back({"[gl-point]", l});
    }
    {
        R::ViewLighting l;
        R::ViewPointLight p;
        p.position = {4.0F, 4.0F, -3.0F};
        p.inverseSquareRange = 1.0F / 100.0F;
        p.colour = {9.0F, 9.0F, 9.0F};
        p.spotDirection = {0.0F, 0.0F, 1.0F};
        const float cosOuter = std::cos(0.35F);
        p.spotScale = 1.0F / (std::cos(0.15F) - cosOuter);
        p.spotOffset = -cosOuter * p.spotScale;
        l.points.push_back(p);
        l.ambient = {0.02F, 0.02F, 0.02F};
        lights.push_back({"[gl-spot]", l});
    }
    {
        R::ViewLighting l;
        l.ambient = {0.4F, 0.25F, 0.1F};
        lights.push_back({"[gl-ambient]", l});
    }
    for (const Light& light : lights) {
        CAPTURE(light.tag);
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.directional = light.lighting.directional;
        pass.lighting.points = light.lighting.points;
        pass.lighting.ambient = light.lighting.ambient;
        pass.materials = {Standard(shading.material)};
        Quad(pass, 0, 0, 8, 8, 0);
        const R::ViewLighting view = pass.lighting;
        commands.passes.push_back(std::move(pass));
        const Picture p = c.Frame(commands);
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, light.tag << " " << p.tally.lastRefusal);
        CHECK_MESSAGE(Matches(p, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, view, PixelPoint(x, row), {0, 0, -1}); }),
                      light.tag << " every pixel is the reference's");
    }
}

TEST_CASE("sdl_gpu lighting: past a point light's range and outside a spot light's cone only the ambient light is left") {
    LightingCase c;
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene();
    R::ViewPointLight point;
    point.position = {1.0F, 7.0F, -0.5F};
    point.inverseSquareRange = 1.0F / 9.0F;
    point.colour = {20.0F, 20.0F, 20.0F};
    R::ViewPointLight spot;
    spot.position = {6.5F, 2.5F, -2.0F};
    spot.inverseSquareRange = 1.0F / 100.0F;
    spot.colour = {20.0F, 20.0F, 20.0F};
    spot.spotDirection = {0.0F, 0.0F, 1.0F};
    spot.spotScale = 1.0F / (std::cos(0.1F) - std::cos(0.2F));
    spot.spotOffset = -std::cos(0.2F) * spot.spotScale;
    pass.lighting.points = {point, spot};
    pass.lighting.ambient = {0.1F, 0.1F, 0.1F};
    pass.materials = {Standard(R::StandardMaterial{})};
    Quad(pass, 0, 0, 8, 8, 0);
    const R::ViewLighting view = pass.lighting;
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    R::ViewLighting ambientOnly;
    ambientOnly.cameraPosition = kCamera;
    ambientOnly.ambient = view.ambient;
    const Shading shading{};
    // (2.5, 0.5): 4.9 from the point light (past 3), off the spot light's axis by far more than its cone.
    CHECK_MESSAGE(Close(p.At(2, 7), Lit(shading, ambientOnly, PixelPoint(2, 7), {0, 0, -1})), "[gl-range] past the range: the ambient light alone");
    CHECK_MESSAGE((Close(p.At(0, 0), Lit(shading, view, PixelPoint(0, 0), {0, 0, -1})) && p.At(0, 0).r > p.At(2, 7).r + 8),
                  "[gl-range-inside] within the range: lit");
    CHECK_MESSAGE((Close(p.At(6, 5), Lit(shading, view, PixelPoint(6, 5), {0, 0, -1})) && p.At(6, 5).r > p.At(2, 7).r + 8),
                  "[gl-cone-inside] on the spot light's axis: lit");
    CHECK_MESSAGE(Close(p.At(4, 5), Lit(shading, ambientOnly, PixelPoint(4, 5), {0, 0, -1})), "[gl-cone] outside the cone: the ambient light alone");
}

TEST_CASE("sdl_gpu lighting: a normal map tilts the surface towards its green; flipped for DirectX's; without tangents it is left out") {
    LightingCase c;
    // A tangent-space normal tilted up (green high): (0, 0.71, 0.71).
    const R::TextureId tilted = c.Pixel(R::Color8{128, 218, 218, 255});
    const M::Vec3 above = M::Normalize(M::Vec3{0.0F, 0.8F, -0.6F});
    const M::Vec3 below = M::Normalize(M::Vec3{0.0F, -0.8F, -0.6F});
    const auto frame = [&](const R::StandardMaterial& material, const M::Vec3 towardLight, const M::Vec4 tangent) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.directional.push_back(R::ViewDirectionalLight{towardLight, {2.0F, 2.0F, 2.0F}, std::nullopt});
        pass.materials = {Standard(material, {R::TextureId{}, R::TextureId{}, R::TextureId{}, tilted})};
        Quad(pass, 0, 0, 8, 8, 0, {}, kWhite, {0, 0, -1}, tangent);
        commands.passes.push_back(std::move(pass));
        return c.Frame(commands);
    };
    const R::StandardMaterial mapped = WithNormalMap(R::StandardMaterial{});
    R::StandardMaterial flipped = mapped;
    flipped.flipNormalMapY = true;
    const M::Vec4 tangent{1, 0, 0, -1};
    const Picture fromAbove = frame(mapped, above, tangent);
    const Picture fromBelow = frame(mapped, below, tangent);
    REQUIRE_MESSAGE(fromAbove.tally.skippedDraws == 0, fromAbove.tally.lastRefusal);
    CHECK_MESSAGE(fromAbove.At(4, 4).r > fromBelow.At(4, 4).r + 20, "[gl-normal-map-side] tilted up: lit from above, not from below");
    // The tilted normal in the world: T +X, B up (+Y), N -Z.
    const P::D3 Nt{2.0 * 128 / 255 - 1, 2.0 * 218 / 255 - 1, 2.0 * 218 / 255 - 1};
    const P::D3 tiltedUp = P::Normalize(P::D3{1, 0, 0} * Nt.x + P::D3{0, 1, 0} * Nt.y + P::D3{0, 0, -1} * Nt.z);
    R::ViewLighting view;
    view.cameraPosition = kCamera;
    view.directional.push_back(R::ViewDirectionalLight{above, {2.0F, 2.0F, 2.0F}, std::nullopt});
    Shading shading{};
    shading.material = mapped;
    CHECK_MESSAGE(Matches(fromAbove, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, view, PixelPoint(x, row), tiltedUp); }),
                  "[gl-normal-map] the map's normal through the tangent space");
    const Picture flippedAbove = frame(flipped, above, tangent);
    const Picture flippedBelow = frame(flipped, below, tangent);
    CHECK_MESSAGE(flippedBelow.At(4, 4).r > flippedAbove.At(4, 4).r + 20, "[gl-normal-map-flip] DirectX's green: tilted down");
    // A mesh without tangents: the normal map is left out, the surface as one without a map.
    const Picture bare = frame(mapped, above, M::Vec4{});
    CHECK_MESSAGE(Matches(bare, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, view, PixelPoint(x, row), {0, 0, -1}); }),
                  "[gl-normal-map-no-tangent] no tangent: the vertex normal");
}

TEST_CASE("sdl_gpu lighting: a BC5 normal map (x and y alone) lights as the same map in RGBA8: z is made again from x and y") {
    // render-pipeline F declaration 1.3 point 9, F1-T9.
    LightingCase c;
    const R::TextureId rgba8 = c.Pixel(R::Color8{128, 218, 218, 255});
    // One 4 x 4 BC5 block of (128, 218): two BC4 halves, each its first value and every index 0. Sampled, its blue is 0.
    std::vector<std::uint8_t> block(16, 0);
    block[0] = 128;
    block[8] = 218;
    const R::TextureId bc5 = c.live.emplace_back(c.textures.Create(R::TextureDesc{4, 4, R::TextureFilter::Nearest, R::TextureFormat::Bc5RgUnorm}, block));
    const M::Vec3 above = M::Normalize(M::Vec3{0.0F, 0.8F, -0.6F});
    const auto frame = [&](const R::TextureId map) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.directional.push_back(R::ViewDirectionalLight{above, {2.0F, 2.0F, 2.0F}, std::nullopt});
        pass.materials = {Standard(WithNormalMap(R::StandardMaterial{}), {R::TextureId{}, R::TextureId{}, R::TextureId{}, map})};
        Quad(pass, 0, 0, 8, 8, 0);
        commands.passes.push_back(std::move(pass));
        return c.Frame(commands);
    };
    const Picture fromRgba8 = frame(rgba8);
    const Picture fromBc5 = frame(bc5);
    REQUIRE_MESSAGE((fromBc5.tally.refusedAsks == 0 && fromBc5.tally.skippedDraws == 0), fromBc5.tally.lastRefusal);
    CHECK_MESSAGE(Matches(fromBc5, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return fromRgba8.At(x, row); }),
                  "[gl-normal-map-bc5] the BC5 map lights as the RGBA8 one");
}

TEST_CASE("sdl_gpu lighting: a scale not the same on every axis turns normals by the inverse-transpose") {
    LightingCase c;
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene();
    const M::Vec3 towardLight{0.0F, 1.0F, 0.0F};
    pass.lighting.directional.push_back(R::ViewDirectionalLight{towardLight, {2.0F, 2.0F, 2.0F}, std::nullopt});
    pass.materials = {Standard(R::StandardMaterial{})};
    // A normal leaning up, the quad stretched twice up: its normal leans less (0, 0.5, -1), not more (0, 2, -1).
    const M::Vec3 leaning{0.0F, 0.70710678F, -0.70710678F};
    const M::Matrix4 stretched = M::MakeScale({1.0F, 2.0F, 1.0F});
    Quad(pass, 0, 0, 8, 4, 0, stretched, kWhite, leaning, M::Vec4{});
    const R::ViewLighting view = pass.lighting;
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    const M::Vec3 turned = R::TransformNormal(stretched, leaning);
    CHECK_MESSAGE(Matches(p, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) {
                      const P::D3 point = PixelPoint(x, row);
                      return Lit(Shading{}, view, point, P::Of(turned));
                  }),
                  "[gl-normal-inverse-transpose] the normal by the inverse-transpose");
}

TEST_CASE("sdl_gpu lighting: the ORM picture's red; green and blue are the occlusion; the roughness and the metallic") {
    LightingCase c;
    R::StandardMaterial material;
    material.baseColor = {0.8F, 0.5F, 0.2F, 1.0F};
    material.perceptualRoughness = 1.0F;
    material.metallic = 1.0F;
    const std::array<R::Color8, 4> orms{R::Color8{255, 255, 255, 255}, R::Color8{102, 255, 255, 255}, R::Color8{255, 51, 255, 255},
                                        R::Color8{255, 255, 0, 255}};
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene();
    pass.lighting.directional.push_back(R::ViewDirectionalLight{M::Normalize(M::Vec3{0.2F, 0.3F, -0.9F}), {1.5F, 1.5F, 1.5F}, std::nullopt});
    pass.lighting.ambient = {0.4F, 0.4F, 0.4F};
    for (std::uint32_t i = 0; i < 4; ++i) {
        pass.materials.push_back(Standard(material, {R::TextureId{}, R::TextureId{}, c.Pixel(orms[i]), R::TextureId{}}));
        Quad(pass, 2.0F * static_cast<float>(i), 0, 2.0F * static_cast<float>(i + 1), 8, i);
    }
    const R::ViewLighting view = pass.lighting;
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    const std::array<std::string, 4> tags{"[gl-orm-white]", "[gl-orm-occlusion]", "[gl-orm-roughness]", "[gl-orm-metallic]"};
    for (std::uint32_t i = 0; i < 4; ++i) {
        CAPTURE(tags[i]);
        Shading shading;
        shading.material = material;
        shading.orm = Unorm(orms[i]);
        CHECK_MESSAGE(Matches(p, 2 * i, 0, 2 * i + 2, 8,
                              [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, view, PixelPoint(x, row), {0, 0, -1}); }),
                      tags[i]);
    }
    CHECK_MESSAGE(p.At(2, 4).r < p.At(0, 4).r, "[gl-orm-occlusion-darker] less occlusion is less ambient light");
}

TEST_CASE("sdl_gpu lighting: the exposure scales the lit light; not the unlit materials; and the emissive light by its weight") {
    LightingCase c;
    R::StandardMaterial lit;
    lit.baseColor = {0.6F, 0.6F, 0.6F, 1.0F};
    lit.emissive = {0.2F, 0.1F, 0.0F};
    const auto frame = [&](const float exposure) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.exposure = exposure;
        pass.lighting.directional.push_back(R::ViewDirectionalLight{M::Vec3{0.0F, 0.0F, -1.0F}, {0.8F, 0.8F, 0.8F}, std::nullopt});
        pass.materials = {Standard(lit), UnlitOf(R::TextureId{})};
        Quad(pass, 0, 0, 4, 8, 0);
        Quad(pass, 4, 0, 8, 8, 1, {}, R::Color8{200, 100, 50, 255});
        const R::ViewLighting view = pass.lighting;
        commands.passes.push_back(std::move(pass));
        return std::make_pair(c.Frame(commands), view);
    };
    const auto [full, fullView] = frame(1.0F);
    const auto [half, halfView] = frame(0.5F);
    Shading shading;
    shading.material = lit;
    CHECK_MESSAGE(Matches(full, 0, 0, 4, 8, [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, fullView, PixelPoint(x, row), {0, 0, -1}); }),
                  "[gl-exposure-one] exposure 1");
    CHECK_MESSAGE(Matches(half, 0, 0, 4, 8, [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, halfView, PixelPoint(x, row), {0, 0, -1}); }),
                  "[gl-exposure-half] half the lit light, the emissive light (weight 0) as it was");
    CHECK_MESSAGE((half.At(1, 4).r < full.At(1, 4).r), "[gl-exposure-darker] a smaller exposure is a darker lit surface");
    CHECK_MESSAGE((Close(half.At(6, 4), R::Color8{200, 100, 50, 255}, 1) && Close(full.At(6, 4), R::Color8{200, 100, 50, 255}, 1)),
                  "[gl-exposure-unlit] the unlit material is not exposed");
    shading.material.emissiveExposureWeight = 1.0F;
    lit.emissiveExposureWeight = 1.0F;
    const auto [weighted, weightedView] = frame(0.5F);
    CHECK_MESSAGE(Matches(weighted, 0, 0, 4, 8,
                          [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, weightedView, PixelPoint(x, row), {0, 0, -1}); }),
                  "[gl-emissive-weight] weight 1: the emissive light exposed too");
}

TEST_CASE("sdl_gpu lighting: StandardMaterial's unlit multiplies its colours as linear light; lit by nothing") {
    LightingCase c;
    R::StandardMaterial unlit;
    unlit.unlit = true;
    unlit.baseColor = {0.5F, 1.0F, 0.25F, 1.0F};
    const R::Color8 texel{128, 128, 128, 255};
    const R::TextureId grey = c.Pixel(texel, R::TextureFormat::Rgba8UnormSrgb);
    const R::Color8 instance{255, 128, 255, 255};
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene();
    pass.lighting.directional.push_back(R::ViewDirectionalLight{M::Vec3{0.0F, 0.0F, -1.0F}, {5.0F, 5.0F, 5.0F}, std::nullopt});
    pass.lighting.exposure = 0.1F;
    pass.materials = {Standard(unlit, {grey})};
    Quad(pass, 0, 0, 8, 8, 0, {}, instance);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    const P::D3 colour = P::D3{0.5, 1.0, 0.25} * Linear(texel) * Linear(instance);
    const auto byte = [](const double v) { return static_cast<std::uint8_t>(std::lround(std::clamp(M::EncodeSrgb(float(v)), 0.0F, 1.0F) * 255.0F)); };
    const R::Color8 expected{byte(colour.x), byte(colour.y), byte(colour.z), 255};
    CHECK_MESSAGE(Matches(p, 0, 0, 8, 8, [&](std::uint32_t, std::uint32_t) { return expected; }),
                  "[gl-unlit] base colour x texture x instance colour in linear light, encoded; no light, no exposure, no curve");
}

TEST_CASE("sdl_gpu lighting: on a target of bytes the shader tonemaps with the camera's curve; on a Hdr picture the pass does; once") {
    LightingCase c;
    const R::TextureId picture = c.HdrPicture();
    const R::TextureId mapped = c.HdrPicture();
    R::StandardMaterial bright;
    bright.baseColor = {0.9F, 0.7F, 0.5F, 1.0F};
    const auto scene = [&](const std::optional<R::TextureId> target) {
        R::Pass3D pass = Scene(target);
        pass.lighting.tonemapping = GYO_TONEMAP_REINHARD;
        pass.lighting.directional.push_back(R::ViewDirectionalLight{M::Vec3{0.0F, 0.0F, -1.0F}, {6.0F, 6.0F, 6.0F}, std::nullopt});
        pass.lighting.ambient = {0.1F, 0.1F, 0.1F};
        pass.materials = {Standard(bright)};
        Quad(pass, 0, 0, 8, 8, 0);
        return pass;
    };
    R::RenderCommands direct;
    direct.passes.push_back(Clear(std::nullopt));
    direct.passes.push_back(scene(std::nullopt));
    const R::ViewLighting view = std::get<R::Pass3D>(direct.passes.back()).lighting;
    const Picture inShader = c.Frame(direct);
    Shading shading;
    shading.material = bright;
    CHECK_MESSAGE(Matches(inShader, 0, 0, 8, 8, [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, view, PixelPoint(x, row), {0, 0, -1}); }),
                  "[gl-tonemap-in-shader] the camera's curve in the shader, then encoded");
    R::RenderCommands hdr;
    hdr.passes.push_back(Clear(picture));
    hdr.passes.push_back(scene(picture));
    AppendTonemapped(hdr, picture, mapped, R::Tonemapping::Method::Reinhard, R::ViewColorGrading{});
    const Picture throughPass = c.Frame(hdr);
    REQUIRE_MESSAGE(throughPass.tally.skippedDraws == 0, throughPass.tally.lastRefusal);
    CHECK_MESSAGE(Matches(throughPass, 0, 0, 8, 8,
                          [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, view, PixelPoint(x, row), {0, 0, -1}); }),
                  "[gl-tonemap-once] linear light on the picture, the curve once in the tonemapping pass");
}

TEST_CASE("sdl_gpu lighting: the base colour and emissive pictures and the instance colour as linear light; a back face of both faces and a mesh without normals lit as the front") {
    LightingCase c;
    const R::Color8 baseTexel{200, 150, 100, 255};
    const R::Color8 emissiveTexel{128, 64, 255, 255};
    const R::Color8 instance{255, 200, 128, 255};
    const R::TextureId base = c.Pixel(baseTexel, R::TextureFormat::Rgba8UnormSrgb);
    const R::TextureId glow = c.Pixel(emissiveTexel, R::TextureFormat::Rgba8UnormSrgb);
    R::StandardMaterial material;
    material.emissive = {0.3F, 0.3F, 0.3F};
    material.cull = R::CullMode::None;
    R::RenderCommands commands;
    commands.passes.push_back(Clear(std::nullopt));
    R::Pass3D pass = Scene();
    pass.lighting.directional.push_back(R::ViewDirectionalLight{M::Normalize(M::Vec3{0.2F, 0.4F, -0.9F}), {1.5F, 1.5F, 1.5F}, std::nullopt});
    pass.lighting.ambient = {0.05F, 0.05F, 0.05F};
    pass.materials = {Standard(material, {base, glow, R::TextureId{}, R::TextureId{}})};
    // Left: the front. Middle: the same seen from its back (wound the other way, its normal away from the camera).
    // Right: no normals.
    Quad(pass, 0, 0, 3, 8, 0, {}, instance);
    R::Draw3D& back = Quad(pass, 3, 0, 6, 8, 0, {}, instance, {0, 0, 1});
    std::swap(pass.indices[back.indexOffset + 1], pass.indices[back.indexOffset + 2]);
    std::swap(pass.indices[back.indexOffset + 4], pass.indices[back.indexOffset + 5]);
    Quad(pass, 6, 0, 8, 8, 0, {}, instance, {0, 0, 0});
    for (R::Draw3D& draw : pass.draws) draw.cull = R::CullMode::None;
    const R::ViewLighting view = pass.lighting;
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
    Shading shading;
    shading.material = material;
    shading.baseTexel = Linear(baseTexel);
    shading.instance = Linear(instance);
    shading.emissiveTexel = Linear(emissiveTexel);
    const auto front = [&](const std::uint32_t x, const std::uint32_t row) { return Lit(shading, view, PixelPoint(x, row), {0, 0, -1}); };
    CHECK_MESSAGE(Matches(p, 0, 0, 3, 8, front), "[gl-textures-instance] the pictures decoded and the instance colour decoded, as the reference's");
    CHECK_MESSAGE(Matches(p, 3, 0, 6, 8, front), "[gl-double-sided] both faces lit: the back face lit as the front");
    CHECK_MESSAGE(Matches(p, 6, 0, 8, 8, front), "[gl-no-normal] no normals: the triangle's own, facing the camera");
}


TEST_CASE("sdl_gpu lighting: on a target of bytes the shader grades with the camera's ColorGrading before and after its curve, as the pass") {
    namespace CG = GYO::Test::ColorGrading;
    LightingCase c;
    // Only emissive light (no light, no ambient, weight 0): the surface's light is its emissive colour.
    R::StandardMaterial glow;
    glow.baseColor = {0.0F, 0.0F, 0.0F, 1.0F};
    glow.emissive = {0.6F, 0.3F, 0.1F};
    R::ColorGrading g{};
    g.global.exposure = 0.5F;
    g.global.temperature = -0.05F;
    g.midtones.saturation = 1.5F;
    g.global.postSaturation = 0.8F;
    for (const auto method : {R::Tonemapping::Method::Reinhard, R::Tonemapping::Method::Linear, R::Tonemapping::Method::None}) {
        R::RenderCommands commands;
        commands.passes.push_back(Clear(std::nullopt));
        R::Pass3D pass = Scene();
        pass.lighting.tonemapping = static_cast<std::uint8_t>(method);
        pass.lighting.grading = R::ViewColorGradingOf(g);
        pass.materials = {Standard(glow)};
        Quad(pass, 0, 0, 8, 8, 0);
        commands.passes.push_back(std::move(pass));
        const Picture p = c.Frame(commands);
        REQUIRE_MESSAGE(p.tally.skippedDraws == 0, p.tally.lastRefusal);
        const R::Color8 expected = CG::GradeToBytes(method, {0.6, 0.3, 0.1}, g);
        CHECK_MESSAGE(Matches(p, 0, 0, 8, 8, [&](std::uint32_t, std::uint32_t) { return expected; }),
                      "[gl-grading-in-shader] method " << static_cast<int>(method) << ": graded, curved, graded, encoded (None: not graded)");
    }
}

} // namespace GYO::Plugins::SDLGPU
