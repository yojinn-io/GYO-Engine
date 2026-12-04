// render.data: the bloom (render-pipeline D declaration 1.3 point 2, judgment D1-1 and the pass data of D1-2): the
// component's defaults are Bevy's NATURAL, the chain's levels and sizes, the blend factor and the threshold's knee are
// Bevy's (against the tests' CPU reference, BloomReference.hpp), BloomTargets keeps, remakes and lets go of a chain, and
// BloomPasses gives Bevy's passes in Bevy's order.
#include <doctest/doctest.h>

#include <cmath>
#include <cstring>
#include <string>
#include <variant>
#include <vector>

#include "BloomReference.hpp"
#include "engine/render/Bloom.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace R = GYO::Engine::Render;
namespace Abi = GYO::Engine::Render::ShaderAbi;
namespace B = GYO::Test::Bloom;

namespace {

Abi::BloomParameters ParametersOf(const R::PassFullscreen& pass) {
    Abi::BloomParameters p{};
    REQUIRE(pass.parameters.size() == sizeof(p));
    std::memcpy(&p, pass.parameters.data(), sizeof(p));
    return p;
}

bool Near(const double a, const double b, const double within = 1e-6) { return std::abs(a - b) <= within; }

// A Hdr camera on a 64 x 32 target, its viewport (16, 0) 32 x 32, its picture 7, its chain from 20.
R::ExtractedCamera CameraWith(const R::Bloom& bloom, const std::uint32_t levels) {
    R::ExtractedCamera camera;
    camera.entity = 1;
    camera.is3d = true;
    camera.hdr = true;
    camera.bloom = bloom;
    camera.picture = R::CameraPicture{R::TextureId{7}, std::nullopt, std::nullopt};
    camera.computed.valid = true;
    camera.computed.targetPhysicalSize = {64, 32};
    camera.computed.viewport.position = {16, 0};
    camera.computed.viewport.size = {32, 32};
    for (std::uint32_t i = 0; i < levels; ++i) camera.bloomMips.push_back(R::TextureId{20 + i});
    return camera;
}

} // namespace

TEST_CASE("render: Bloom's defaults are Bevy's NATURAL") {
    const R::Bloom b{};
    CHECK_MESSAGE((b.intensity == 0.15F && b.lowFrequencyBoost == 0.7F && b.lowFrequencyBoostCurvature == 0.95F && b.highPassFrequency == 1.0F),
                  "[bloom-defaults] bevy_post_process/src/bloom/settings.rs:132-144");
    CHECK_MESSAGE((b.prefilter.threshold == 0.0F && b.prefilter.thresholdSoftness == 0.0F && b.compositeMode == R::Bloom::CompositeMode::EnergyConserving &&
                   b.maxMipDimension == 512 && b.scale.x == 1.0F && b.scale.y == 1.0F),
                  "[bloom-defaults-rest] the prefilter off, energy conserving, 512, an even scale");
}

TEST_CASE("render: the chain's levels and sizes are Bevy's") {
    CHECK_MESSAGE((R::BloomMipCount(512) == 8 && R::BloomMipCount(1024) == 9 && R::BloomMipCount(1000) == 8), "[bloom-mip-count] ilog2 less one (mod.rs:326)");
    CHECK_MESSAGE((R::BloomMipCount(8) == 2 && R::BloomMipCount(4) == 1 && R::BloomMipCount(1) == 1), "[bloom-mip-count-small] at least one level (.max(2) - 1)");
    bool same = true;
    for (const std::uint32_t m : {1U, 2U, 3U, 4U, 7U, 8U, 9U, 15U, 16U, 17U, 255U, 256U, 511U, 512U, 513U, 4096U}) same = same && R::BloomMipCount(m) == B::MipCount(m);
    CHECK_MESSAGE(same, "[bloom-mip-count-reference] the reference's count for each");
    CHECK_MESSAGE((R::BloomMipSize({1280, 720}, 512, 0) == R::TargetSize{910, 512}), "[bloom-mip-size] the viewport scaled to 512 high, to the nearest pixel");
    CHECK_MESSAGE((R::BloomMipSize({1280, 720}, 512, 1) == R::TargetSize{455, 256} && R::BloomMipSize({1280, 720}, 512, 7) == R::TargetSize{7, 4}),
                  "[bloom-mip-size-halved] each level half the one before it");
    CHECK_MESSAGE((R::BloomMipSize({1, 1}, 512, 10) == R::TargetSize{1, 1} && R::BloomMipSize({7, 0}, 512, 0) == R::TargetSize{1, 1}),
                  "[bloom-mip-size-least] at least one pixel");
    bool sized = true;
    for (const R::TargetSize v : {R::TargetSize{1280, 720}, R::TargetSize{1920, 1080}, R::TargetSize{333, 777}, R::TargetSize{16, 16}}) {
        for (std::uint32_t mip = 0; mip < 8; ++mip) {
            const auto ref = B::MipSize(v.width, v.height, 512, mip);
            sized = sized && R::BloomMipSize(v, 512, mip) == R::TargetSize{ref[0], ref[1]};
        }
    }
    CHECK_MESSAGE(sized, "[bloom-mip-size-reference] the reference's sizes");
    const R::BloomNeed need = R::BloomNeedOf(3, {1280, 720}, R::Bloom{});
    CHECK_MESSAGE((need.camera == 3 && need.size == R::TargetSize{910, 512} && need.mips == 8), "[bloom-need] the camera, level 0's size and the levels");
}

