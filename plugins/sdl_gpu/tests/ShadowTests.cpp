// The directional lights' shadows on a GPU (C declaration 2.4 L5; Design Invariant RD-21; label gpu, ctest
// sdl_gpu.shadow). sdl_gpu's adapter draws an 8 by 8 picture and reads it back (GPUDevice::Capture): depth-only passes
// draw occluders on the layers of a Depth array (two cascades: the adapter draws each layer on a scratch depth and
// copies it in, SDL_GPU 3.4 making no 2D array a depth target), then a 3D pass draws a lit ground of StandardMaterial
// that samples them. The world is Pass3DTests.cpp's: x 0..8 and y 0..8 are the picture, one unit a pixel, y 0 at the
// bottom row; the ground faces -Z at z 0.5. The sun shines along +Z, the cascades' clip from world is the picture's
// own (depth: z), so a texel of the 8 x 8 array is a pixel. Each picture is compared with the same scene drawn without
// the shadow (lit) and without the sun (in shadow: the ambient light alone). Tags "[gs-...]" are the mutants'
// expectations.
#include <doctest/doctest.h>

#include <algorithm>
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
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/StandardMaterial.hpp"

#include "GPUDevice.hpp"
#include "TestMaterials.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;

namespace {

constexpr R::TargetSize kSize{8, 8};
constexpr R::Color8 kBlack{0, 0, 0, 255};
constexpr R::Color8 kWhite{255, 255, 255, 255};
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

int Off(const R::Color8 a, const R::Color8 b) {
    return std::max({std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b), std::abs(a.a - b.a)});
}

// Every pixel of columns [x0, x1) within the tolerance of the same pixel of want(x, row).
template <class Want>
bool Matches(const Picture& p, const std::uint32_t x0, const std::uint32_t x1, Want want) {
    for (std::uint32_t row = 0; row < kSize.height; ++row) {
        for (std::uint32_t x = x0; x < x1; ++x) {
            const R::Color8 got = p.At(x, row);
            const R::Color8 w = want(x, row);
            if (Off(got, w) > kTolerance) {
                MESSAGE("pixel (" << x << ", " << row << ") is " << int(got.r) << "," << int(got.g) << "," << int(got.b) << ", not " << int(w.r) << ","
                                  << int(w.g) << "," << int(w.b));
                return false;
            }
        }
    }
    return true;
}

// The ground: StandardMaterial (white, Bevy's defaults) facing -Z at z 0.5 over the whole picture.
R::ExtractedMaterial Ground() {
    const R::Material3d made = R::StandardMaterialOf(R::StandardMaterial{});
    R::ExtractedMaterial out;
    out.shaders = *R::ShaderIdsOf(made.shader, nullptr, TestShaderNames());
    out.parameters = std::get<std::vector<std::uint8_t>>(made.parameters);
    out.textures.assign(made.textures.size(), R::TextureId{});
    return out;
}

// A quad x0..x1, y0..y1 at depth z facing -Z: its vertices and indices appended to g, its draw's range returned.
template <class Draw>
Draw QuadOf(R::MeshGeometry& g, const float x0, const float y0, const float x1, const float y1, const float z, const std::uint32_t flags = 0) {
    const auto base = static_cast<std::uint32_t>(g.vertices.size());
    for (const auto& [x, y] : {std::pair{x0, y0}, std::pair{x1, y0}, std::pair{x1, y1}, std::pair{x0, y1}}) {
        g.vertices.push_back({{x, y, z}, {0, 0, -1}, {0, 0}, {}});
    }
    Draw draw;
    draw.indexOffset = static_cast<std::uint32_t>(g.indices.size());
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) g.indices.push_back(base + i);
    draw.indexCount = 6;
    draw.instanceOffset = static_cast<std::uint32_t>(g.instances.size());
    draw.instanceCount = 1;
    g.instances.push_back(R::Instance3D{M::Matrix4{}, kWhite, flags});
    return draw;
}

// The picture's clip from world: x, y 0..8 to -1..1, depth z.
M::Matrix4 PictureClip() { return M::Multiply(M::MakeTranslation({-1.0F, -1.0F, 0.0F}), M::MakeScale({0.25F, 0.25F, 1.0F})); }

