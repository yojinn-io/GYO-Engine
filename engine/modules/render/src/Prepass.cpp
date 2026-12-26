// A 3D camera's prepass and SSAO (Prepass.hpp).
#include "engine/render/Prepass.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <utility>

#include "engine/base/Assert.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

RenderTargetDesc StorageTarget(const TargetSize size, const RenderTargetFormat format, const TextureFilter filter) {
    RenderTargetDesc desc;
    desc.size = size;
    desc.format = format;
    desc.filter = filter;
    desc.storage = true;
    return desc;
}

SsaoPictures MakeSsaoPictures(const TargetSize viewport, const std::optional<TextureId>& output, RenderTextures& textures) {
    SsaoPictures made;
    made.depthChainSize = SsaoDepthChainSize(viewport);
    // Bevy samples the chain with its linear sampler, at a level the sample's spread picks (ssao.wesl:90-93).
    RenderTargetDesc chain = StorageTarget(made.depthChainSize, RenderTargetFormat::R16Float, TextureFilter::Linear);
    chain.levels = ShaderAbi::kSsaoDepthLevels;
    made.depthChain = textures.CreateTarget(chain);
    made.noisy = textures.CreateTarget(StorageTarget(viewport, RenderTargetFormat::R16Float, TextureFilter::Nearest));
    made.depthDifferences = textures.CreateTarget(StorageTarget(viewport, RenderTargetFormat::Rgba8Unorm, TextureFilter::Nearest));
    RenderTargetDesc occlusion;
    occlusion.size = FollowTarget{output};
    occlusion.format = RenderTargetFormat::R16Float;
    occlusion.filter = TextureFilter::Nearest;
    occlusion.storage = true;
    made.occlusion = textures.CreateTarget(occlusion);
    return made;
}

void ReleaseSsaoPictures(const SsaoPictures& gone, RenderTextures& textures) {
    textures.Release(gone.occlusion);
    textures.Release(gone.depthDifferences);
    textures.Release(gone.noisy);
    textures.Release(gone.depthChain);
}

std::uint32_t GroupsOver(const std::uint32_t pixels, const std::uint32_t groupPixels) noexcept {
    return (pixels + groupPixels - 1) / groupPixels;
}

PassCompute SsaoPass(RenderShaders& shaders, const std::string_view source, std::vector<TextureId> inputs, std::vector<ComputeOutput> outputs,
                     const ShaderAbi::SsaoParameters& parameters, const std::uint32_t groupsX, const std::uint32_t groupsY) {
    PassCompute pass;
    pass.shader = shaders.Named(ShaderAbi::ShaderName(source));
    pass.inputs = std::move(inputs);
    pass.outputs = std::move(outputs);
    pass.parameters.resize(sizeof(parameters));
    std::memcpy(pass.parameters.data(), &parameters, sizeof(parameters));
    pass.groups = {groupsX, groupsY, 1};
    return pass;
}

} // namespace

std::optional<PrepassNeed> PrepassNeedOf(const std::uint64_t camera, const std::optional<TextureId>& output, const std::uint32_t samples,
                                         const bool depthPrepass, const bool normalPrepass, const bool ssao, const TargetSize viewport, const bool motion) {
    if (!depthPrepass && !normalPrepass && !ssao && !motion) return std::nullopt;
    PrepassNeed need{.camera = camera, .output = output, .samples = samples, .normals = normalPrepass || ssao, .motion = motion,
                     .ssaoViewport = std::nullopt, .depthCopy = samples == 1};
    if (ssao && !IsMultisampled(samples) && viewport.width > 0 && viewport.height > 0) need.ssaoViewport = viewport;
    return need;
}

const PrepassTargets::Entry* PrepassTargets::Of(const std::uint64_t camera) const noexcept {
    const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.need.camera == camera; });
    return it != entries.end() ? &*it : nullptr;
}