TEST_CASE("render: the blend factor is Bevy's compute_blend_factor") {
    R::Bloom b{};
    R::Bloom additive{};
    additive.compositeMode = R::Bloom::CompositeMode::Additive;
    R::Bloom high{};
    high.highPassFrequency = 0.5F;
    high.lowFrequencyBoost = 0.3F;
    high.lowFrequencyBoostCurvature = 0.6F;
    bool near = true;
    for (const R::Bloom& bloom : {b, additive, high}) {
        for (int mip = 0; mip <= 7; ++mip) near = near && Near(R::BloomBlendFactor(bloom, static_cast<float>(mip), 7.0F), B::BlendFactor(bloom, mip, 7.0));
    }
    CHECK_MESSAGE(near, "[bloom-blend] each level of three settings within 1e-6 of the reference (mod.rs:486-501)");
    CHECK_MESSAGE(Near(R::BloomBlendFactor(b, 0.0F, 7.0F), 0.15), "[bloom-blend-first] level 0: the intensity alone (no low-frequency boost)");
    CHECK_MESSAGE((R::BloomBlendFactor(additive, 3.0F, 7.0F) > R::BloomBlendFactor(b, 3.0F, 7.0F)), "[bloom-blend-additive] Additive keeps the whole boost");
    CHECK_MESSAGE(Near(R::BloomBlendFactor(high, 7.0F, 7.0F), 0.0), "[bloom-blend-high-pass] past twice the high-pass frequency: nothing");
}

TEST_CASE("render: BloomTargets keeps a camera's chain, makes it again for another need and lets it go") {
    R::RenderTextures textures;
    R::BloomTargets targets;
    const R::BloomNeed need = R::BloomNeedOf(1, {64, 32}, R::Bloom{});
    R::SyncBloomTargets(std::vector<R::BloomNeed>{need}, textures, targets);
    const R::BloomTargets::Chain* chain = targets.Of(1);
    REQUIRE_MESSAGE((chain != nullptr && chain->mips.size() == 8), "[bloom-sync-made] a target per level");
    bool shaped = true;
    for (std::uint32_t mip = 0; mip < 8; ++mip) {
        const R::RenderTargetDesc* desc = textures.FindTarget(chain->mips[mip]);
        shaped = shaped && desc != nullptr && desc->format == R::RenderTargetFormat::Rgba16Float && desc->filter == R::TextureFilter::Linear &&
                 std::get<R::TargetSize>(desc->size) == R::TargetSize{1024U >> mip, 512U >> mip};
    }
    CHECK_MESSAGE(shaped, "[bloom-sync-shape] fixed linear float targets, level 0 at the need's size, each half");
    const std::vector<R::TextureId> first = chain->mips;
    const std::size_t live = textures.LiveCount();
    R::SyncBloomTargets(std::vector<R::BloomNeed>{need}, textures, targets);
    CHECK_MESSAGE((targets.Of(1)->mips == first && textures.LiveCount() == live), "[bloom-sync-kept] the same need: the same chain, none made");
    const R::BloomNeed wider = R::BloomNeedOf(1, {128, 32}, R::Bloom{});
    R::SyncBloomTargets(std::vector<R::BloomNeed>{wider}, textures, targets);
    CHECK_MESSAGE((targets.Of(1)->mips != first && textures.FindTarget(first[0]) == nullptr && textures.FindTarget(first[7]) == nullptr &&
                   textures.LiveCount() == live),
                  "[bloom-sync-remade] another viewport: a new chain, the old let go");
    R::SyncBloomTargets({}, textures, targets);
    CHECK_MESSAGE((targets.Of(1) == nullptr && textures.LiveCount() == 0), "[bloom-sync-let-go] no need: the chain let go");
}

