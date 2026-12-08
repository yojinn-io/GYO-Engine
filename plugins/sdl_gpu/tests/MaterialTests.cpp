// Materials on a GPU (render-pipeline declaration section 17, Design Invariant RD-16; label gpu, ctest
// sdl_gpu.material). sdl_gpu's adapter draws RenderCommands on an 8 by 8 picture and reads it back
// (GPUDevice::Capture): 3D draws of materials of the tests' own shaders (shaders/test_material_*.hlsl, processed as a
// game's shaders and handed over through RenderShaders::Loaded, TestShaders.hpp), their parameters, textures and instance colours, the variant on a linear target (a Hdr
// camera's picture) through no curve, and the draws that draw nothing. The world is the one of Pass3DTests.cpp: x 0..8
// and y 0..8 are the picture, one unit a pixel, y 0 at the bottom row. Tags "[gm-...]" are the mutants' expectations.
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
#include "engine/render/Drawables.hpp"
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

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::ShaderVariantKey kEncoded = R::FragmentKey(R::ColourSpace::Encoded);
constexpr R::ShaderVariantKey kLinear = R::FragmentKey(R::ColourSpace::Linear);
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
};

// One case's textures and targets on the shared device, let go at its end (as HdrTests' HdrCase).
struct MaterialCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    // A 1 x 1 picture of one colour.
    R::TextureId Pixel(const R::Color8 colour, const R::TextureFormat format = R::TextureFormat::Rgba8Unorm) {
        const std::vector<std::uint8_t> pixel{colour.r, colour.g, colour.b, colour.a};
        return live.emplace_back(textures.Create(R::TextureDesc{1, 1, R::TextureFilter::Nearest, format}, pixel));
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
    ~MaterialCase() {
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

// A 3D pass on target seen through world x 0..8, y 0..8 (clip -1..1, y up).
R::Pass3D Scene(const std::optional<R::TextureId> target = std::nullopt) {
    R::Pass3D pass;
    pass.target = target;
    pass.clipFromWorld = M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F}));
    return pass;
}

// A draw of the rectangle x0..x1, y0..y1 (world) at depth 0.5 with material, one instance of colour; returns it.
R::Draw3D& Quad(R::Pass3D& pass, const float x0, const float y0, const float x1, const float y1, const std::uint32_t material,
                const R::Color8 colour) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    pass.vertices.push_back({{x0, y0, 0.5F}, {0, 0, -1}, {0, 1}});
    pass.vertices.push_back({{x1, y0, 0.5F}, {0, 0, -1}, {1, 1}});
    pass.vertices.push_back({{x1, y1, 0.5F}, {0, 0, -1}, {1, 0}});
    pass.vertices.push_back({{x0, y1, 0.5F}, {0, 0, -1}, {0, 0}});
    R::Draw3D draw;
    draw.indexOffset = static_cast<std::uint32_t>(pass.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
    draw.indexCount = 6;
    draw.material = material;
    draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
    draw.instanceCount = 1;
    pass.instances.push_back(R::Instance3D{{}, colour});
    pass.draws.push_back(draw);
    return pass.draws.back();
}

// The tint material (test_material_tint and its linear variant): texture times the instance's colour times tint.
R::ExtractedMaterial Tint(const R::TextureId texture, const std::array<float, 4> tint) {
    R::ExtractedMaterial material;
    R::SetShader(material, kEncoded, TestShader("test_material_tint", kEncoded));
    R::SetShader(material, kLinear, TestShader("test_material_tint", kLinear));
    material.fromContent = true;  // a game shader's material, as render's ExtractMaterial marks it
    material.textures = {texture};
    material.parameters.resize(sizeof(tint));
    std::memcpy(material.parameters.data(), tint.data(), sizeof(tint));
    return material;
}

// The two-texture material (test_material_two and its linear variant): the first plus half the second.
R::ExtractedMaterial Two(const R::TextureId first, const R::TextureId second) {
    R::ExtractedMaterial material;
    R::SetShader(material, kEncoded, TestShader("test_material_two", kEncoded));
    R::SetShader(material, kLinear, TestShader("test_material_two", kLinear));
    material.fromContent = true;
    material.textures = {first, second};
    return material;
}

