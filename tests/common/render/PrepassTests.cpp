// A 3D camera's prepass and SSAO as data (C declaration section 5; Design Invariants RD-28, RD-2, RD-4): the
// components' defaults and sample counts, the need a camera's components make, its targets, the prepass pass, the three
// compute passes and their parameters, a compute pass's reads and writes (RP-3), the prepass vertex variant of a
// material and the shadow passes that take it. No World, no backend. Tags "[pp-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Prepass.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/ShaderData.hpp"
#include "engine/render/Shadows.hpp"
#include "engine/transform/Transform.hpp"

namespace C = GYO::Engine::Camera;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

// A 3D camera at the origin looking along +Z on a target of size (on a viewport of it), perspective.
R::ExtractedCamera Camera3d(const C::TargetSize size = C::TargetSize{{40, 24}, 1.0F}, const std::optional<C::Viewport>& viewport = std::nullopt) {
    C::Camera settings;
    settings.viewport = viewport;
    R::ExtractedCamera camera;
    camera.entity = 9;
    camera.computed = C::Compute(settings, C::Projection{C::PerspectiveProjection{}}, &size);
    camera.view = C::ViewOf(camera.computed, T::GlobalTransform{});
    camera.is3d = true;
    return camera;
}

R::Draw3D DrawOf(const std::uint32_t material, const R::BlendMode blend = R::BlendMode::Opaque, const bool depthWrite = true) {
    R::Draw3D draw;
    draw.material = material;
    draw.blend = blend;
    draw.depthWrite = depthWrite;
    draw.indexCount = 3;
    draw.instanceCount = 1;
    return draw;
}

R::ExtractedShaderVariant VariantOf(const R::ShaderVariantKey key, const std::uint32_t id) { return R::ExtractedShaderVariant{key, R::ShaderId{id}}; }

} // namespace

TEST_CASE("render: SSAO's defaults are Bevy's; its quality levels' sample counts; Custom takes its own") {
    const R::ScreenSpaceAmbientOcclusion ssao;
    CHECK_MESSAGE((ssao.qualityLevel == R::ScreenSpaceAmbientOcclusion::QualityLevel::High && ssao.constantObjectThickness == 0.25F &&
                   ssao.radius == 0.5F * 1.457F),
                  "[pp-defaults] High, thickness 0.25, the radius XeGTAO's (ssao/mod.rs:138-150, ssao.wesl:26)");
    using Q = R::ScreenSpaceAmbientOcclusion::QualityLevel;
    const auto counts = [](const Q level) {
        R::ScreenSpaceAmbientOcclusion s;
        s.qualityLevel = level;
        s.customSlices = 7;
        s.customSamplesPerSliceSide = 5;
        return R::SampleCountsOf(s);
    };
    CHECK_MESSAGE((counts(Q::Low) == R::SsaoSampleCounts{1, 2} && counts(Q::Medium) == R::SsaoSampleCounts{2, 2} && counts(Q::High) == R::SsaoSampleCounts{3, 3} &&
                   counts(Q::Ultra) == R::SsaoSampleCounts{9, 3} && counts(Q::Custom) == R::SsaoSampleCounts{7, 5}),
                  "[pp-quality] ssao/mod.rs:166-175");
}

TEST_CASE("render: a data target's values are taken as they are: the normals' and SSAO's formats are neither encoded nor decoded") {
    CHECK_MESSAGE((R::ColourSpaceOf(R::RenderTargetFormat::Rgb10a2Unorm) == R::ColourSpace::Linear &&
                   R::ColourSpaceOf(R::RenderTargetFormat::R16Float) == R::ColourSpace::Linear),
                  "[pp-data-formats-linear] drawn on as values");
    CHECK_MESSAGE((R::SampledAsLinear(R::RenderTargetFormat::Rgb10a2Unorm) && R::SampledAsLinear(R::RenderTargetFormat::R16Float)),
                  "[pp-data-formats-sampled] sampled as values, not decoded as sRGB bytes");
}

