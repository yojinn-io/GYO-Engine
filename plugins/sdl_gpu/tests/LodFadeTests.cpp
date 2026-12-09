// The crossfade between levels of detail on a GPU (render-pipeline F declaration 2.4: F2-T1, F2-T2, F2-T5; label gpu).
// As Pass3DTests.cpp: sdl_gpu's adapter draws RenderCommands on an 8 by 8 picture through an orthographic clipFromWorld
// (world x 0..8 and y 0..8 the picture, one unit a pixel) and reads it back. A draw that crossfades fades its instances
// by a 4x4 ordered dither: at level n, 16 - |n| pixels of each 4x4 block are drawn. The levels expected are this file's
// own, Bevy's formula written here (Level), not the Engine's. The distance is the pass's lodPosition's to the instance's
// origin (its world's translation: the origin, but in one case). Tags "[lf-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "engine/math/geometry/Frustum.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/visibility/Visibility.hpp"

#include "TestMaterials.hpp"
#include "GPUDevice.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace V = GYO::Engine::Visibility;

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::Color8 kNone{0, 0, 0, 0};
constexpr R::Color8 kBlue{0, 0, 255, 255};
constexpr R::Color8 kRed{255, 0, 0, 255};
constexpr R::Color8 kGreen{0, 255, 0, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};

// One device for every case of this file (making one per case is slow on Lavapipe).
G::GPUDevice& Device() {
    static std::unique_ptr<G::GPUDevice> device = [] {
        auto made = G::GPUDevice::Create(nullptr, true);  // SDL's validation on
        REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : std::string(G::ToString(made.error().code)) + ": " + made.error().message));
        return std::move(*made);
    }();
    return *device;
}

// World x 0..8 and y 0..8 to clip -1..1 (y up), z kept as the depth.
M::Matrix4 Ortho() { return M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F})); }

// A range: the start margin [x, y), the end margin [z, w).
R::VisibilityRange RangeOf(const float x, const float y, const float z, const float w) {
    R::VisibilityRange range;
    range.startMargin = {x, y};
    range.endMargin = {z, w};
    return range;
}

// Bevy's dither level at distance d (get_visibility_range_dither_level, bevy_pbr/src/render/mesh_functions.wesl:142-150),
// its round half to even (WGSL's and HLSL's round); a margin of zero width switches where CheckVisibility does (-16
// before its start, 16 from its end).
int Level(const R::VisibilityRange& r, const float d) {
    const auto steps = [](const float from, const float to, const float at) {
        return static_cast<int>(std::fmin(std::fmax(std::nearbyint((at - from) / (to - from) * 16.0F), 0.0F), 16.0F));
    };
    if (d >= r.endMargin.start) return r.endMargin.end <= r.endMargin.start ? 16 : steps(r.endMargin.start, r.endMargin.end, d);
    if (r.startMargin.end <= r.startMargin.start) return d < r.startMargin.start ? -16 : 0;
    return -16 + steps(r.startMargin.start, r.startMargin.end, d);
}

// A rectangle of world x0..x1, y0..y1 at depth z in the pass's own geometry, one instance at the origin, its range
// ranges[range]; a draw of it that crossfades (or not), of the white texture's unlit material.
template <class Pass>
void Quad(Pass& pass, const float x0, const float y0, const float x1, const float y1, const float z, const R::Color8 colour,
          const bool crossfade, const std::uint32_t range = 0) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    for (const R::Vertex3D& v : std::vector<R::Vertex3D>{{{x0, y0, z}, {0, 0, -1}, {0, 1}},
                                                          {{x1, y0, z}, {0, 0, -1}, {1, 1}},
                                                          {{x1, y1, z}, {0, 0, -1}, {1, 0}},
                                                          {{x0, y1, z}, {0, 0, -1}, {0, 0}}}) {
        pass.vertices.push_back(v);
    }
    const auto first = static_cast<std::uint32_t>(pass.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(base + i);
    pass.draws.emplace_back();
    auto& draw = pass.draws.back();
    draw.indexOffset = first;
    draw.indexCount = 6;
    draw.instanceOffset = static_cast<std::uint32_t>(pass.instances.size());
    draw.instanceCount = 1;
    draw.crossfade = crossfade;
    pass.instances.push_back(R::Instance3D{{}, colour, 0, range});
    if constexpr (std::is_same_v<Pass, R::Pass3D>) draw.material = Use(pass, UnlitOf(R::TextureId{}));
}