// The material of the tests' shader with a vertex stage (test_material_vertex, render-effects declaration E0): its
// vertices moved by offset (local units) plus the camera's right axis times weights[0], the pass's level-of-detail
// position times weights[1] and its first visibility range times weights[2]; its colour its texture times the instance's.
R::ExtractedMaterial Moved(const std::array<float, 3> offset, const std::array<float, 3> weights) {
    R::ExtractedMaterial material;
    for (const R::ShaderVariantKey key : {R::VertexKey(), kEncoded, kLinear}) R::SetShader(material, key, TestShader("test_material_vertex", key));
    material.fromContent = true;
    material.textures = {R::TextureId{}};
    const std::array<float, 8> parameters{offset[0], offset[1], offset[2], 1.0F, weights[0], weights[1], weights[2], 0.0F};
    material.parameters.resize(sizeof(parameters));
    std::memcpy(material.parameters.data(), parameters.data(), sizeof(parameters));
    return material;
}

std::uint8_t Byte(const float value) { return static_cast<std::uint8_t>(std::lround(std::fmin(std::fmax(value, 0.0F), 1.0F) * 255.0F)); }

} // namespace

TEST_CASE("sdl_gpu shaders: the tests' material shaders and the unlit one use what render's material ABI says") {
    namespace Abi = GYO::Engine::Render::ShaderAbi;
    struct Expected {
        std::string_view name;
        std::uint32_t textures;
        bool parameters;
        bool linear;
    };
    const auto check = [](const Expected& e, const R::ShaderResourceCounts& r) {
        CHECK_MESSAGE((r.samplers == e.textures && r.uniformBuffers == (e.parameters ? 1U : 0U) + (e.linear ? 1U : 0U) &&
                       Abi::MaterialUniformBuffersAccepted(r.uniformBuffers, e.parameters, e.linear) && r.storageTextures == 0 &&
                       r.storageBuffers == 0),
                      "[gm-abi-resources] " << e.name << (e.linear ? " (linear)" : "") << ": a sampler per texture, the parameters' uniform and the linear colour's");
    };
    // The built-in unlit material's shaders, carried by the Plugin.
    for (const Expected& e : {Expected{"mesh3d.frag", 1, false, false}, Expected{"mesh3d_linear.frag", 1, false, true}}) {
        const G::EmbeddedShader* shader = G::FindEmbeddedShader(e.name);
        REQUIRE_MESSAGE(shader != nullptr, "[gm-abi-carried] " << e.name);
        CHECK_MESSAGE(shader->stage == G::ShaderStage::Fragment, "[gm-abi-carried] " << e.name << " is a fragment shader");
        check(e, R::ShaderResourceCounts{shader->resources.samplers, shader->resources.storageTextures, shader->resources.storageBuffers,
                                      shader->resources.uniformBuffers});
    }
    // The tests' material shaders, processed as a game's (each variant's counts, from its SPIR-V).
    for (const Expected& e : {Expected{"test_material_tint", 1, true, false}, Expected{"test_material_tint", 1, true, true},
                              Expected{"test_material_two", 2, false, false}, Expected{"test_material_two", 2, false, true}}) {
        std::string why;
        const std::shared_ptr<const R::ShaderData> data = G::TestShaderData(e.name, &why);
        REQUIRE_MESSAGE(data.get() != nullptr, "[gm-abi-carried] " << e.name << ": " << why);
        const std::optional<R::ShaderResourceCounts> resources = data->ResourcesFor(R::FragmentKey(e.linear ? R::ColourSpace::Linear : R::ColourSpace::Encoded));
        REQUIRE_MESSAGE(resources.has_value(), "[gm-abi-carried] " << e.name << (e.linear ? " has a linear variant" : " has an encoded variant"));
        check(e, *resources);
    }
    CHECK_MESSAGE((Abi::LinearColourSlotOf(false) == 0 && Abi::LinearColourSlotOf(true) == 1),
                  "[gm-abi-linear-slot] the linear colour after the parameters (slot 0 without, as the unlit one's)");
    CHECK_MESSAGE((Abi::MaterialUniformBuffersAccepted(1, true, true) && Abi::MaterialUniformBuffersAccepted(0, false, true) &&
                   !Abi::MaterialUniformBuffersAccepted(1, false, false) && !Abi::MaterialUniformBuffersAccepted(3, true, true)),
                  "[gm-abi-linear-optional] a linear variant may leave the linear colour out; nothing else is taken");
}

