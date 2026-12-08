// Compressed textures and their levels on a GPU (render-pipeline F declaration 1.3 points 7 and 8, F1-T8; label gpu,
// ctest sdl_gpu.texture_compress). sdl_gpu's adapter draws RenderCommands on a picture and reads it back
// (GPUDevice::Capture). The blocks are written here by hand, each one a single colour, so what the GPU decodes is
// known exactly: BC7 mode 6 with index 0 everywhere is its first endpoint, and a BC4 half of a BC5 block with index 0
// everywhere is its first value. Tags "[gx-...]" are the mutants' expectations.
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

#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"

#include "GPUDevice.hpp"
#include "TestMaterials.hpp"
#include "TestShaders.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace R = GYO::Engine::Render;
using GYO::Engine::Math::Rect;

namespace {

constexpr R::TargetSize kSize{32, 16};

G::GPUDevice& Device() {
    static std::unique_ptr<G::GPUDevice> device = [] {
        auto made = G::GPUDevice::Create(nullptr, true);  // SDL's validation on
        REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : std::string(G::ToString(made.error().code)) + ": " + made.error().message));
        return std::move(*made);
    }();
    return *device;
}

using Block = std::array<std::uint8_t, 16>;

// A BC7 block of mode 6 whose every pixel is colour: its first endpoint is the colour (seven bits a channel and one
// p-bit shared by the four, so the four channels of colour are all even or all odd), every index 0.
Block Bc7Solid(const R::Color8 colour) {
    const int parity = colour.r & 1;
    REQUIRE((((colour.g & 1) == parity) && ((colour.b & 1) == parity) && ((colour.a & 1) == parity)));
    Block block{};
    std::uint32_t bit = 0;
    const auto put = [&](const std::uint32_t value, const std::uint32_t bits) {
        for (std::uint32_t i = 0; i < bits; ++i, ++bit) {
            if (((value >> i) & 1U) != 0) block[bit / 8] = static_cast<std::uint8_t>(block[bit / 8] | (1U << (bit % 8)));
        }
    };
    put(1U << 6, 7);  // mode 6
    for (const std::uint8_t channel : {colour.r, colour.g, colour.b, colour.a}) {
        put(channel >> 1, 7);  // endpoint 0
        put(channel >> 1, 7);  // endpoint 1 (unused: every index is 0)
    }
    put(static_cast<std::uint32_t>(parity), 1);  // p-bit of endpoint 0
    put(static_cast<std::uint32_t>(parity), 1);  // p-bit of endpoint 1
    return block;                                // the indices: all 0
}

// A BC5 block whose every pixel is (r, g): two BC4 halves, each its first value and every index 0.
Block Bc5Solid(const std::uint8_t r, const std::uint8_t g) {
    Block block{};
    block[0] = r;
    block[8] = g;
    return block;
}

// count copies of block, one after another.
void Append(std::vector<std::uint8_t>& out, const Block& block, const std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) out.insert(out.end(), block.begin(), block.end());
}

// The colour of each level of the 16 by 16 picture: all channels odd (one p-bit), level 0 and level 1 64 apart in red
// and green (so the halfway mix is known to within two).
constexpr std::array<R::Color8, 5> kLevelColours{R::Color8{161, 97, 33, 255}, R::Color8{97, 161, 33, 255}, R::Color8{33, 97, 161, 255},
                                                 R::Color8{255, 255, 1, 255}, R::Color8{1, 255, 255, 255}};

// 16 by 16, five levels (16, 8, 4, 2, 1), each level one colour: 16, 4, 1, 1 and 1 blocks.
std::vector<std::uint8_t> LevelledBlocks() {
    std::vector<std::uint8_t> out;
    const std::array<std::size_t, 5> blocks{16, 4, 1, 1, 1};
    for (std::size_t level = 0; level < blocks.size(); ++level) Append(out, Bc7Solid(kLevelColours[level]), blocks[level]);
    return out;
}