// A 3D pass through Ortho, its level of detail position at distance d from the origin, these ranges.
R::Pass3D Scene(const float d, const std::vector<R::VisibilityRange>& ranges) {
    R::Pass3D pass;
    pass.clipFromWorld = Ortho();
    pass.lodPosition = {0.0F, 0.0F, d};
    for (const R::VisibilityRange& range : ranges) static_cast<void>(R::AddVisibilityRange(pass.visibilityRanges, range));
    return pass;
}

struct Picture {
    G::CapturedImage image;
    G::FrameTally tally;
    [[nodiscard]] R::Color8 At(const std::uint32_t x, const std::uint32_t y) const {
        const std::size_t i = (static_cast<std::size_t>(y) * image.size.width + x) * 4;
        return R::Color8{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
    }
    // How many pixels of the 4x4 block whose top-left pixel is (x0, y0) are exactly this colour.
    [[nodiscard]] int Count(const std::uint32_t x0, const std::uint32_t y0, const R::Color8 colour) const {
        int count = 0;
        for (std::uint32_t y = y0; y < y0 + 4; ++y) {
            for (std::uint32_t x = x0; x < x0 + 4; ++x) count += At(x, y) == colour ? 1 : 0;
        }
        return count;
    }
    // Every 4x4 block of rows [y0, y0 + 4) has this many pixels of colour.
    [[nodiscard]] bool Blocks(const std::uint32_t y0, const R::Color8 colour, const int expected) const {
        for (std::uint32_t x0 = 0; x0 < kSize.width; x0 += 4) {
            if (Count(x0, y0, colour) != expected) {
                MESSAGE("block (" << x0 << ", " << y0 << ") has " << Count(x0, y0, colour) << " pixels of the colour, not " << expected);
                return false;
            }
        }
        return true;
    }
};

// One case's textures on the shared device, let go at its end (as PhaseTests' PhaseCase).
struct FadeCase {
    R::RenderTextures textures;
    std::vector<R::TextureId> live;