TEST_CASE("pipeline3d: a camera's prepass need: SSAO brings the normals; not on a multisampled camera; none without a marker") {
    const R::TargetSize viewport{40, 24};
    CHECK_MESSAGE(!R::PrepassNeedOf(1, std::nullopt, 1, false, false, false, viewport).has_value(), "[pp-need-none] no marker, no prepass");
    const std::optional<R::PrepassNeed> depth = R::PrepassNeedOf(1, std::nullopt, 1, true, false, false, viewport);
    CHECK_MESSAGE((depth && !depth->normals && !depth->ssaoViewport), "[pp-need-depth] DepthPrepass: the depth alone");
    const std::optional<R::PrepassNeed> normals = R::PrepassNeedOf(1, std::nullopt, 4, false, true, false, viewport);
    CHECK_MESSAGE((normals && normals->normals && normals->samples == 4 && !normals->ssaoViewport), "[pp-need-normals] NormalPrepass: its normals, of the camera's samples");
    const std::optional<R::PrepassNeed> ssao = R::PrepassNeedOf(1, R::TextureId{5}, 1, false, false, true, viewport);
    CHECK_MESSAGE((ssao && ssao->normals && ssao->ssaoViewport == viewport && ssao->output == R::TextureId{5}),
                  "[pp-need-ssao] SSAO: both prepasses and its targets of the viewport's size");
    const std::optional<R::PrepassNeed> msaa = R::PrepassNeedOf(1, std::nullopt, 4, false, false, true, viewport);
    CHECK_MESSAGE((msaa && msaa->normals && !msaa->ssaoViewport && R::IsMultisampled(4) && !R::IsMultisampled(1)),
                  "[pp-need-msaa] multisampled: the prepass, no SSAO (skipped)");
    CHECK_MESSAGE(!R::PrepassNeedOf(1, std::nullopt, 1, false, false, true, R::TargetSize{0, 24})->ssaoViewport, "[pp-need-empty] no viewport, no SSAO");
    CHECK_MESSAGE((depth->depthCopy && ssao->depthCopy && !normals->depthCopy && !msaa->depthCopy),
                  "[pp-need-depth-copy] one sample: the copy of its depth a material samples (E3); multisampled: none");
}

TEST_CASE("pipeline3d: a camera's prepass targets: normals and SSAO's made once, kept while the need is, let go after") {
    R::RenderTextures textures;
    R::PrepassTargets targets;
    const R::PrepassNeed need = *R::PrepassNeedOf(3, std::nullopt, 1, false, false, true, R::TargetSize{40, 24});
    R::SyncPrepassTargets(std::vector<R::PrepassNeed>{need}, textures, targets);
    const R::PrepassTargets::Entry* entry = targets.Of(3);
    REQUIRE((entry != nullptr && entry->pictures.normals && entry->pictures.ssao));
    const R::SsaoPictures ssao = *entry->pictures.ssao;
    const R::TextureId normalsId = *entry->pictures.normals;
    const R::RenderTargetDesc* normals = textures.FindTarget(normalsId);
    const R::RenderTargetDesc* chain = textures.FindTarget(ssao.depthChain);
    const R::RenderTargetDesc* noisy = textures.FindTarget(ssao.noisy);
    const R::RenderTargetDesc* differences = textures.FindTarget(ssao.depthDifferences);
    const R::RenderTargetDesc* occlusion = textures.FindTarget(ssao.occlusion);
    REQUIRE((normals && chain && noisy && differences && occlusion));
    CHECK_MESSAGE((normals->format == R::RenderTargetFormat::Rgb10a2Unorm && normals->filter == R::TextureFilter::Nearest &&
                   std::holds_alternative<R::FollowTarget>(normals->size)),
                  "[pp-targets-normals] Rgb10a2Unorm, the camera's target's size (Bevy's NORMAL_PREPASS_FORMAT)");
    CHECK_MESSAGE((ssao.depthChainSize == R::TargetSize{48, 32} && chain->levels == Abi::kSsaoDepthLevels && chain->storage &&
                   chain->format == R::RenderTargetFormat::R16Float && chain->filter == R::TextureFilter::Linear),
                  "[pp-targets-chain] the depth chain: whole groups of 16, five levels, written by a compute pass");
    CHECK_MESSAGE((std::get<R::TargetSize>(noisy->size) == R::TargetSize{40, 24} && noisy->storage && differences->storage &&
                   differences->format == R::RenderTargetFormat::Rgba8Unorm && occlusion->storage && occlusion->format == R::RenderTargetFormat::R16Float &&
                   std::holds_alternative<R::FollowTarget>(occlusion->size)),
                  "[pp-targets-ssao] the noisy occlusion and depth differences of the viewport, the occlusion of the target");
    REQUIRE(entry->pictures.depthCopy);
    const R::TextureId copyId = *entry->pictures.depthCopy;
    const R::RenderTargetDesc* copy = textures.FindTarget(copyId);
    REQUIRE(copy != nullptr);
    CHECK_MESSAGE((copy->format == R::RenderTargetFormat::Depth && copy->samples == 1 && std::holds_alternative<R::FollowTarget>(copy->size) &&
                   std::get<R::FollowTarget>(copy->size).target == need.output),
                  "[pp-targets-depth-copy] the depth copy: Depth, one sample, the camera's target's size");
    R::SyncPrepassTargets(std::vector<R::PrepassNeed>{need}, textures, targets);
    CHECK_MESSAGE((targets.Of(3) != nullptr && targets.Of(3)->pictures.ssao == ssao && targets.Of(3)->pictures.depthCopy == copyId),
                  "[pp-targets-kept] the same need keeps them");
    R::SyncPrepassTargets({}, textures, targets);
    CHECK_MESSAGE((targets.Of(3) == nullptr && textures.FindTarget(ssao.occlusion) == nullptr && textures.FindTarget(ssao.depthChain) == nullptr &&
                   textures.FindTarget(normalsId) == nullptr && textures.FindTarget(copyId) == nullptr),
                  "[pp-targets-released] no need: let go");
}