struct Picture {
    G::CapturedImage image;
    G::FrameTally tally;
    [[nodiscard]] R::Color8 At(const std::uint32_t x, const std::uint32_t y) const {
        const std::size_t i = (static_cast<std::size_t>(y) * image.size.width + x) * 4;
        return R::Color8{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
    }
    // Every pixel of [x0, x1) x [y0, y1) within tolerance of colour in R, G and B.
    [[nodiscard]] bool All(const std::uint32_t x0, const std::uint32_t y0, const std::uint32_t x1, const std::uint32_t y1,
                           const R::Color8 colour, const int tolerance = 0) const {
        const auto off = [&](const std::uint8_t a, const std::uint8_t b) { return std::abs(static_cast<int>(a) - static_cast<int>(b)) > tolerance; };
        for (std::uint32_t y = y0; y < y1; ++y) {
            for (std::uint32_t x = x0; x < x1; ++x) {
                const R::Color8 c = At(x, y);
                if (off(c.r, colour.r) || off(c.g, colour.g) || off(c.b, colour.b)) {
                    MESSAGE("pixel (" << x << ", " << y << ") is " << int(c.r) << "," << int(c.g) << "," << int(c.b) << ", not "
                                      << int(colour.r) << "," << int(colour.g) << "," << int(colour.b));
                    return false;
                }
            }
        }
        return true;
    }
};

// One case's textures on the shared device, let go at its end, so the next case starts from a device without them.
struct CompressCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    R::TextureId Texture(const R::TextureDesc& desc, std::vector<std::uint8_t> bytes) {
        return live.emplace_back(textures.Create(desc, std::move(bytes)));
    }
    Picture Frame(const R::RenderCommands& commands) {
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), kSize, picture.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
        picture.image = std::move(*captured);
        textures.EndFrame(commands, receipt);
        // The device takes BC (the declaration's stop condition when it does not: not skipped).
        REQUIRE_MESSAGE(picture.tally.refusedAsks == 0, "[gx-bc-supported] " << Device().DriverName() << ": " << picture.tally.lastRefusal);
        return picture;
    }
    ~CompressCase() {
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

// An opaque rectangle in pixels (y down), uv (0, 0) to (1, 1), sampling texture as it is (white vertices).
void Quad(R::Pass2D& pass, const Rect r, const R::TextureId texture) {
    const R::Color8 white{255, 255, 255, 255};
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    pass.vertices.push_back({{r.x, r.y}, {0.0F, 0.0F}, white});
    pass.vertices.push_back({{r.x + r.width, r.y}, {1.0F, 0.0F}, white});
    pass.vertices.push_back({{r.x + r.width, r.y + r.height}, {1.0F, 1.0F}, white});
    pass.vertices.push_back({{r.x, r.y + r.height}, {0.0F, 1.0F}, white});
    const auto first = static_cast<std::uint32_t>(pass.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
    pass.draws.push_back(R::Draw2D{texture, R::BlendMode::Opaque, std::nullopt, first, 6, 0});
}

R::Pass2D Cleared() {
    R::Pass2D pass;
    pass.clear = R::Color8{0, 0, 0, 255};
    return pass;
}

} // namespace

TEST_CASE("sdl_gpu texture compress: each level of a BC7 texture is uploaded and sampled where its size is drawn") {
    CompressCase c;
    const R::TextureId id =
        c.Texture(R::TextureDesc{16, 16, R::TextureFilter::Nearest, R::TextureFormat::Bc7RgbaUnorm, 5}, LevelledBlocks());
    // The whole picture drawn at 16, 8, 4, 2 and 1 pixels: one texel a pixel at level 0, 2 at level 1, and so on.
    R::RenderCommands commands;
    R::Pass2D pass = Cleared();
    Quad(pass, Rect{0, 0, 16, 16}, id);
    Quad(pass, Rect{16, 0, 8, 8}, id);
    Quad(pass, Rect{24, 0, 4, 4}, id);
    Quad(pass, Rect{28, 0, 2, 2}, id);
    Quad(pass, Rect{30, 0, 1, 1}, id);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE(p.All(0, 0, 16, 16, kLevelColours[0]), "[gx-level-0] level 0 where the picture is drawn at its size");
    CHECK_MESSAGE(p.All(16, 0, 24, 8, kLevelColours[1]), "[gx-level-1] level 1 at half its size");
    CHECK_MESSAGE(p.All(24, 0, 28, 4, kLevelColours[2]), "[gx-level-2] level 2 at a quarter");
    CHECK_MESSAGE(p.All(28, 0, 30, 2, kLevelColours[3]), "[gx-level-3] level 3 at an eighth");
    CHECK_MESSAGE(p.All(30, 0, 31, 1, kLevelColours[4]), "[gx-level-4] level 4, one pixel");
}

TEST_CASE("sdl_gpu texture compress: a Linear texture is sampled between its two nearest levels (trilinear)") {
    CompressCase c;
    const R::TextureId id =
        c.Texture(R::TextureDesc{16, 16, R::TextureFilter::Linear, R::TextureFormat::Bc7RgbaUnorm, 5}, LevelledBlocks());
    // Drawn at 16 / sqrt(2) pixels: a texel step of sqrt(2) a pixel, LOD 0.5, half level 0 and half level 1. Each level
    // is one colour, so the filter within a level adds nothing.
    const float side = 16.0F / std::sqrt(2.0F);
    R::RenderCommands commands;
    R::Pass2D pass = Cleared();
    Quad(pass, Rect{0, 0, side, side}, id);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    const R::Color8 halfway{129, 129, 33, 255};
    CHECK_MESSAGE(p.All(1, 1, 10, 10, halfway, 2), "[gx-trilinear] halfway between levels 0 and 1");
}

TEST_CASE("sdl_gpu texture compress: BC7 sRGB is sampled as linear values, BC7 as stored, from the same blocks") {
    CompressCase c;
    // 188 in every channel (one p-bit: alpha even too): sRGB 188 is linear 0.5029, written on the Unorm main target as 128.
    std::vector<std::uint8_t> blocks;
    Append(blocks, Bc7Solid(R::Color8{188, 188, 188, 188}), 1);
    const R::TextureId srgb = c.Texture(R::TextureDesc{4, 4, R::TextureFilter::Nearest, R::TextureFormat::Bc7RgbaUnormSrgb}, blocks);
    const R::TextureId stored = c.Texture(R::TextureDesc{4, 4, R::TextureFilter::Nearest, R::TextureFormat::Bc7RgbaUnorm}, blocks);
    R::RenderCommands commands;
    R::Pass2D pass = Cleared();
    Quad(pass, Rect{0, 0, 4, 4}, srgb);
    Quad(pass, Rect{4, 0, 4, 4}, stored);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE(p.All(0, 0, 4, 4, R::Color8{128, 128, 128, 255}, 1), "[gx-bc7-srgb] sRGB 188 sampled as linear 128");
    CHECK_MESSAGE(p.All(4, 0, 8, 4, R::Color8{188, 188, 188, 255}), "[gx-bc7-stored] BC7 sampled as stored");
}

TEST_CASE("sdl_gpu texture compress: BC5 is sampled as its two channels, blue 0") {
    CompressCase c;
    std::vector<std::uint8_t> blocks;
    Append(blocks, Bc5Solid(200, 60), 1);
    const R::TextureId id = c.Texture(R::TextureDesc{4, 4, R::TextureFilter::Nearest, R::TextureFormat::Bc5RgUnorm}, blocks);
    R::RenderCommands commands;
    R::Pass2D pass = Cleared();
    Quad(pass, Rect{0, 0, 4, 4}, id);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE(p.All(0, 0, 4, 4, R::Color8{200, 60, 0, 255}), "[gx-bc5] R and G as stored, B 0");
}

} // namespace GYO::Plugins::SDLGPU