TEST_CASE("sdl_gpu material: a game material that reads two of the view's textures is drawn with the view's fallbacks") {
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    // Its shader reads the view's shadows and ambient occlusion (shaders/test_material_view.hlsl, the user's Q3 C); the
    // pass has neither, so the backend binds the two fallbacks: lit and not occluded.
    R::ExtractedMaterial view;
    R::SetShader(view, kEncoded, TestShader("test_material_view"));
    view.fromContent = true;
    view.textures = {R::TextureId{}};
    pass.materials = {view};
    Quad(pass, 0, 0, 8, 8, 0, kWhite);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[gm-view-drawn] its view textures counted with its own: " << p.tally.lastRefusal);
    CHECK_MESSAGE(p.Near(0, 0, 8, 8, kWhite), "[gm-view-fallbacks] no shadow, no occlusion: its texture times its colour");
}

TEST_CASE("sdl_gpu material: a material that reads the instance's colour and not the uv draws (Direct3D 12 links its stages)") {
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    // Its shader reads one varying, the colour, and not the uv before it (shaders/test_reads_colour.hlsl): on Direct3D 12
    // its pipeline is made only if the inputs DXC dropped are put back (v8-arch-gyo2-d3d12-pipeline).
    R::ExtractedMaterial colour;
    R::SetShader(colour, kEncoded, TestShader("test_reads_colour"));
    colour.fromContent = true;
    colour.textures = {R::TextureId{}};
    pass.materials = {colour};
    Quad(pass, 0, 0, 8, 8, 0, R::Color8{0, 255, 0, 255});
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[gm-reads-colour-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE(p.Near(0, 0, 8, 8, R::Color8{0, 255, 0, 255}), "[gm-reads-colour] its texture times the instance's colour");
}

TEST_CASE("sdl_gpu material: materials of other parameters draw their own pixels; one material's instances keep their colours") {
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    // Left half: red tint. Right half: green tint, two instances of one draw (the bottom white, the top half green).
    pass.materials = {Tint(R::TextureId{}, {1.0F, 0.0F, 0.0F, 1.0F}), Tint(R::TextureId{}, {0.0F, 1.0F, 0.0F, 1.0F})};
    Quad(pass, 0, 0, 4, 8, 0, kWhite);
    R::Draw3D& right = Quad(pass, 4, 0, 8, 4, 1, kWhite);
    ++right.instanceCount;
    pass.instances.push_back(R::Instance3D{M::MakeTranslation({0.0F, 4.0F, 0.0F}), R::Color8{255, 128, 255, 255}});
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[gm-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE(p.Near(0, 0, 4, 8, R::Color8{255, 0, 0, 255}), "[gm-parameters] the left material's parameters");
    CHECK_MESSAGE(p.Near(4, 4, 8, 8, R::Color8{0, 255, 0, 255}), "[gm-parameters-apart] the right material's own parameters");
    CHECK_MESSAGE(p.Near(4, 0, 8, 4, R::Color8{0, 128, 0, 255}), "[gm-instance-colours] one draw's instances, each its own colour through the material");
}

TEST_CASE("sdl_gpu material: a material's textures in its order; another material's shader is another pipeline") {
    MaterialCase c;
    const R::TextureId red = c.Pixel(R::Color8{255, 0, 0, 255});
    const R::TextureId blue = c.Pixel(R::Color8{0, 0, 255, 255});
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, R::Color8{0, 0, 0, 255}));
    R::Pass3D pass = Scene();
    pass.materials = {Two(red, blue), Tint(R::TextureId{}, {0.0F, 1.0F, 0.0F, 1.0F}), UnlitOf(blue)};
    Quad(pass, 0, 0, 4, 8, 0, kWhite);
    Quad(pass, 4, 0, 6, 8, 1, kWhite);
    Quad(pass, 6, 0, 8, 8, 2, kWhite);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[gm-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE(p.Near(0, 0, 4, 8, R::Color8{255, 0, 128, 255}), "[gm-textures-in-order] texture 0 red, texture 1 blue (half)");
    CHECK_MESSAGE(p.Near(4, 0, 6, 8, R::Color8{0, 255, 0, 255}), "[gm-shader-pipeline] the same state with another shader is its own pipeline");
    CHECK_MESSAGE(p.Near(6, 0, 8, 8, kBlue), "[gm-unlit] the built-in unlit material, its texture times the colour");
}

TEST_CASE("sdl_gpu material: on a Hdr picture the material's linear variant, through no curve, is its picture without Hdr") {
    MaterialCase c;
    const R::TextureId picture = c.HdrPicture();
    // A half red channel (in the decoding's curve, where a variant of bytes would differ) and a full green one.
    const R::ExtractedMaterial tint = Tint(R::TextureId{}, {0.5F, 1.0F, 0.0F, 1.0F});
    R::RenderCommands direct;
    direct.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D straight = Scene();
    straight.materials = {tint};
    Quad(straight, 0, 0, 4, 8, 0, kWhite);
    direct.passes.push_back(std::move(straight));
    const Picture bytes = c.Frame(direct);
    REQUIRE_MESSAGE(bytes.Near(0, 0, 4, 8, R::Color8{128, 255, 0, 255}), "[gm-bytes] the variant of bytes");
    // The same on the picture, and a two-texture material whose second texture samples as linear light (an sRGB one).
    const R::TextureId black = c.Pixel(R::Color8{0, 0, 0, 255});
    const R::TextureId grey = c.Pixel(R::Color8{128, 128, 128, 255}, R::TextureFormat::Rgba8UnormSrgb);
    R::RenderCommands hdr;
    hdr.passes.push_back(On(picture, kBlue));
    R::Pass3D scene = Scene(picture);
    scene.materials = {tint, Two(black, grey)};
    Quad(scene, 0, 0, 4, 8, 0, kWhite);
    Quad(scene, 4, 0, 8, 8, 1, kWhite);
    hdr.passes.push_back(std::move(scene));
    hdr.passes.push_back(R::TonemappingPass(TestShaderNames(), picture, std::nullopt, std::nullopt, R::Tonemapping::Method::None, R::ViewColorGrading{},
                                            R::BlendMode::Opaque));
    const Picture through = c.Frame(hdr);
    REQUIRE_MESSAGE(through.tally.skippedDraws == 0, "[gm-linear-drawn] " << through.tally.lastRefusal);
    CHECK_MESSAGE(through.Near(0, 0, 4, 8, R::Color8{128, 255, 0, 255}), "[gm-linear-variant] the linear variant's light is the bytes' picture");
    // Texture 1's texel is its light already (lane 1): half of it, encoded.
    const std::uint8_t half = Byte(M::EncodeSrgb(M::DecodeSrgb(128.0F / 255.0F) * 0.5F));
    CHECK_MESSAGE(through.Near(4, 0, 8, 8, R::Color8{half, half, half, 255}), "[gm-linear-lanes] each texture's own lane: an sRGB texel not decoded twice");
}

TEST_CASE("sdl_gpu material: a material with no shader of the target's colour space, or one the device does not carry, draws nothing, counted") {
    MaterialCase c;
    const R::TextureId picture = c.HdrPicture();
    R::ExtractedMaterial bytesOnly = Tint(R::TextureId{}, {1.0F, 1.0F, 1.0F, 1.0F});
    R::SetShader(bytesOnly, kLinear, R::ShaderId{});
    R::RenderCommands hdr;
    hdr.passes.push_back(On(picture, kBlue));
    R::Pass3D scene = Scene(picture);
    scene.materials = {bytesOnly};
    Quad(scene, 0, 0, 8, 8, 0, kWhite);
    hdr.passes.push_back(std::move(scene));
    hdr.passes.push_back(R::TonemappingPass(TestShaderNames(), picture, std::nullopt, std::nullopt, R::Tonemapping::Method::None, R::ViewColorGrading{},
                                            R::BlendMode::Opaque));
    const Picture p = c.Frame(hdr);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.Near(0, 0, 8, 8, kBlue)), "[gm-no-variant-counted] no linear variant: not drawn, counted once");
    R::ExtractedMaterial unknown = bytesOnly;
    R::SetShader(unknown, kEncoded, TestShaderNames().Named("test_material_none.frag"));
    R::RenderCommands direct;
    direct.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D straight = Scene();
    straight.materials = {unknown};
    Quad(straight, 0, 0, 8, 8, 0, kWhite);
    direct.passes.push_back(std::move(straight));
    const Picture q = c.Frame(direct);
    CHECK_MESSAGE((q.tally.skippedDraws == 1 && q.Near(0, 0, 8, 8, kBlue)), "[gm-unknown-counted] a shader the device does not carry: not drawn, counted once");
}