    R::TextureId Target(const R::RenderTargetFormat format) {
        return live.emplace_back(textures.CreateTarget(R::RenderTargetDesc{kSize, format, R::TextureFilter::Nearest}));
    }
    Picture Frame(const R::RenderCommands& commands) {
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), kSize, picture.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
        picture.image = std::move(*captured);
        REQUIRE(picture.image.pixels.size() == std::size_t{kSize.width} * kSize.height * 4);
        REQUIRE_MESSAGE((picture.tally.refusedAsks == 0 && picture.tally.skippedDraws == 0 && picture.tally.unmappedPasses == 0),
                        "[lf-made] " << picture.tally.lastRefusal);
        textures.EndFrame(commands, receipt);
        return picture;
    }
    ~FadeCase() {
        for (auto it = live.rbegin(); it != live.rend(); ++it) textures.Release(*it);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

// One quad over the whole picture that crossfades by range, seen from distance d: the drawn pixels of each 4x4 block.
Picture Faded(FadeCase& c, const R::VisibilityRange& range, const float d) {
    R::RenderCommands commands;
    R::Pass3D pass = Scene(d, {range});
    Quad(pass, 0, 0, 8, 8, 0.5F, kWhite, true);
    commands.passes.push_back(std::move(pass));
    return c.Frame(commands);
}

} // namespace

TEST_CASE("sdl_gpu lod fade: each 4x4 block draws 16 - |level| pixels, the level Bevy's formula of the distance (F2-T1)") {
    FadeCase c;
    // A start margin 4 wide (a level a quarter unit) and an end margin 16 wide (a level a unit).
    const R::VisibilityRange range = RangeOf(2.0F, 6.0F, 10.0F, 26.0F);
    struct At {
        float d;
        int level;
        const char* what;
    };
    // round and floor differ at 3.7 (fraction 0.8 of a level: -16 + 7 by floor), 5.2, 17.7 and 25.6.
    const std::vector<At> distances = {
        {2.0F, -16, "the start margin's start"}, {3.0F, -12, "a quarter in"}, {3.7F, -9, "round, not floor"},
        {4.0F, -8, "the start margin's middle"}, {5.2F, -3, "round, not floor"}, {6.0F, 0, "the start margin's end"},
        {8.0F, 0, "between the margins"},       {10.0F, 0, "the end margin's start"}, {14.0F, 4, "a quarter in"},
        {17.7F, 8, "round, not floor"},         {18.0F, 8, "the end margin's middle"}, {22.0F, 12, "three quarters in"},
        {25.6F, 16, "round, not floor"},        {26.0F, 16, "the end margin's end"},
    };
    for (const At& at : distances) {
        CAPTURE(at.d);
        CAPTURE(at.what);
        REQUIRE_MESSAGE(Level(range, at.d) == at.level, "the test's own formula");
        const Picture p = Faded(c, range, at.d);
        const int drawn = 16 - std::abs(at.level);
        CHECK_MESSAGE((p.Blocks(0, kWhite, drawn) && p.Blocks(4, kWhite, drawn)), "[lf-level] each block draws 16 - |level| pixels");
        CHECK_MESSAGE((p.Blocks(0, kNone, 16 - drawn) && p.Blocks(4, kNone, 16 - drawn)), "[lf-level-discarded] the rest are discarded");
    }
}

TEST_CASE("sdl_gpu lod fade: a margin of zero width switches at once, whole or none, no division (F2-T1)") {
    FadeCase c;
    // The start margin of zero width at 2: none before it, all from it (2 and 10 are lengths a GPU gets exact: the
    // square roots of 4 and 100).
    const R::VisibilityRange start = RangeOf(2.0F, 2.0F, 10.0F, 26.0F);
    CHECK_MESSAGE(Faded(c, start, 1.9F).Blocks(0, kNone, 16), "[lf-zero-start-before] before a zero-width start margin, none drawn");
    CHECK_MESSAGE(Faded(c, start, 2.0F).Blocks(0, kWhite, 16), "[lf-zero-start-at] at it, all drawn (no 0 / 0)");
    CHECK_MESSAGE(Faded(c, start, 2.1F).Blocks(0, kWhite, 16), "[lf-zero-start-after] after it, all drawn");
    // The end margin of zero width at 10: all before it, none from it.
    const R::VisibilityRange end = RangeOf(2.0F, 6.0F, 10.0F, 10.0F);
    CHECK_MESSAGE(Faded(c, end, 9.9F).Blocks(0, kWhite, 16), "[lf-zero-end-before] before a zero-width end margin, all drawn");
    CHECK_MESSAGE(Faded(c, end, 10.0F).Blocks(0, kNone, 16), "[lf-zero-end-at] at it, none drawn (no 0 / 0)");
    CHECK_MESSAGE(Faded(c, end, 10.1F).Blocks(0, kNone, 16), "[lf-zero-end-after] after it, none drawn");
    CHECK_MESSAGE(Faded(c, end, 40.0F).Blocks(0, kNone, 16), "[lf-zero-end-far] far after it, none drawn");
}

TEST_CASE("sdl_gpu lod fade: two adjacent levels at one place draw complementary pixels; a draw that does not crossfade draws whole (F2-T2)") {
    FadeCase c;
    // Red fades out over [10, 26), blue fades in over the same margin: at one distance their levels are n and n - 16.
    const R::VisibilityRange highLevel = RangeOf(0.0F, 0.0F, 10.0F, 26.0F);
    const R::VisibilityRange lowLevel = RangeOf(10.0F, 26.0F, 100.0F, 116.0F);
    for (const float d : {14.0F, 18.0F, 22.0F}) {
        CAPTURE(d);
        R::RenderCommands commands;
        R::Pass3D pass = Scene(d, {highLevel, lowLevel});
        // The fading pair on world y 0..4 (the bottom row of blocks), the same depth; a green quad that does not
        // crossfade (same mesh, same material, another draw) on y 4..8, its instance's range the fading one's.
        Quad(pass, 0, 0, 8, 4, 0.5F, kRed, true, 0);
        Quad(pass, 0, 0, 8, 4, 0.5F, kBlue, true, 1);
        Quad(pass, 0, 4, 8, 8, 0.5F, kGreen, false, 0);
        commands.passes.push_back(std::move(pass));
        const Picture p = c.Frame(commands);
        const int red = 16 - std::abs(Level(highLevel, d));
        const int blue = 16 - std::abs(Level(lowLevel, d));
        REQUIRE(red + blue == 16);
        CHECK_MESSAGE((p.Blocks(4, kRed, red) && p.Blocks(4, kBlue, blue)), "[lf-complement] each block has red and blue by their levels");
        CHECK_MESSAGE(p.Blocks(4, kNone, 0), "[lf-complement-no-gap] and no pixel of neither");
        CHECK_MESSAGE(p.Blocks(0, kGreen, 16), "[lf-whole] the draw that does not crossfade is drawn whole");
    }
}

TEST_CASE("sdl_gpu lod fade: a depth-only pass keeps the depth of the pixels its level draws; a draw that does not crossfade keeps all (F2-T2)") {
    FadeCase c;
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth);
    const R::VisibilityRange range = RangeOf(0.0F, 0.0F, 10.0F, 26.0F);
    R::RenderCommands commands;
    // The depth-only pass at depth 0.25: world y 4..8 (the top rows) fading out at level 8 (distance 18), then y 0..4 not
    // crossfading (the same mesh state: a pipeline apart only by dither); the rest the clear, 1.
    R::PassDepth prepass;
    prepass.target = depth;
    prepass.clipFromWorld = Ortho();
    prepass.lodPosition = {0.0F, 0.0F, 18.0F};
    static_cast<void>(R::AddVisibilityRange(prepass.visibilityRanges, range));
    Quad(prepass, 0, 4, 8, 8, 0.25F, kWhite, true);
    Quad(prepass, 0, 0, 8, 4, 0.25F, kWhite, false);
    commands.passes.push_back(std::move(prepass));
    // The main target: the depth sampled, its first channel as red (0.25 is 64 of 255).
    R::Pass2D main;
    main.clear = kWhite;
    main.vertices = {{{0, 0}, {0, 0}, kWhite}, {{8, 0}, {1, 0}, kWhite}, {{8, 8}, {1, 1}, kWhite}, {{0, 8}, {0, 1}, kWhite}};
    main.indices = {0, 1, 2, 0, 2, 3};
    main.draws.push_back(R::Draw2D{depth, R::BlendMode::Opaque, std::nullopt, 0, 6, 0});
    commands.passes.push_back(std::move(main));
    const Picture p = c.Frame(commands);
    int kept = 0;
    int cleared = 0;
    for (std::uint32_t y = 0; y < 4; ++y) {
        for (std::uint32_t x = 0; x < 4; ++x) {
            const int r = p.At(x, y).r;
            kept += std::abs(r - 64) <= 1 ? 1 : 0;
            cleared += r == 255 ? 1 : 0;
        }
    }
    CHECK_MESSAGE(kept == 8, "[lf-depth-kept] the pixels level 8 draws keep the pass's depth: " << kept);
    CHECK_MESSAGE(cleared == 8, "[lf-depth-discarded] the ones it discards keep the clear: " << cleared);
    int whole = 0;
    for (std::uint32_t y = 4; y < 8; ++y) {
        for (std::uint32_t x = 0; x < 8; ++x) whole += std::abs(p.At(x, y).r - 64) <= 1 ? 1 : 0;
    }
    CHECK_MESSAGE(whole == 32, "[lf-depth-whole] the draw that does not crossfade keeps the depth of all its pixels: " << whole);
}