void SyncPrepassTargets(const std::span<const PrepassNeed> needs, RenderTextures& textures, PrepassTargets& targets) {
    std::vector<PrepassTargets::Entry> kept;
    for (const PrepassNeed& need : needs) {
        const auto same = std::find_if(targets.entries.begin(), targets.entries.end(), [&](const PrepassTargets::Entry& e) { return e.need == need; });
        if (same != targets.entries.end()) {
            kept.push_back(*same);
            targets.entries.erase(same);
            continue;
        }
        PrepassTargets::Entry made{need, {}};
        if (need.normals) {
            RenderTargetDesc normals;
            normals.size = FollowTarget{need.output};
            normals.format = RenderTargetFormat::Rgb10a2Unorm;
            normals.filter = TextureFilter::Nearest;
            normals.samples = need.samples;
            made.pictures.normals = textures.CreateTarget(normals);
        }
        if (need.motion) {
            RenderTargetDesc motion;
            motion.size = FollowTarget{need.output};
            motion.format = RenderTargetFormat::Rg16Float;
            motion.filter = TextureFilter::Nearest;
            made.pictures.motion = textures.CreateTarget(motion);
        }
        if (need.ssaoViewport) made.pictures.ssao = MakeSsaoPictures(*need.ssaoViewport, need.output, textures);
        if (need.depthCopy) {
            RenderTargetDesc copy;
            copy.size = FollowTarget{need.output};
            copy.format = RenderTargetFormat::Depth;
            copy.filter = TextureFilter::Nearest;
            made.pictures.depthCopy = textures.CreateTarget(copy);
        }
        kept.push_back(made);
    }
    for (const PrepassTargets::Entry& gone : targets.entries) {
        if (gone.pictures.depthCopy) textures.Release(*gone.pictures.depthCopy);
        if (gone.pictures.ssao) ReleaseSsaoPictures(*gone.pictures.ssao, textures);
        if (gone.pictures.motion) textures.Release(*gone.pictures.motion);
        if (gone.pictures.normals) textures.Release(*gone.pictures.normals);
    }
    targets.entries = std::move(kept);
}

TargetSize SsaoDepthChainSize(const TargetSize viewport) noexcept {
    const std::uint32_t g = ShaderAbi::kSsaoDepthGroupPixels;
    return TargetSize{GroupsOver(viewport.width, g) * g, GroupsOver(viewport.height, g) * g};
}

std::optional<PassDepth> PrepassOf(const ExtractedCamera& camera, const Pass3D& pass, PreviousGeometry previous) {
    if (!camera.prepass || !pass.depth) return std::nullopt;
    PassDepth prepass;
    static_cast<MeshGeometry&>(prepass) = static_cast<const MeshGeometry&>(pass);
    prepass.target = *pass.depth;
    prepass.normals = camera.normals;
    if (camera.history && camera.motion) {
        GYO_ASSERT(previous.instances.size() == pass.instances.size() && previous.vertices.size() == pass.vertices.size() &&
                   "a camera's motion prepass takes the frame before's instances and vertices Queue3d gave beside its pass");
        prepass.motion = camera.motion;
        prepass.motionClipFromWorld = camera.view.clipFromWorld;
        prepass.previousClipFromWorld = camera.history->previousClipFromWorld;
        prepass.previousInstances = std::move(previous.instances);
        prepass.previousVertices = std::move(previous.vertices);
    }
    prepass.depthCopy = camera.depthCopy;
    prepass.clearDepth = pass.clearDepth;
    prepass.materials = pass.materials;
    for (const Draw3D& draw : pass.draws) {
        if (!InPrepass(draw)) continue;
        DepthDraw depth;
        static_cast<MeshDraw&>(depth) = static_cast<const MeshDraw&>(draw);
        depth.material = draw.material;
        prepass.draws.push_back(depth);
    }
    return prepass;
}