// ---- A game's shaders (render-pipeline declaration 18; ctest sdl_gpu.game_shader): what the data gets wrong is
// counted, not asserted (RC-B1-7), and what RenderShaders lets go of, the device lets go of. Tags "[gg-...]".

TEST_CASE("sdl_gpu game shader: a game shader that does not fit its material or its pass draws nothing, counted, the process goes on") {
    MaterialCase c;
    R::ExtractedMaterial bare = Tint(R::TextureId{}, {1.0F, 1.0F, 1.0F, 1.0F});
    bare.textures.clear();  // the shader samples one texture
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D scene = Scene();
    scene.materials = {bare};
    Quad(scene, 0, 0, 8, 8, 0, kWhite);
    commands.passes.push_back(std::move(scene));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.Near(0, 0, 8, 8, kBlue) &&
                   p.tally.lastRefusal.find("a material from content and its shader do not fit") != std::string::npos),
                  "[gg-material-misfit-counted] not drawn, counted once, said why: " << p.tally.lastRefusal);
    // A material file naming a built-in shader: content all the same (render marks it), the unlit shader samples one.
    R::ExtractedMaterial builtin = UnlitOf(R::TextureId{});
    builtin.textures.clear();
    builtin.fromContent = true;
    R::RenderCommands file;
    file.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D fileScene = Scene();
    fileScene.materials = {builtin};
    Quad(fileScene, 0, 0, 8, 8, 0, kWhite);
    file.passes.push_back(std::move(fileScene));
    const Picture b = c.Frame(file);
    CHECK_MESSAGE((b.tally.skippedDraws == 1 && b.Near(0, 0, 8, 8, kBlue)), "[gg-builtin-content-misfit-counted] a material file and a built-in shader that do not fit: counted, not asserted");
    R::PassFullscreen pass;
    pass.shader = TestShader("test_invert");  // samples one input
    R::RenderCommands fullscreen;
    fullscreen.passes.push_back(On(std::nullopt, kBlue));
    fullscreen.passes.push_back(std::move(pass));
    const Picture q = c.Frame(fullscreen);
    CHECK_MESSAGE((q.tally.skippedDraws == 1 && q.Near(0, 0, 8, 8, kBlue) &&
                   q.tally.lastRefusal.find("a game shader and its full-screen pass do not fit") != std::string::npos),
                  "[gg-fullscreen-misfit-counted] not drawn, counted once, said why: " << q.tally.lastRefusal);
}