TEST_CASE("pipeline3d: the prepass is the 3D pass's view and its opaque depth-writing draws, with their materials, on its depth") {
    R::ExtractedCamera camera = Camera3d();
    camera.prepass = true;
    camera.normals = R::TextureId{11};
    camera.depthCopy = R::TextureId{12};
    R::Pass3D pass;
    pass.depth = R::TextureId{10};
    pass.clipFromWorld = M::MakeScale({2.0F, 2.0F, 2.0F});
    pass.materials.resize(2);
    pass.instances.resize(4);
    pass.draws = {DrawOf(1), DrawOf(0, R::BlendMode::Alpha, false), DrawOf(0, R::BlendMode::Opaque, false), DrawOf(0, R::BlendMode::Add)};
    R::Draw3D noTest = DrawOf(1);
    noTest.depthTest = false;
    pass.draws.push_back(noTest);
    const std::optional<R::PassDepth> prepass = R::PrepassOf(camera, pass);
    REQUIRE(prepass.has_value());
    CHECK_MESSAGE((prepass->target == R::TextureId{10} && prepass->normals == R::TextureId{11} && prepass->clearDepth &&
                   prepass->clipFromWorld.values[0] == 2.0F && prepass->instances.size() == 4 && prepass->materials.size() == 2),
                  "[pp-prepass-view] on the 3D pass's depth and the camera's normals; its view, instances and materials");
    CHECK_MESSAGE(prepass->depthCopy == R::TextureId{12}, "[pp-prepass-depth-copy] its depth copied to the camera's copy");
    REQUIRE_MESSAGE(prepass->draws.size() == 1, "[pp-prepass-opaque] the opaque, depth-testing, depth-writing draw alone");
    CHECK_MESSAGE((prepass->draws[0].material == std::optional<std::uint32_t>{1} && prepass->draws[0].indexCount == 3),
                  "[pp-prepass-material] with its material, for the material's vertex stage");
    pass.clearDepth = false;
    CHECK_MESSAGE(!R::PrepassOf(camera, pass)->clearDepth, "[pp-prepass-keep] a 3D pass that keeps the depth: so does its prepass");
    camera.prepass = false;
    CHECK_MESSAGE(!R::PrepassOf(camera, pass).has_value(), "[pp-prepass-none] no prepass on the camera");
    camera.prepass = true;
    pass.depth.reset();
    CHECK_MESSAGE(!R::PrepassOf(camera, pass).has_value(), "[pp-prepass-no-depth] none without a depth");
}