// What a scene is: the sun's cascades (their far bounds, the overlap) with each layer's occluders (x0, x1 on y 0..8
// at depth z), the filtering method, whether the ground receives shadows, whether the sun shines at all; what the view
// names as its shadow array (the array drawn on, an id the device has no texture for, a plane Depth target drawn on),
// whether the ground's base colour texture is the array, and whether the last layer's pass keeps its depth.
struct Occluder {
    float x0 = 0.0F;
    float x1 = 4.0F;
    float z = 0.2F;
};
struct Scene {
    std::vector<float> farBounds{100.0F};
    float overlap = 0.0F;
    std::vector<std::vector<Occluder>> layers{{Occluder{}}};
    std::uint8_t filtering = GYO_SHADOW_FILTER_HARDWARE_2X2;
    bool receives = true;
    bool sun = true;
    bool shadowed = true;
    enum class ShadowArray : std::uint8_t { Drawn, Unknown, Plane };
    ShadowArray array = ShadowArray::Drawn;
    bool groundSamplesArray = false;
    bool keepLastLayer = false;
};

// An id no texture or target of the device has (as one SDL refused to make).
constexpr R::TextureId kUnknownTexture{0xFFFFFFF0U};

struct ShadowCase {
    R::RenderTextures textures;
    std::optional<R::TextureId> array;
    std::optional<R::TextureId> plane;

    Picture Draw(const Scene& scene) {
        if (!array) {
            R::RenderTargetDesc desc;
            desc.size = kSize;
            desc.format = R::RenderTargetFormat::Depth;
            desc.filter = R::TextureFilter::Nearest;
            desc.shape = R::TargetShape::Array;
            desc.layers = 2;
            array = textures.CreateTarget(desc);
        }
        R::RenderCommands commands;
        R::Pass2D clear;
        clear.clear = kBlack;
        commands.passes.emplace_back(clear);
        if (scene.shadowed) {
            for (std::uint32_t layer = 0; layer < scene.layers.size(); ++layer) {
                R::PassDepth depth;
                depth.target = *array;
                depth.layer = layer;
                depth.clearDepth = !(scene.keepLastLayer && layer + 1 == scene.layers.size());
                depth.clipFromWorld = PictureClip();
                for (const Occluder& o : scene.layers[layer]) depth.draws.push_back(QuadOf<R::DepthDraw>(depth, o.x0, 0.0F, o.x1, 8.0F, o.z));
                commands.passes.emplace_back(std::move(depth));
            }
        }
        if (scene.array == Scene::ShadowArray::Plane) {
            if (!plane) {
                R::RenderTargetDesc desc;
                desc.size = kSize;
                desc.format = R::RenderTargetFormat::Depth;
                desc.filter = R::TextureFilter::Nearest;
                plane = textures.CreateTarget(desc);
            }
            R::PassDepth depth;
            depth.target = *plane;
            depth.clipFromWorld = PictureClip();
            depth.draws.push_back(QuadOf<R::DepthDraw>(depth, 0.0F, 0.0F, 4.0F, 8.0F, 0.2F));
            commands.passes.emplace_back(std::move(depth));
        }
        R::Pass3D pass;
        pass.clipFromWorld = PictureClip();
        pass.lighting.cameraPosition = {4.0F, 4.0F, -100.0F};
        pass.lighting.tonemapping = GYO_TONEMAP_NONE;
        pass.lighting.ambient = {0.1F, 0.1F, 0.1F};
        pass.lighting.shadowFiltering = scene.filtering;
        pass.lighting.viewDepth = {0.0F, 0.0F, 1.0F, 0.0F};
        if (scene.sun) {
            R::ViewDirectionalLight sun;
            sun.towardLight = {0.0F, 0.0F, -1.0F};
            sun.colour = {1.5F, 1.5F, 1.5F};
            if (scene.shadowed) {
                R::ViewDirectionalShadow shadow;
                for (const float bound : scene.farBounds) shadow.cascades.push_back(R::ViewCascade{PictureClip(), 1.0F, bound});
                shadow.overlapProportion = scene.overlap;
                sun.shadow = std::move(shadow);
                pass.lighting.shadows = scene.array == Scene::ShadowArray::Unknown ? kUnknownTexture
                                        : scene.array == Scene::ShadowArray::Plane ? *plane
                                                                                   : *array;
            }
            pass.lighting.directional.push_back(sun);
        }
        pass.materials.push_back(Ground());
        if (scene.groundSamplesArray) pass.materials.back().textures[0] = *array;
        pass.draws.push_back(QuadOf<R::Draw3D>(pass, 0.0F, 0.0F, 8.0F, 8.0F, 0.5F, scene.receives ? 0U : R::kInstanceNotShadowReceiver));
        commands.passes.emplace_back(std::move(pass));
        Picture picture;
        R::RenderFrameReceipt receipt;
        auto captured = Device().Capture(textures.Pending(), {}, commands, TestShaderNames(), kSize, picture.tally, receipt);
        REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
        picture.image = std::move(*captured);
        textures.EndFrame(commands, receipt);
        return picture;
    }

