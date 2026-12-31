// Ported from Bevy (bevy_post_process/src/bloom/mod.rs; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// A Hdr camera's bloom (Bloom.hpp).
#include "engine/render/Bloom.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <string_view>
#include <utility>

#include "engine/render/Compose.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

PassFullscreen BloomPass(RenderShaders& shaders, const std::string_view source, const TextureId input, const TextureId target,
                         const ShaderAbi::BloomParameters& parameters) {
    PassFullscreen pass;
    pass.target = target;
    pass.shader = shaders.Named(ShaderAbi::ShaderName(source));
    pass.inputs = {input};
    pass.parameters.resize(sizeof(parameters));
    std::memcpy(pass.parameters.data(), &parameters, sizeof(parameters));
    return pass;
}

} // namespace

std::uint32_t BloomMipCount(const std::uint32_t maxMipDimension) noexcept {
    // ilog2(x) is bit_width(x) - 1, so max(ilog2, 2) - 1 is max(bit_width, 3) - 2.
    return std::max<std::uint32_t>(static_cast<std::uint32_t>(std::bit_width(maxMipDimension)), 3U) - 2U;
}

TargetSize BloomMipSize(const TargetSize viewport, const std::uint32_t maxMipDimension, const std::uint32_t mip) noexcept {
    // In f32, as Bevy (viewport.as_vec2() * mip_height_ratio).round().
    const float ratio = viewport.height != 0 ? static_cast<float>(maxMipDimension) / static_cast<float>(viewport.height) : 0.0F;
    const auto scaled = [&](const std::uint32_t side) {
        return std::max<std::uint32_t>(static_cast<std::uint32_t>(std::round(static_cast<float>(side) * ratio)), 1U);
    };
    const TargetSize base{scaled(viewport.width), scaled(viewport.height)};
    return TargetSize{std::max<std::uint32_t>(base.width >> mip, 1U), std::max<std::uint32_t>(base.height >> mip, 1U)};
}

float BloomBlendFactor(const Bloom& bloom, const float mip, const float maxMip) noexcept {
    float lowFrequencyBoost = (1.0F - std::pow(1.0F - mip / maxMip, 1.0F / (1.0F - bloom.lowFrequencyBoostCurvature))) * bloom.lowFrequencyBoost;
    const float highPass = 1.0F - std::clamp((mip / maxMip - bloom.highPassFrequency) / bloom.highPassFrequency, 0.0F, 1.0F);
    if (bloom.compositeMode == Bloom::CompositeMode::EnergyConserving) lowFrequencyBoost *= 1.0F - bloom.intensity;
    return (bloom.intensity + lowFrequencyBoost) * highPass;
}

BloomNeed BloomNeedOf(const std::uint64_t camera, const TargetSize viewport, const Bloom& bloom) noexcept {
    return BloomNeed{camera, BloomMipSize(viewport, bloom.maxMipDimension, 0), BloomMipCount(bloom.maxMipDimension)};
}

const BloomTargets::Chain* BloomTargets::Of(const std::uint64_t camera) const noexcept {
    const auto it = std::find_if(chains.begin(), chains.end(), [&](const Chain& c) { return c.need.camera == camera; });
    return it != chains.end() ? &*it : nullptr;
}

void SyncBloomTargets(const std::span<const BloomNeed> needs, RenderTextures& textures, BloomTargets& targets) {
    std::vector<BloomTargets::Chain> kept;
    for (const BloomNeed& need : needs) {
        const auto same = std::find_if(targets.chains.begin(), targets.chains.end(), [&](const BloomTargets::Chain& c) { return c.need == need; });
        if (same != targets.chains.end()) {
            kept.push_back(std::move(*same));
            targets.chains.erase(same);
            continue;
        }
        BloomTargets::Chain made{need, {}};
        for (std::uint32_t mip = 0; mip < need.mips; ++mip) {
            RenderTargetDesc desc;
            desc.size = TargetSize{std::max<std::uint32_t>(need.size.width >> mip, 1U), std::max<std::uint32_t>(need.size.height >> mip, 1U)};
            desc.format = RenderTargetFormat::Rgba16Float;
            desc.filter = TextureFilter::Linear;
            made.mips.push_back(textures.CreateTarget(desc));
        }
        kept.push_back(std::move(made));
    }
    for (const BloomTargets::Chain& gone : targets.chains) {
        for (const TextureId mip : gone.mips) textures.Release(mip);
    }
    targets.chains = std::move(kept);
}