TEST_CASE("sdl_gpu game shader: a game shader without code this device takes draws nothing, counted") {
    MaterialCase c;
    const std::shared_ptr<const R::ShaderData> tint = TestShaderData("test_material_tint");
    REQUIRE(tint.get() != nullptr);
    // The same shader, its encoded variant's code marked as a format it was not compiled to (none this device takes).
    auto foreign = std::make_shared<R::ShaderData>(*tint);
    std::vector<R::ShaderCodeFormat> others;
    for (const R::ShaderCodeFormat format : {R::ShaderCodeFormat::Spirv, R::ShaderCodeFormat::Dxil, R::ShaderCodeFormat::Metallib}) {
        bool compiled = false;
        for (const R::ShaderCode& code : tint->VariantFor(kEncoded)->code) compiled = compiled || code.format == format;
        if (!compiled) others.push_back(format);
    }
    REQUIRE(!others.empty());
    for (R::ShaderVariantEntry& variant : foreign->variants) {
        if (variant.key != kEncoded) continue;
        for (R::ShaderCode& code : variant.data.code) code.format = others.front();
    }
    R::ExtractedMaterial material = Tint(R::TextureId{}, {1.0F, 1.0F, 1.0F, 1.0F});
    R::SetShader(material, kEncoded, TestShaderNames().Loaded(foreign, kEncoded));
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D scene = Scene();
    scene.materials = {material};
    Quad(scene, 0, 0, 8, 8, 0, kWhite);
    commands.passes.push_back(std::move(scene));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.Near(0, 0, 8, 8, kBlue) && !p.tally.lastRefusal.empty()),
                  "[gg-no-code-counted] not drawn, counted once, said why: " << p.tally.lastRefusal);
}