TEST_CASE("sdl_gpu lod fade: the distance is measured to the instance's origin, not the world's (F2-T1)") {
    FadeCase c;
    const R::VisibilityRange range = RangeOf(0.0F, 0.0F, 10.0F, 26.0F);
    // The instance moved to (3, 4, 12), its vertices back by as much (the same pixels, the same depth); the level of
    // detail position 18 from it (level 8), 30.4 from the world's origin (level 16: none drawn).
    const M::Vec3 origin{3.0F, 4.0F, 12.0F};
    R::RenderCommands commands;
    R::Pass3D pass = Scene(0.0F, {range});
    pass.lodPosition = {origin.x, origin.y, origin.z + 18.0F};
    Quad(pass, 0, 0, 8, 8, 0.5F, kWhite, true);
    pass.instances.back().world = M::MakeTranslation(origin);
    for (R::Vertex3D& v : pass.vertices) v.position = {v.position.x - origin.x, v.position.y - origin.y, v.position.z - origin.z};
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE((p.Blocks(0, kWhite, 8) && p.Blocks(4, kWhite, 8)), "[lf-origin] level 8: the distance to the instance's origin");
}

TEST_CASE("sdl_gpu lod fade: the normal prepass writes the normals of the pixels its level draws (F2-T2)") {
    FadeCase c;
    const R::TextureId depth = c.Target(R::RenderTargetFormat::Depth);
    const R::TextureId normals = c.Target(R::RenderTargetFormat::Rgb10a2Unorm);
    const R::VisibilityRange range = RangeOf(0.0F, 0.0F, 10.0F, 26.0F);
    R::RenderCommands commands;
    // The whole picture fading out at level 8 (distance 18), its normal (0, 0, -1): 0.5 written to red where drawn; the
    // normal target cleared to 0 first.
    R::PassDepth prepass;
    prepass.target = depth;
    prepass.normals = normals;
    prepass.clipFromWorld = Ortho();
    prepass.lodPosition = {0.0F, 0.0F, 18.0F};
    static_cast<void>(R::AddVisibilityRange(prepass.visibilityRanges, range));
    Quad(prepass, 0, 0, 8, 8, 0.25F, kWhite, true);
    commands.passes.push_back(std::move(prepass));
    R::Pass2D main;
    main.clear = kWhite;
    main.vertices = {{{0, 0}, {0, 0}, kWhite}, {{8, 0}, {1, 0}, kWhite}, {{8, 8}, {1, 1}, kWhite}, {{0, 8}, {0, 1}, kWhite}};
    main.indices = {0, 1, 2, 0, 2, 3};
    main.draws.push_back(R::Draw2D{normals, R::BlendMode::Opaque, std::nullopt, 0, 6, 0});
    commands.passes.push_back(std::move(main));
    const Picture p = c.Frame(commands);
    int written = 0;
    int cleared = 0;
    for (std::uint32_t y = 0; y < kSize.height; ++y) {
        for (std::uint32_t x = 0; x < kSize.width; ++x) {
            const int r = p.At(x, y).r;
            written += std::abs(r - 128) <= 1 ? 1 : 0;
            cleared += r == 0 ? 1 : 0;
        }
    }
    CHECK_MESSAGE(written == 32, "[lf-normals-kept] the pixels level 8 draws have the normal: " << written);
    CHECK_MESSAGE(cleared == 32, "[lf-normals-discarded] the ones it discards keep the clear: " << cleared);
}