TEST_CASE("pipeline3d: SSAO's three passes: the chain from the depth, the occlusion from the chain and normals, denoised into the target") {
    // A viewport of no whole groups (the last group covers its rest), away from the target's corner.
    R::ExtractedCamera camera = Camera3d(C::TargetSize{{64, 40}, 1.0F}, C::Viewport{{6, 4}, {42, 26}});
    camera.depth = R::TextureId{10};
    camera.normals = R::TextureId{11};
    camera.ssao = R::ScreenSpaceAmbientOcclusion{};
    camera.ssao->qualityLevel = R::ScreenSpaceAmbientOcclusion::QualityLevel::Medium;
    camera.ssaoPictures = R::SsaoPictures{R::TextureId{20}, R::TargetSize{48, 32}, R::TextureId{21}, R::TextureId{22}, R::TextureId{23}};
    R::RenderShaders shaders;
    const std::vector<R::PassCompute> passes = R::SsaoPasses(shaders, camera);
    REQUIRE_MESSAGE(passes.size() == 3, "[pp-ssao-three] three compute passes");
    const auto name = [&](const R::PassCompute& p) { return *shaders.NameOf(p.shader); };
    CHECK_MESSAGE((name(passes[0]) == "ssao_preprocess_depth.comp" && name(passes[1]) == "ssao.comp" && name(passes[2]) == "ssao_spatial_denoise.comp"),
                  "[pp-ssao-shaders] Bevy's three shaders, in order");
    CHECK_MESSAGE((passes[0].inputs == std::vector<R::TextureId>{R::TextureId{10}} && passes[0].outputs.size() == Abi::kSsaoDepthLevels &&
                   passes[0].outputs[4] == R::ComputeOutput{R::TextureId{20}, 4} && passes[0].groups == std::array<std::uint32_t, 3>{3, 2, 1}),
                  "[pp-ssao-chain] the depth into the chain's five levels; a group per 16 x 16 of the chain");
    CHECK_MESSAGE((passes[1].inputs == std::vector<R::TextureId>{R::TextureId{20}, R::TextureId{11}} &&
                   passes[1].outputs == std::vector<R::ComputeOutput>{{R::TextureId{21}, 0}, {R::TextureId{22}, 0}} &&
                   passes[1].groups == std::array<std::uint32_t, 3>{6, 4, 1}),
                  "[pp-ssao-occlusion] the chain and the normals into the noisy occlusion and the depth differences; a group per 8 x 8 of the viewport");
    CHECK_MESSAGE((passes[2].inputs == std::vector<R::TextureId>{R::TextureId{21}, R::TextureId{22}} &&
                   passes[2].outputs == std::vector<R::ComputeOutput>{{R::TextureId{23}, 0}} && passes[2].groups == passes[1].groups),
                  "[pp-ssao-denoise] denoised into the occlusion");
    REQUIRE(passes[1].parameters.size() == sizeof(Abi::SsaoParameters));
    Abi::SsaoParameters parameters{};
    std::memcpy(&parameters, passes[1].parameters.data(), sizeof(parameters));
    CHECK_MESSAGE((parameters.viewport[0] == 6.0F && parameters.viewport[1] == 4.0F && parameters.viewport[2] == 42.0F && parameters.viewport[3] == 26.0F &&
                   parameters.depthUvScale[0] == 42.0F / 48.0F &&
                   parameters.depthUvScale[1] == 26.0F / 32.0F),
                  "[pp-ssao-viewport] the viewport (its place in the target and its size) and the chain's part of it");
    CHECK_MESSAGE((parameters.settings[0] == camera.ssao->radius && parameters.settings[1] == 0.25F &&
                   parameters.settings[2] == camera.computed.clipFromView.values[0] && parameters.counts[0] == 2 && parameters.counts[1] == 2),
                  "[pp-ssao-settings] the radius, the thickness, the projection's x scale, the quality's counts");
    const std::optional<M::Matrix4> viewFromClip = M::Inverse(camera.computed.clipFromView);
    REQUIRE(viewFromClip.has_value());
    CHECK_MESSAGE((parameters.viewFromClip[0] == viewFromClip->values[0] && parameters.viewFromClip[14] == viewFromClip->values[14] &&
                   parameters.viewFromWorld[12] == camera.view.viewFromWorld.values[12]),
                  "[pp-ssao-matrices] view from clip and from world");
    // The far plane's depth (farClip 1000), with a slanted nearClipPlane as without.
    C::PerspectiveProjection projection;
    projection.nearClipPlane = M::MakePlane(M::Vec3{0.0F, 0.0F, 0.4F}, M::Vec3{0.28F, 0.0F, 0.96F});
    const C::TargetSize size{{64, 40}, 1.0F};
    R::ExtractedCamera slanted = camera;
    slanted.computed = C::Compute(C::Camera{}, C::Projection{projection}, &size);
    const std::vector<R::PassCompute> cut = R::SsaoPasses(shaders, slanted);
    REQUIRE(cut.size() == 3);
    Abi::SsaoParameters cutParameters{};
    std::memcpy(&cutParameters, cut[0].parameters.data(), sizeof(cutParameters));
    CHECK_MESSAGE((std::fabs(parameters.settings[3] - 1000.0F) < 2.0F && cutParameters.settings[3] == parameters.settings[3]),
                  "[pp-ssao-far] " << parameters.settings[3] << ", " << cutParameters.settings[3]);
    R::ExtractedCamera without = camera;
    without.ssaoPictures.reset();
    CHECK_MESSAGE(R::SsaoPasses(shaders, without).empty(), "[pp-ssao-none] none without its targets (a multisampled camera's)");
}