namespace {

// The view-space depth of the far plane of the camera's projection without a nearClipPlane: where its depth is 1
// (m10 z + m14 = m11 z + m15). None (an infinite far plane): the largest float.
float FarDepthOf(const Math::Matrix4& ordinary) noexcept {
    const auto& m = ordinary.values;
    const float depth = (m[15] - m[14]) / (m[10] - m[11]);
    return depth > 0.0F ? depth : std::numeric_limits<float>::max();
}

} // namespace

std::vector<PassCompute> SsaoPasses(RenderShaders& shaders, const ExtractedCamera& camera) {
    std::vector<PassCompute> passes;
    if (!camera.ssao || !camera.ssaoPictures || !camera.depth || !camera.normals) return passes;
    const std::optional<Math::Matrix4> viewFromClip = Math::Inverse(camera.computed.clipFromView);
    if (!viewFromClip) return passes;
    const SsaoPictures& pictures = *camera.ssaoPictures;
    const ScreenSpaceAmbientOcclusion& ssao = *camera.ssao;
    const Camera::Viewport& vp = camera.computed.viewport;
    const TargetSize viewport{static_cast<std::uint32_t>(vp.size.x), static_cast<std::uint32_t>(vp.size.y)};
    if (viewport.width == 0 || viewport.height == 0) return passes;

    ShaderAbi::SsaoParameters parameters{};
    std::copy(std::begin(viewFromClip->values), std::end(viewFromClip->values), parameters.viewFromClip);
    std::copy(std::begin(camera.view.viewFromWorld.values), std::end(camera.view.viewFromWorld.values), parameters.viewFromWorld);
    parameters.viewport[0] = static_cast<float>(vp.position.x);
    parameters.viewport[1] = static_cast<float>(vp.position.y);
    parameters.viewport[2] = static_cast<float>(viewport.width);
    parameters.viewport[3] = static_cast<float>(viewport.height);
    parameters.depthUvScale[0] = static_cast<float>(viewport.width) / static_cast<float>(pictures.depthChainSize.width);
    parameters.depthUvScale[1] = static_cast<float>(viewport.height) / static_cast<float>(pictures.depthChainSize.height);
    parameters.settings[0] = ssao.radius;
    parameters.settings[1] = ssao.constantObjectThickness;
    parameters.settings[2] = camera.computed.clipFromView.values[0];
    parameters.settings[3] = FarDepthOf(camera.computed.ordinaryClipFromView);
    const SsaoSampleCounts counts = SampleCountsOf(ssao);
    parameters.counts[0] = counts.slices;
    parameters.counts[1] = counts.samplesPerSliceSide;

    std::vector<ComputeOutput> chain;
    for (std::uint32_t level = 0; level < ShaderAbi::kSsaoDepthLevels; ++level) chain.push_back(ComputeOutput{pictures.depthChain, level});
    const std::uint32_t d = ShaderAbi::kSsaoDepthGroupPixels;
    passes.push_back(SsaoPass(shaders, ShaderAbi::kSsaoPreprocessDepthSource, {*camera.depth}, std::move(chain), parameters,
                              pictures.depthChainSize.width / d, pictures.depthChainSize.height / d));
    const std::uint32_t g = ShaderAbi::kSsaoGroupPixels;
    const std::uint32_t groupsX = GroupsOver(viewport.width, g);
    const std::uint32_t groupsY = GroupsOver(viewport.height, g);
    passes.push_back(SsaoPass(shaders, ShaderAbi::kSsaoSource, {pictures.depthChain, *camera.normals},
                              {ComputeOutput{pictures.noisy, 0}, ComputeOutput{pictures.depthDifferences, 0}}, parameters, groupsX, groupsY));
    passes.push_back(SsaoPass(shaders, ShaderAbi::kSsaoSpatialDenoiseSource, {pictures.noisy, pictures.depthDifferences},
                              {ComputeOutput{pictures.occlusion, 0}}, parameters, groupsX, groupsY));
    return passes;
}

} // namespace GYO::Engine::Render