TEST_CASE("sdl_gpu lod fade: a game's material shader processed dithers by the level when it calls the dither (F2-T2)") {
    FadeCase c;
    const R::VisibilityRange range = RangeOf(0.0F, 0.0F, 10.0F, 26.0F);
    // test_material_tint (it calls GYO_VISIBILITY_RANGE_DITHER) as the processor made it, white tint, fading out at level 8.
    R::ExtractedMaterial tint;
    R::SetShader(tint, R::FragmentKey(R::ColourSpace::Encoded), TestShader("test_material_tint", R::FragmentKey(R::ColourSpace::Encoded)));
    R::SetShader(tint, R::FragmentKey(R::ColourSpace::Encoded, true), TestShader("test_material_tint", R::FragmentKey(R::ColourSpace::Encoded, true)));
    tint.fromContent = true;
    tint.textures = {R::TextureId{}};
    const std::array<float, 4> white{1.0F, 1.0F, 1.0F, 1.0F};
    tint.parameters.resize(sizeof(white));
    std::memcpy(tint.parameters.data(), white.data(), sizeof(white));
    R::RenderCommands commands;
    R::Pass3D pass = Scene(18.0F, {range});
    Quad(pass, 0, 0, 8, 8, 0.5F, kWhite, true);
    pass.draws.back().material = Use(pass, tint);
    commands.passes.push_back(std::move(pass));
    const Picture p = c.Frame(commands);
    CHECK_MESSAGE((p.Blocks(0, kWhite, 8) && p.Blocks(4, kWhite, 8)), "[lf-game-dithered] the processed dithered variant discards by the level");
}

