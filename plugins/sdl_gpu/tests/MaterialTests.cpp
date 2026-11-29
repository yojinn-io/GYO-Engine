// Materials on a GPU (render-pipeline declaration section 17, Design Invariant RD-16; label gpu, ctest
// sdl_gpu.material). sdl_gpu's adapter draws RenderCommands on an 8 by 8 picture and reads it back
// (GPUDevice::Capture): 3D draws of materials of the tests' own shaders (shaders/test_material_*.frag.hlsl, handed
// to the device as its more), their parameters, textures and instance colours, the variant on a linear target (a Hdr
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
constexpr R::Color8 kBlue{0, 0, 255, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};

G::GPUDevice& Device() {
    static std::unique_ptr<G::GPUDevice> device = [] {
        auto made = G::GPUDevice::Create(nullptr, true, G::TestShaders());  // SDL's validation on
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
    material.encoded = TestShader("test_material_tint.frag");
    material.linear = TestShader("test_material_tint_linear.frag");
    material.textures = {texture};
    material.parameters.resize(sizeof(tint));
    std::memcpy(material.parameters.data(), tint.data(), sizeof(tint));
    return material;
}

// The two-texture material (test_material_two and its linear variant): the first plus half the second.
R::ExtractedMaterial Two(const R::TextureId first, const R::TextureId second) {
    R::ExtractedMaterial material;
    material.encoded = TestShader("test_material_two.frag");
    material.linear = TestShader("test_material_two_linear.frag");
    material.textures = {first, second};
    return material;
}

std::uint8_t Byte(const float value) { return static_cast<std::uint8_t>(std::lround(std::fmin(std::fmax(value, 0.0F), 1.0F) * 255.0F)); }

} // namespace

TEST_CASE("sdl_gpu shaders: the tests' material shaders and the unlit one use what render's material ABI says") {
    namespace Abi = GYO::Engine::Render::ShaderAbi;
    const auto find = [](const std::string_view name) -> const G::EmbeddedShader* {
        for (const G::EmbeddedShader& shader : G::TestShaders()) {
            if (shader.name == name) return &shader;
        }
        return G::FindEmbeddedShader(name);
    };
    struct Expected {
        std::string_view name;
        std::uint32_t textures;
        bool parameters;
        bool linear;
    };
    for (const Expected& e : {Expected{"mesh3d.frag", 1, false, false}, Expected{"mesh3d_linear.frag", 1, false, true},
                              Expected{"test_material_tint.frag", 1, true, false}, Expected{"test_material_tint_linear.frag", 1, true, true},
                              Expected{"test_material_two.frag", 2, false, false}, Expected{"test_material_two_linear.frag", 2, false, true}}) {
        const G::EmbeddedShader* shader = find(e.name);
        REQUIRE_MESSAGE(shader != nullptr, "[gm-abi-carried] " << e.name);
        CHECK_MESSAGE((shader->stage == G::ShaderStage::Fragment && shader->resources.samplers == e.textures &&
                       shader->resources.uniformBuffers == (e.parameters ? 1U : 0U) + (e.linear ? 1U : 0U) &&
                       Abi::MaterialUniformBuffersAccepted(shader->resources.uniformBuffers, e.parameters, e.linear) &&
                       shader->resources.storageTextures == 0 && shader->resources.storageBuffers == 0),
                      "[gm-abi-resources] " << e.name << ": a sampler per texture, the parameters' uniform and the linear colour's");
    }
    CHECK_MESSAGE((Abi::LinearColourSlotOf(false) == 0 && Abi::LinearColourSlotOf(true) == 1),
                  "[gm-abi-linear-slot] the linear colour after the parameters (slot 0 without, as the unlit one's)");
    CHECK_MESSAGE((Abi::MaterialUniformBuffersAccepted(1, true, true) && Abi::MaterialUniformBuffersAccepted(0, false, true) &&
                   !Abi::MaterialUniformBuffersAccepted(1, false, false) && !Abi::MaterialUniformBuffersAccepted(3, true, true)),
                  "[gm-abi-linear-optional] a linear variant may leave the linear colour out; nothing else is taken");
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
    hdr.passes.push_back(R::TonemappingPass(TestShaderNames(), picture, std::nullopt, std::nullopt, R::Tonemapping::Method::None,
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
    bytesOnly.linear = R::ShaderId{};
    R::RenderCommands hdr;
    hdr.passes.push_back(On(picture, kBlue));
    R::Pass3D scene = Scene(picture);
    scene.materials = {bytesOnly};
    Quad(scene, 0, 0, 8, 8, 0, kWhite);
    hdr.passes.push_back(std::move(scene));
    hdr.passes.push_back(R::TonemappingPass(TestShaderNames(), picture, std::nullopt, std::nullopt, R::Tonemapping::Method::None,
                                            R::BlendMode::Opaque));
    const Picture p = c.Frame(hdr);
    CHECK_MESSAGE((p.tally.skippedDraws == 1 && p.Near(0, 0, 8, 8, kBlue)), "[gm-no-variant-counted] no linear variant: not drawn, counted once");
    R::ExtractedMaterial unknown = bytesOnly;
    unknown.encoded = TestShader("test_material_none.frag");
    R::RenderCommands direct;
    direct.passes.push_back(On(std::nullopt, kBlue));
    R::Pass3D straight = Scene();
    straight.materials = {unknown};
    Quad(straight, 0, 0, 8, 8, 0, kWhite);
    direct.passes.push_back(std::move(straight));
    const Picture q = c.Frame(direct);
    CHECK_MESSAGE((q.tally.skippedDraws == 1 && q.Near(0, 0, 8, 8, kBlue)), "[gm-unknown-counted] a shader the device does not carry: not drawn, counted once");
}

} // namespace GYO::Plugins::SDLGPU