TEST_CASE("render: BloomPasses gives Bevy's passes: downsamples into each level, upsamples back, the last over the picture") {
    R::RenderShaders shaders;
    R::Bloom bloom{};
    bloom.prefilter = {2.0F, 0.25F};
    bloom.scale = {1.5F, 0.5F};
    const R::ExtractedCamera camera = CameraWith(bloom, 4);
    const std::vector<R::PassFullscreen> passes = R::BloomPasses(shaders, camera);
    REQUIRE_MESSAGE(passes.size() == 8, "[bloom-passes-count] four downsamples, three upsamples, the last");
    const auto named = [&](const R::PassFullscreen& p) { const std::string* n = shaders.NameOf(p.shader); return n != nullptr ? *n : std::string(); };
    bool order = true;
    for (std::size_t i = 0; i < 4; ++i) {
        order = order && named(passes[i]) == "bloom_downsample.frag" && passes[i].target == R::TextureId{static_cast<std::uint32_t>(20 + i)} &&
                passes[i].inputs == std::vector<R::TextureId>{i == 0 ? R::TextureId{7} : R::TextureId{static_cast<std::uint32_t>(19 + i)}} &&
                passes[i].blend == R::BlendMode::Opaque && !passes[i].viewport;
    }
    CHECK_MESSAGE(order, "[bloom-passes-down] the picture into level 0, then each level into the next, whole, replacing");
    bool up = true;
    for (std::size_t i = 4; i < 7; ++i) {
        const std::uint32_t from = static_cast<std::uint32_t>(23 - (i - 4));
        up = up && named(passes[i]) == "bloom_upsample.frag" && passes[i].inputs == std::vector<R::TextureId>{R::TextureId{from}} &&
             passes[i].target == R::TextureId{from - 1} && passes[i].blend == R::BlendMode::Premultiplied && !passes[i].viewport;
    }
    CHECK_MESSAGE(up, "[bloom-passes-up] from the last level up, each onto the one above it, premultiplied");
    CHECK_MESSAGE((named(passes[7]) == "bloom_upsample.frag" && passes[7].inputs == std::vector<R::TextureId>{R::TextureId{20}} &&
                   passes[7].target == R::TextureId{7} && passes[7].viewport == R::PixelRect{16, 0, 32, 32} && passes[7].blend == R::BlendMode::Premultiplied),
                  "[bloom-passes-last] level 0 over the picture's viewport");

    const Abi::BloomParameters first = ParametersOf(passes[0]);
    const auto t = B::Threshold(bloom.prefilter);
    CHECK_MESSAGE((Near(first.threshold[0], t[0]) && Near(first.threshold[1], t[1]) && Near(first.threshold[2], t[2]) && Near(first.threshold[3], t[3], 1e-3)),
                  "[bloom-threshold] the knee's precomputations (settings.rs:236-247)");
    CHECK_MESSAGE((first.flags[0] == 1.0F && first.flags[1] == 1.0F), "[bloom-first-flags] the first downsample, with the threshold");
    CHECK_MESSAGE((first.viewport[0] == 0.25F && first.viewport[1] == 0.0F && first.viewport[2] == 0.5F && first.viewport[3] == 1.0F),
                  "[bloom-read-rect] the viewport over the target (settings.rs:251-254)");
    CHECK_MESSAGE((first.scaleBlend[0] == 1.5F && first.scaleBlend[1] == 0.5F), "[bloom-scale] the scale");
    const Abi::BloomParameters second = ParametersOf(passes[1]);
    CHECK_MESSAGE((second.flags[0] == 0.0F && second.viewport[0] == 0.0F && second.viewport[2] == 1.0F && second.viewport[3] == 1.0F && second.scaleBlend[0] == 1.5F),
                  "[bloom-down-rest] the others: no first, the whole input");
    bool factors = true;
    for (std::size_t i = 4; i < 8; ++i) {
        const Abi::BloomParameters p = ParametersOf(passes[i]);
        const double mip = static_cast<double>(7 - i);
        factors = factors && Near(p.scaleBlend[2], B::BlendFactor(bloom, mip, 3.0)) && p.scaleBlend[3] == p.scaleBlend[2] && p.scaleBlend[0] == 1.5F;
    }
    CHECK_MESSAGE(factors, "[bloom-up-factor] each upsample's factor of the level it reads; EnergyConserving: the factor as its alpha");

    R::Bloom additive = bloom;
    additive.compositeMode = R::Bloom::CompositeMode::Additive;
    additive.prefilter = {};
    const std::vector<R::PassFullscreen> plus = R::BloomPasses(shaders, CameraWith(additive, 4));
    REQUIRE(plus.size() == 8);
    CHECK_MESSAGE((ParametersOf(plus[7]).scaleBlend[3] == 0.0F && ParametersOf(plus[7]).scaleBlend[2] > 0.0F), "[bloom-additive-alpha] Additive: alpha 0, the factor kept");
    CHECK_MESSAGE(ParametersOf(plus[0]).flags[1] == 0.0F, "[bloom-no-threshold] a threshold of 0 takes none");
}

TEST_CASE("render: no bloom passes for a camera without Bloom or a chain") {
    R::RenderShaders shaders;
    R::ExtractedCamera none = CameraWith(R::Bloom{}, 4);
    none.bloom.reset();
    CHECK_MESSAGE(R::BloomPasses(shaders, none).empty(), "[bloom-none] no Bloom");
    CHECK_MESSAGE(R::BloomPasses(shaders, CameraWith(R::Bloom{}, 0)).empty(), "[bloom-no-chain] no chain");
}