TEST_CASE("sdl_gpu lod fade: CheckVisibility's range and the level end at the same distances (F2-T5)") {
    FadeCase c;
    const R::VisibilityRange range = RangeOf(2.0F, 6.0F, 10.0F, 26.0F);
    // CheckVisibility's rule for an entity at the origin, seen from the pass's level of detail position.
    const auto seen = [&range](const float d) {
        V::Candidate candidate;
        candidate.range = &range;
        return V::Sees(M::Frustum{}, M::Vec3{0.0F, 0.0F, d}, candidate);
    };
    // Just inside the start and the end: seen, and nearly all discarded (one pixel a block).
    for (const float d : {2.1F, 25.9F}) {
        CAPTURE(d);
        CHECK_MESSAGE(seen(d), "[lf-bounds-seen] CheckVisibility keeps the entity");
        CHECK_MESSAGE(std::abs(Level(range, d)) == 16, "the test's own formula: within half a level of the end");
        const Picture p = Faded(c, range, d);
        CHECK_MESSAGE(p.Blocks(0, kWhite, 0), "[lf-bounds-level] the level there is -16 or 16: nothing drawn yet");
    }
    for (const float d : {2.3F, 25.4F}) {
        CAPTURE(d);
        CHECK_MESSAGE(seen(d), "[lf-bounds-seen] CheckVisibility keeps the entity");
        const Picture p = Faded(c, range, d);
        CHECK_MESSAGE(p.Blocks(0, kWhite, 1), "[lf-bounds-one] one level in: one pixel a block");
    }
    // Past the ends: culled, and the level is past them too (nothing would be drawn).
    for (const float d : {1.9F, 26.0F, 26.5F}) {
        CAPTURE(d);
        CHECK_MESSAGE(!seen(d), "[lf-bounds-culled] CheckVisibility culls the entity");
        CHECK_MESSAGE(Faded(c, range, d).Blocks(0, kWhite, 0), "[lf-bounds-culled-level] and its level would draw nothing");
    }
}

} // namespace GYO::Plugins::SDLGPU