TEST_CASE("render: a compute pass writes its outputs' targets and reads its inputs (RP-3); its first output is its target") {
    R::PassCompute pass;
    pass.inputs = {R::TextureId{1}, R::TextureId{2}};
    pass.outputs = {R::ComputeOutput{R::TextureId{3}, 0}, R::ComputeOutput{R::TextureId{3}, 1}, R::ComputeOutput{R::TextureId{4}, 0}};
    const R::RenderPass item = pass;
    const R::PassWrites writes = R::WritesOf(item);
    CHECK_MESSAGE((writes.Writes(R::TextureId{3}) && writes.Writes(R::TextureId{4}) && !writes.Writes(R::TextureId{1}) && !writes.colour),
                  "[pp-compute-writes] its outputs' targets, no colour");
    CHECK_MESSAGE(R::TargetOf(item) == std::optional<R::TextureId>{R::TextureId{3}}, "[pp-compute-target] its first output");
    CHECK_MESSAGE(std::string(R::PassKindName(item)) == "PassCompute", "[pp-compute-name] its kind's name");
    R::RenderTextures textures;
    R::RenderTargetDesc desc;
    desc.size = R::TargetSize{8, 8};
    desc.storage = true;
    desc.format = R::RenderTargetFormat::R16Float;
    const R::TextureId written = textures.CreateTarget(desc);
    const R::TextureId read = textures.CreateTarget(desc);
    R::PassCompute reads;
    reads.inputs = {read};
    reads.outputs = {R::ComputeOutput{written, 0}};
    R::RenderCommands commands;
    commands.passes = {reads};
    CHECK_MESSAGE(R::FirstUnwrittenRead(commands, textures).has_value(), "[pp-compute-reads] an input no pass wrote is read unwritten");
    R::PassCompute first;
    first.outputs = {R::ComputeOutput{read, 0}};
    commands.passes.insert(commands.passes.begin(), first);
    CHECK_MESSAGE(!R::FirstUnwrittenRead(commands, textures).has_value(), "[pp-compute-written] written by a compute pass before");
    R::RenderFrameReceipt receipt;
    receipt.RecordApplied(read, R::TargetSize{8, 8});
    receipt.RecordApplied(written, R::TargetSize{8, 8});
    receipt.RecordDrawn(read);
    receipt.RecordDrawn(written);
    textures.EndFrame(commands, receipt);
    CHECK_MESSAGE((textures.HasPicture(read) && textures.HasPicture(written)), "[pp-compute-picture] a target a compute pass wrote has a picture after");
}

TEST_CASE("render shader data: a material's prepass vertex variant; a prepass wants its main one where it has none; never a fragment one") {
    R::ExtractedMaterial material;
    material.shaders = {VariantOf(R::VertexKey(), 3), VariantOf(R::FragmentKey(R::ColourSpace::Encoded), 4)};
    CHECK_MESSAGE(R::ShaderIdFor(material, R::VertexKey(R::ShaderPass::Prepass)) == R::ShaderId{3}, "[pp-variant-fallback] the main vertex variant");
    material.shaders.push_back(VariantOf(R::VertexKey(R::ShaderPass::Prepass), 5));
    CHECK_MESSAGE((R::ShaderIdFor(material, R::VertexKey(R::ShaderPass::Prepass)) == R::ShaderId{5} && R::ShaderIdFor(material, R::VertexKey()) == R::ShaderId{3}),
                  "[pp-variant-prepass] its prepass variant for the prepass; the main one for the main pass");
    R::ExtractedMaterial engine;
    engine.shaders = {VariantOf(R::FragmentKey(R::ColourSpace::Encoded), 4)};
    CHECK_MESSAGE(R::ShaderIdFor(engine, R::VertexKey(R::ShaderPass::Prepass)) == R::ShaderId{}, "[pp-variant-engine] none: the Engine's");
    R::ShaderVariantKey fragmentPrepass = R::FragmentKey(R::ColourSpace::Encoded);
    fragmentPrepass.pass = R::ShaderPass::Prepass;
    CHECK_MESSAGE(R::ShaderIdFor(material, fragmentPrepass) == R::ShaderId{}, "[pp-variant-fragment] no fallback for a fragment stage");
}