TEST_CASE("sdl_gpu game shader: what RenderShaders lets go of, the device lets go of at its next frame; another World's ids start afresh") {
    MaterialCase c;
    // A table of its own (as a render World's): the shared device first lets go of what the shared table's ids made, as
    // the Plugin does when another World draws.
    Device().ForgetShaders();
    R::RenderShaders table;
    R::ExtractedMaterial material = Tint(R::TextureId{}, {0.0F, 1.0F, 0.0F, 1.0F});
    R::SetShader(material, kEncoded, table.Loaded(TestShaderData("test_material_tint"), kEncoded));
    R::SetShader(material, kLinear, R::ShaderId{});
    const auto commandsOf = [&] {
        R::RenderCommands commands;
        commands.passes.push_back(On(std::nullopt, kBlue));
        R::Pass3D scene = Scene();
        scene.materials = {material};
        Quad(scene, 0, 0, 8, 8, 0, kWhite);
        commands.passes.push_back(std::move(scene));
        return commands;
    };
    const auto frame = [&](const R::RenderCommands& drawn) {
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(c.textures.Pending(), {}, drawn, table, kSize, picture.tally, receipt);
        REQUIRE(static_cast<bool>(captured));
        picture.image = std::move(*captured);
        return picture;
    };
    constexpr R::Color8 kGreen{0, 255, 0, 255};
    const Picture drawn = frame(commandsOf());
    CHECK_MESSAGE((drawn.Near(0, 0, 8, 8, kGreen) && Device().LoadedShaderCount() == 1), "[gg-loaded-made] the game shader drawn and kept by the device");
    table.EndFrame();  // asked this frame: kept
    CHECK_MESSAGE(table.DataOf(R::ShaderIdFor(material, kEncoded)).has_value(), "[gg-asked-kept] a shader asked for this frame stays");
    table.EndFrame();  // not asked since: let go
    CHECK_MESSAGE(!table.DataOf(R::ShaderIdFor(material, kEncoded)), "[gg-unasked-released] a shader no one asked for is let go: its id stands for nothing");
    static_cast<void>(frame(R::RenderCommands{}));
    CHECK_MESSAGE(Device().LoadedShaderCount() == 0, "[gg-released-forgotten] the device let go of it at its next frame");
    const R::ShaderId first = R::ShaderIdFor(material, kEncoded);
    R::SetShader(material, kEncoded, table.Loaded(TestShaderData("test_material_tint"), kEncoded));
    const Picture redrawn = frame(commandsOf());
    CHECK_MESSAGE((R::ShaderIdFor(material, kEncoded) != first && redrawn.Near(0, 0, 8, 8, kGreen)), "[gg-loaded-again] asked again after it was let go: a new id, drawn again");
    Device().ForgetShaders();
    CHECK_MESSAGE(Device().LoadedShaderCount() == 0, "[gg-forget-shaders] another World draws: every loaded shader let go");
}