    ~ShadowCase() {
        if (array) textures.Release(*array);
        if (plane) textures.Release(*plane);
        G::FrameTally tally;
        R::RenderFrameReceipt receipt;
        static_cast<void>(Device().Capture(textures.Pending(), {}, R::RenderCommands{}, TestShaderNames(), kSize, tally, receipt));
    }
};

// The colour between two of linear light: lerp in light, encoded again.
R::Color8 Between(const R::Color8 a, const R::Color8 b, const float t) {
    const auto lane = [&](const std::uint8_t x, const std::uint8_t y) {
        const float l = M::DecodeSrgb(x / 255.0F) * (1.0F - t) + M::DecodeSrgb(y / 255.0F) * t;
        return static_cast<std::uint8_t>(std::lround(M::EncodeSrgb(l) * 255.0F));
    };
    return R::Color8{lane(a.r, b.r), lane(a.g, b.g), lane(a.b, b.b), 255};
}

} // namespace

TEST_CASE("sdl_gpu shadow: an occluder on a cascade's layer shadows the ground; lit beside it; the layer of the cascade the depth falls in") {
    ShadowCase c;
    Scene plain;
    plain.shadowed = false;
    const Picture lit = c.Draw(plain);
    Scene dark = plain;
    dark.sun = false;
    const Picture ambient = c.Draw(dark);
    // Every slot but the prepass depth has a fallback; that one has none by design (a draw reading it on a camera
    // without a depth prepass is skipped: sdl_gpu.decals).
    for (std::uint32_t slot = 0; slot < R::ShaderAbi::kViewTextures; ++slot) {
        if (slot == R::ShaderAbi::kViewPrepassDepthTexture) continue;
        CHECK_MESSAGE(!Device().ViewFallbackRefused(slot).has_value(), "[gs-fallbacks] the device made the fallback of the view's texture " << slot);
    }
    CHECK_MESSAGE(Device().ViewFallbackRefused(R::ShaderAbi::kViewPrepassDepthTexture).has_value(),
                  "[gs-fallbacks-prepass-depth] the prepass depth has no fallback: a camera without one has nothing to read");
    REQUIRE_MESSAGE(Off(lit.At(6, 4), ambient.At(6, 4)) > 20, "the sun lights the ground well past the tolerance");

    // Two cascades, each layer its own occluder: the ground (view depth 0.5) is past the first's far bound, so it
    // samples layer 1, whose occluder covers the left half (layer 0's the right). Drawn through the adapter's scratch
    // depth and copy (SDL_GPU makes no 2D array a depth target).
    Scene two;
    two.farBounds = {0.3F, 100.0F};
    two.layers = {{Occluder{4.0F, 8.0F}}, {Occluder{0.0F, 4.0F}}};
    const Picture shadow = c.Draw(two);
    CHECK_MESSAGE(shadow.tally.skippedDraws == 0, "[gs-drawn] nothing skipped");
    CHECK_MESSAGE(Matches(shadow, 0, 3, [&](auto x, auto row) { return ambient.At(x, row); }), "[gs-layer-shadow] layer 1's occluder: the ambient light alone");
    CHECK_MESSAGE(Matches(shadow, 5, 8, [&](auto x, auto row) { return lit.At(x, row); }), "[gs-layer-lit] lit beside it: layer 0 is not read");

    // The first cascade reaches the ground: layer 0's occluder (the right half) shadows it.
    Scene first = two;
    first.farBounds = {0.6F, 100.0F};
    const Picture firstPick = c.Draw(first);
    CHECK_MESSAGE((Matches(firstPick, 5, 8, [&](auto x, auto row) { return ambient.At(x, row); }) && Matches(firstPick, 0, 3, [&](auto x, auto row) { return lit.At(x, row); })),
                  "[gs-cascade-pick] the first cascade whose far bound the depth is short of");

    // Past the last cascade: no shadow.
    Scene past = two;
    past.farBounds = {0.2F, 0.3F};
    CHECK_MESSAGE(Matches(c.Draw(past), 0, 8, [&](auto x, auto row) { return lit.At(x, row); }), "[gs-past-last] lit past the last cascade");

    // NotShadowReceiver: lit everywhere.
    Scene receives = two;
    receives.receives = false;
    CHECK_MESSAGE(Matches(c.Draw(receives), 0, 8, [&](auto x, auto row) { return lit.At(x, row); }), "[gs-not-receiver] no shadow falls on it");

    // An occluder before the cascade's near face (depth -0.5): clamped, not clipped, it still casts.
    Scene clamped;
    clamped.layers = {{Occluder{0.0F, 4.0F, -0.5F}}};
    CHECK_MESSAGE(Matches(c.Draw(clamped), 0, 3, [&](auto x, auto row) { return ambient.At(x, row); }), "[gs-clamp] a caster between the light and the box");
}