TEST_CASE("render shader data: a draw that crossfades takes a material's dithered variant; its plain one where it has none (F2)") {
    // F declaration 2.3 point 4, Design Invariant RD-16: a game shader that has no dithered variant draws its instances
    // whole in the margins.
    R::ExtractedMaterial material;
    material.shaders = {VariantOf(R::VertexKey(), 3), VariantOf(R::FragmentKey(R::ColourSpace::Encoded), 4)};
    CHECK_MESSAGE((R::ShaderIdFor(material, R::FragmentKey(R::ColourSpace::Encoded, true)) == R::ShaderId{4} &&
                   R::ShaderIdFor(material, R::VertexKey(R::ShaderPass::Main, true)) == R::ShaderId{3}),
                  "[lf-variant-fallback] without a dithered variant, the plain one");
    CHECK_MESSAGE(R::ShaderIdFor(material, R::VertexKey(R::ShaderPass::Prepass, true)) == R::ShaderId{3},
                  "[lf-variant-fallback] a dithered prepass: the main vertex variant, plain");
    material.shaders.push_back(VariantOf(R::FragmentKey(R::ColourSpace::Encoded, true), 5));
    material.shaders.push_back(VariantOf(R::VertexKey(R::ShaderPass::Main, true), 6));
    CHECK_MESSAGE((R::ShaderIdFor(material, R::FragmentKey(R::ColourSpace::Encoded, true)) == R::ShaderId{5} &&
                   R::ShaderIdFor(material, R::FragmentKey(R::ColourSpace::Encoded)) == R::ShaderId{4} &&
                   R::ShaderIdFor(material, R::VertexKey(R::ShaderPass::Prepass, true)) == R::ShaderId{6}),
                  "[lf-variant-dither] its dithered variants for a draw that crossfades, its plain ones for one that does not");
}

TEST_CASE("pipeline3d: a shadow pass draws a caster with its material's own vertex stage; casters of one mesh and vertex stage one draw") {
    std::vector<R::ExtractedMaterial> materials(3);
    materials[1].shaders = {R::ExtractedShaderVariant{R::VertexKey(), R::ShaderId{7}}};
    std::vector<R::Extracted3dItem> casters(4);
    for (std::size_t i = 0; i < casters.size(); ++i) {
        casters[i].entity = i + 1;
        casters[i].mesh = R::MeshId{5};
        casters[i].indexCount = 3;
    }
    casters[1].material = 1;
    casters[2].material = 2;
    casters[3].material = 1;
    R::ShadowCascade cascade;
    cascade.worldFromCascade = M::MakeTranslation({4.0F, 5.0F, 6.0F});
    const R::PassDepth pass = R::ShadowPassFor(R::CastersFor(casters, 1, M::Matrix4{}), materials, cascade, R::TextureId{42}, 0, M::Vec3{1, 2, 3});
    CHECK_MESSAGE((std::ranges::equal(pass.worldFromView.values, cascade.worldFromCascade.values) && pass.lodPosition.x == 1.0F && pass.lodPosition.y == 2.0F &&
                   pass.lodPosition.z == 3.0F),
                  "[pp-shadow-view] a material's vertex stage sees the cascade's view and the camera's position (Bevy's light.rs:2010)");
    REQUIRE_MESSAGE(pass.draws.size() == 2, "[pp-shadow-bins] the Engine's vertex stage one draw (materials 0, 2), the material's another");
    std::size_t engine = 0;
    std::size_t own = 0;
    for (const R::DepthDraw& draw : pass.draws) {
        if (!draw.material) {
            engine = draw.instanceCount;
        } else {
            own = draw.instanceCount;
            CHECK_MESSAGE(pass.materials[*draw.material].shaders == materials[1].shaders, "[pp-shadow-material] the pass carries the material it names");
        }
    }
    CHECK_MESSAGE((engine == 2 && own == 2 && pass.materials.size() == 1), "[pp-shadow-instances] two each; the material with a vertex stage carried once");
}