TEST_CASE("sdl_gpu game shader: a reloaded shader (one asset, a new revision) draws its new pixels; the old one and its pipeline go") {
    // render-pipeline declaration 20.3 point 6 (G1): the render World keys a game shader by (id, life, revision), so a
    // reload is a new id; the old id, asked no more, is let go at the frame's end and by the device at its next frame.
    MaterialCase c;
    Device().ForgetShaders();
    R::RenderShaders table;
    const std::shared_ptr<const R::ShaderData> before = TestShaderData("test_material_tint");
    const std::shared_ptr<const R::ShaderData> after = TestShaderData("test_material_swap");
    REQUIRE((before != nullptr && after != nullptr));
    R::ExtractedMaterial material = Tint(R::TextureId{}, {0.0F, 1.0F, 0.0F, 1.0F});
    R::SetShader(material, kLinear, R::ShaderId{});
    const auto loaded = [&](const std::uint64_t revision, const R::ShaderData& data) {
        return table.Loaded(R::ShaderKey{.asset = "shader.panel", .life = 1, .revision = revision}, &data, nullptr,
                            kEncoded);
    };
    const auto frame = [&] {
        R::RenderCommands commands;
        commands.passes.push_back(On(std::nullopt, kBlue));
        R::Pass3D scene = Scene();
        scene.materials = {material};
        Quad(scene, 0, 0, 8, 8, 0, kWhite);
        commands.passes.push_back(std::move(scene));
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(c.textures.Pending(), {}, commands, table, kSize, picture.tally, receipt);
        REQUIRE(static_cast<bool>(captured));
        picture.image = std::move(*captured);
        return picture;
    };
    constexpr R::Color8 kGreen{0, 255, 0, 255};
    constexpr R::Color8 kMagenta{255, 0, 255, 255};
    R::SetShader(material, kEncoded, loaded(1, *before));
    const Picture first = frame();
    const std::size_t pipelines = Device().PipelineCount();
    CHECK_MESSAGE((first.Near(0, 0, 8, 8, kGreen) && Device().LoadedShaderCount() == 1), "[gr-before] the shader before the reload drawn");
    table.EndFrame();
    const R::ShaderId old = R::ShaderIdFor(material, kEncoded);
    R::SetShader(material, kEncoded, loaded(2, *after));
    const Picture reloaded = frame();
    CHECK_MESSAGE((R::ShaderIdFor(material, kEncoded) != old && reloaded.Near(0, 0, 8, 8, kMagenta)),
                  "[gr-after] the reloaded shader's own pixels, under a new id");
    table.EndFrame();  // the old id was not asked this frame: let go
    CHECK(!table.DataOf(old));
    static_cast<void>(frame());
    CHECK_MESSAGE((Device().LoadedShaderCount() == 1 && Device().PipelineCount() == pipelines),
                  "[gr-released] the device let go of the old shader and its pipeline at its next frame");
    Device().ForgetShaders();
}