TEST_CASE("sdl_gpu shadow: the overlap blends a cascade into the next; one shadow over both is the same shadow") {
    ShadowCase c;
    Scene plain;
    plain.shadowed = false;
    const Picture lit = c.Draw(plain);
    Scene dark = plain;
    dark.sun = false;
    const Picture ambient = c.Draw(dark);
    // Cascade 0 ends at 0.6, cascade 1 starts at (1 - 0.5) * 0.6 = 0.3: the ground (0.5) is 2/3 of the way into the
    // next one.
    Scene blend;
    blend.farBounds = {0.6F, 100.0F};
    blend.overlap = 0.5F;
    blend.layers = {{Occluder{0.0F, 4.0F}}, {}};
    const Picture mixed = c.Draw(blend);
    CHECK_MESSAGE(Matches(mixed, 0, 3, [&](auto x, auto row) { return Between(ambient.At(x, row), lit.At(x, row), 2.0F / 3.0F); }),
                  "[gs-overlap] shadowed in cascade 0, lit in cascade 1: blended by the depth's place in the overlap");
    Scene both = blend;
    both.layers = {{Occluder{0.0F, 4.0F}}, {Occluder{0.0F, 4.0F}}};
    CHECK_MESSAGE(Matches(c.Draw(both), 0, 3, [&](auto x, auto row) { return ambient.At(x, row); }), "[gs-overlap-continuous] one shadow in both: no seam");
}

TEST_CASE("sdl_gpu shadow: Gaussian softens a shadow's edge over more pixels than Hardware2x2; the same deep in and out of it") {
    ShadowCase c;
    Scene plain;
    plain.shadowed = false;
    const Picture lit = c.Draw(plain);
    Scene dark = plain;
    dark.sun = false;
    const Picture ambient = c.Draw(dark);
    Scene hard;
    const Picture h = c.Draw(hard);
    Scene soft;
    soft.filtering = GYO_SHADOW_FILTER_GAUSSIAN;
    const Picture g = c.Draw(soft);
    const auto between = [&](const Picture& p) {
        int count = 0;
        for (std::uint32_t row = 0; row < kSize.height; ++row) {
            for (std::uint32_t x = 0; x < kSize.width; ++x) {
                if (Off(p.At(x, row), ambient.At(x, row)) > kTolerance && Off(p.At(x, row), lit.At(x, row)) > kTolerance) ++count;
            }
        }
        return count;
    };
    CHECK_MESSAGE(between(g) > between(h), "[gs-gaussian-edge] more pixels between shadow and light");
    CHECK_MESSAGE((Matches(g, 0, 1, [&](auto x, auto row) { return ambient.At(x, row); }) && Matches(g, 7, 8, [&](auto x, auto row) { return lit.At(x, row); }) &&
                   Matches(h, 0, 1, [&](auto x, auto row) { return ambient.At(x, row); }) && Matches(h, 7, 8, [&](auto x, auto row) { return lit.At(x, row); })),
                  "[gs-filter-deep] both: in shadow deep in it, lit far from it");
}