std::vector<PassFullscreen> BloomPasses(RenderShaders& shaders, const ExtractedCamera& camera) {
    std::vector<PassFullscreen> passes;
    if (!camera.bloom || camera.bloomMips.empty() || !camera.picture) return passes;
    // The current picture (Compose.hpp): what the passes before it in the PostProcess phase left (its TAA's).
    const TextureId picture = *CurrentPicture(camera);
    const Bloom& bloom = *camera.bloom;
    const std::vector<TextureId>& mips = camera.bloomMips;
    const auto count = static_cast<std::uint32_t>(mips.size());

    ShaderAbi::BloomParameters down{};
    const float threshold = bloom.prefilter.threshold;
    const float knee = threshold * std::clamp(bloom.prefilter.thresholdSoftness, 0.0F, 1.0F);
    down.threshold[0] = threshold;
    down.threshold[1] = threshold - knee;
    down.threshold[2] = 2.0F * knee;
    down.threshold[3] = 0.25F / (knee + 0.00001F);
    down.scaleBlend[0] = bloom.scale.x;
    down.scaleBlend[1] = bloom.scale.y;
    // The first downsample: the camera's viewport over its picture (as large as its target).
    ShaderAbi::BloomParameters first = down;
    const Camera::ComputedCamera& c = camera.computed;
    const auto targetWidth = static_cast<float>(c.targetPhysicalSize.x);
    const auto targetHeight = static_cast<float>(c.targetPhysicalSize.y);
    first.viewport[0] = static_cast<float>(c.viewport.position.x) / targetWidth;
    first.viewport[1] = static_cast<float>(c.viewport.position.y) / targetHeight;
    first.viewport[2] = static_cast<float>(c.viewport.size.x) / targetWidth;
    first.viewport[3] = static_cast<float>(c.viewport.size.y) / targetHeight;
    first.flags[0] = 1.0F;
    first.flags[1] = threshold > 0.0F ? 1.0F : 0.0F;
    passes.push_back(BloomPass(shaders, ShaderAbi::kBloomDownsampleFragmentSource, picture, mips[0], first));
    down.viewport[2] = 1.0F;
    down.viewport[3] = 1.0F;
    for (std::uint32_t mip = 1; mip < count; ++mip) {
        passes.push_back(BloomPass(shaders, ShaderAbi::kBloomDownsampleFragmentSource, mips[mip - 1], mips[mip], down));
    }

    // The upsamples, from the last level up; the last one over the picture's viewport.
    const auto maxMip = static_cast<float>(count - 1);
    const auto up = [&](const std::uint32_t mip) {
        ShaderAbi::BloomParameters p{};
        p.scaleBlend[0] = bloom.scale.x;
        p.scaleBlend[1] = bloom.scale.y;
        const float factor = BloomBlendFactor(bloom, static_cast<float>(mip), maxMip);
        p.scaleBlend[2] = factor;
        p.scaleBlend[3] = bloom.compositeMode == Bloom::CompositeMode::EnergyConserving ? factor : 0.0F;
        return p;
    };
    for (std::uint32_t mip = count - 1; mip >= 1; --mip) {
        PassFullscreen pass = BloomPass(shaders, ShaderAbi::kBloomUpsampleFragmentSource, mips[mip], mips[mip - 1], up(mip));
        pass.blend = BlendMode::Premultiplied;
        passes.push_back(std::move(pass));
    }
    PassFullscreen last = BloomPass(shaders, ShaderAbi::kBloomUpsampleFragmentSource, mips[0], picture, up(0));
    last.viewport = PixelRect{static_cast<std::uint32_t>(c.viewport.position.x), static_cast<std::uint32_t>(c.viewport.position.y),
                              static_cast<std::uint32_t>(c.viewport.size.x), static_cast<std::uint32_t>(c.viewport.size.y)};
    last.blend = BlendMode::Premultiplied;
    passes.push_back(std::move(last));
    return passes;
}

} // namespace GYO::Engine::Render