// A material's own vertex stage (render-effects declaration E0, M5; tags "[e0-gm-...]"). Picture rows: world y 0..4 is
// rows 4..8.
TEST_CASE("sdl_gpu material: a material's own vertex stage moves its vertices by its parameters") {
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    pass.materials = {Moved({4.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F})};
    Quad(pass, 0, 0, 4, 8, 0, kWhite);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[e0-gm-vertex-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE((p.Near(4, 0, 8, 8, kWhite) && p.Near(0, 0, 4, 8, kBlue)), "[e0-gm-vertex-offset] the quad x 0..4 drawn at x 4..8: its vertex stage, its parameters");
}

TEST_CASE("sdl_gpu material: a material's vertex stage reads the pass's view to world") {
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    // A camera turned a quarter round z: its right axis is the world's +y.
    pass.worldFromView = M::MakeRotationZ(1.5707963F);
    pass.materials = {Moved({0.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F})};
    Quad(pass, 0, 0, 8, 4, 0, kWhite);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[e0-gm-vertex-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE((p.Near(0, 0, 8, 4, kWhite) && p.Near(0, 4, 8, 8, kBlue)), "[e0-gm-world-from-view] moved 4 along the camera's right axis (world +y)");
}

TEST_CASE("sdl_gpu material: a material's vertex stage reads the pass's level-of-detail position and visibility ranges; with none, one zero range") {
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    pass.lodPosition = M::Vec3{4.0F, 0.0F, 0.0F};
    pass.visibilityRanges = {M::Vec4{0.0F, 4.0F, 0.0F, 0.0F}};
    // Both quads at x 0..4, y 0..4: one moved by the level-of-detail position, the other by the first range.
    pass.materials = {Moved({0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}), Moved({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F})};
    Quad(pass, 0, 0, 4, 4, 0, kWhite);
    Quad(pass, 0, 0, 4, 4, 1, kWhite);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[e0-gm-vertex-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE(p.Near(4, 4, 8, 8, kWhite), "[e0-gm-lod-position] moved by the pass's level-of-detail position (x 4)");
    CHECK_MESSAGE(p.Near(0, 0, 4, 4, kWhite), "[e0-gm-ranges] moved by the pass's first visibility range (y 4)");
    CHECK_MESSAGE((p.Near(0, 4, 4, 8, kBlue) && p.Near(4, 0, 8, 4, kBlue)), "[e0-gm-ranges] nothing left where they were, nothing elsewhere");

    // A pass without ranges: the range table is one zero range, the draw is drawn where it is.
    R::RenderCommands none;
    none.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D bare = Scene();
    bare.materials = {Moved({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F})};
    Quad(bare, 0, 0, 4, 4, 0, kWhite);
    none.passes.push_back(std::move(bare));
    const Picture q = c.Frame(none);
    REQUIRE_MESSAGE(q.tally.skippedDraws == 0, "[e0-gm-ranges-fallback] drawn without ranges: " << q.tally.lastRefusal);
    CHECK_MESSAGE((q.Near(0, 4, 4, 8, kWhite) && q.Near(0, 0, 8, 4, kBlue)), "[e0-gm-ranges-fallback] not moved: the range is zero");
}

TEST_CASE("sdl_gpu material: a material's vertex stage named for a built-in one draws; one the device does not carry draws nothing, counted") {
    namespace Abi = GYO::Engine::Render::ShaderAbi;
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    R::ExtractedMaterial named = UnlitOf(R::TextureId{});
    R::SetShader(named, R::VertexKey(), TestShaderNames().Named(Abi::ShaderName(Abi::kMesh3DVertexSource)));
    R::ExtractedMaterial unknown = UnlitOf(R::TextureId{});
    R::SetShader(unknown, R::VertexKey(), TestShaderNames().Named("no_such_vertex.vert"));
    pass.materials = {named, unknown};
    Quad(pass, 0, 0, 4, 8, 0, kWhite);
    Quad(pass, 4, 0, 8, 8, 1, kWhite);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE(p.Near(0, 0, 4, 8, kWhite), "[e0-gm-vertex-named] the Engine's vertex stage by its name: drawn as without one");
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.Near(4, 0, 8, 8, kBlue)), "[e0-gm-vertex-unknown] a vertex stage the device does not carry: nothing, counted");
}

TEST_CASE("sdl_gpu material: a material's vertex stage is part of its pipeline: one fragment stage with two vertex stages draws each") {
    namespace Abi = GYO::Engine::Render::ShaderAbi;
    MaterialCase c;
    R::RenderCommands commands;
    commands.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D pass = Scene();
    // Both of test_material_vertex's fragment stage and parameters (moved 4 along x): the first with its own vertex stage,
    // the second with the Engine's, which does not move it.
    R::ExtractedMaterial own = Moved({4.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F});
    R::ExtractedMaterial engines = own;
    R::SetShader(engines, R::VertexKey(), TestShaderNames().Named(Abi::ShaderName(Abi::kMesh3DVertexSource)));
    pass.materials = {own, engines};
    Quad(pass, 0, 0, 4, 4, 0, kWhite);
    Quad(pass, 0, 4, 4, 8, 1, kWhite);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    REQUIRE_MESSAGE(p.tally.skippedDraws == 0, "[e0-gm-vertex-drawn] " << p.tally.lastRefusal);
    CHECK_MESSAGE((p.Near(4, 4, 8, 8, kWhite) && p.Near(0, 0, 4, 4, kWhite)), "[e0-gm-vertex-pipeline] each with its own vertex stage: the first moved, the second not");
    CHECK_MESSAGE((p.Near(0, 4, 4, 8, kBlue) && p.Near(4, 0, 8, 4, kBlue)), "[e0-gm-vertex-pipeline] nothing where the other's vertex stage would have put it");
}

} // namespace GYO::Plugins::SDLGPU