TEST_CASE("sdl_gpu shadow: a layer no frame drew on, kept by its pass, starts at far though the frame drew on another layer first") {
    ShadowCase c;
    Scene plain;
    plain.shadowed = false;
    const Picture lit = c.Draw(plain);
    Scene dark = plain;
    dark.sun = false;
    const Picture ambient = c.Draw(dark);
    // The array's first frame: layer 0 drawn (the right half's occluder), then layer 1 kept: it has no picture, so its
    // pass clears it, and the ground (on layer 1's cascade) is shadowed on its left half alone.
    Scene kept;
    kept.farBounds = {0.3F, 100.0F};
    kept.layers = {{Occluder{4.0F, 8.0F}}, {Occluder{0.0F, 4.0F}}};
    kept.keepLastLayer = true;
    const Picture p = c.Draw(kept);
    CHECK_MESSAGE((Matches(p, 0, 3, [&](auto x, auto row) { return ambient.At(x, row); }) && Matches(p, 5, 8, [&](auto x, auto row) { return lit.At(x, row); })),
                  "[gs-layer-kept-cleared] the kept layer started at far: lit beside its occluder");
}

TEST_CASE("sdl_gpu shadow: a shadow array the device has no texture for binds the fallback and says why; a plane as the shadow array, or the array as a material's texture, is skipped and counted") {
    ShadowCase c;
    Scene plain;
    plain.shadowed = false;
    const Picture lit = c.Draw(plain);

    Scene unknown;
    unknown.array = Scene::ShadowArray::Unknown;
    const Picture fallback = c.Draw(unknown);
    CHECK_MESSAGE((fallback.tally.skippedDraws == 0 && !fallback.tally.lastRefusal.empty()), "[gs-array-fallback-said] drawn, and why the fallback is bound");
    CHECK_MESSAGE(Matches(fallback, 0, 8, [&](auto x, auto row) { return lit.At(x, row); }), "[gs-array-fallback-lit] the fallback: no shadow, lit");

    Scene plane;
    plane.array = Scene::ShadowArray::Plane;
    CHECK_MESSAGE(c.Draw(plane).tally.skippedDraws == 1, "[gs-array-plane] a plane Depth target as the view's shadow array: the lit draw skipped and counted");

    Scene sampled;
    sampled.groundSamplesArray = true;
    CHECK_MESSAGE(c.Draw(sampled).tally.skippedDraws == 1, "[gs-array-as-texture] an array target as a material's plane texture: skipped and counted");
}

TEST_CASE("sdl_gpu shadow: the view's shadow fallbacks are far in every layer; each of the point shadows' six faces") {
    // The point shadows' fallback is a cube array: its faces are filled from one cleared depth, not cleared one by one
    // (on Direct3D 12, SDL 3.4 clears every face's depth view at the first face, #538; v8-arch-gyo2-d3d12-pipeline B1, T3).
    for (const std::uint32_t slot : {R::ShaderAbi::kViewShadowsTexture, R::ShaderAbi::kViewPointShadowsTexture}) {
        std::string why;
        const std::optional<std::vector<double>> depths = Device().ReadViewDepthFallback(slot, why);
        // A device on D24 (no D32_FLOAT) is not read back here: said, not judged (v8-arch-gyo2-d3d12-pipeline dev_log).
        if (!depths && why.find("is not read back here") != std::string::npos) {
            MESSAGE("[gs-fallback-not-read] slot " << slot << ": " << why);
            continue;
        }
        REQUIRE_MESSAGE(depths.has_value(), "[gs-fallback-read] slot " << slot << ": " << why);
        REQUIRE_MESSAGE(depths->size() == (slot == R::ShaderAbi::kViewPointShadowsTexture ? 6U : 1U), "[gs-fallback-layers] slot " << slot);
        for (std::size_t layer = 0; layer < depths->size(); ++layer) {
            CHECK_MESSAGE((*depths)[layer] == 1.0, "[gs-fallback-far] slot " << slot << " layer " << layer << ": " << (*depths)[layer]);
        }
    }
}

} // namespace GYO::Plugins::SDLGPU
