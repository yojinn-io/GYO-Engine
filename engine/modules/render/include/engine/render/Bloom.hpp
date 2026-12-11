#pragma once

// A Hdr camera's bloom (render-pipeline D declaration 1.3 point 2): its mip chain and its passes, as Bevy's
// bevy_post_process/src/bloom at 6a911653f has them (line numbers below are of that directory). The chain is a target per
// level, as Bevy's WebGL2 path (mod.rs:355-374): SDL_GPU has no view of one level of a texture. ComposePasses puts the
// passes at the start of the camera's PostProcess phase (after the resolve of a multisampled camera, before the author's
// passes of that phase and the tonemapping, as Bevy's bloom.before(tonemapping).in_set(Core3dSystems::PostProcess),
// mod.rs:79).
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

// The levels of a chain: as many times as maxMipDimension halves, less one, at least one (Bevy's
// max_mip_dimension.ilog2().max(2) - 1, mod.rs:326; 512 gives 8).
[[nodiscard]] std::uint32_t BloomMipCount(std::uint32_t maxMipDimension) noexcept;

// The size of level mip of the chain of a camera whose viewport is viewport: level 0 the viewport scaled to
// maxMipDimension high, each to the nearest pixel, at least 1 (mod.rs:327-337); each next level half the one before it,
// at least 1 (as a texture's mip levels).
[[nodiscard]] TargetSize BloomMipSize(TargetSize viewport, std::uint32_t maxMipDimension, std::uint32_t mip) noexcept;

// How much of level mip (0 the chain's first level) a pass puts over the level above it (the camera's picture for
// mip 0), maxMip the chain's last level: Bevy's compute_blend_factor (mod.rs:486-501).
[[nodiscard]] float BloomBlendFactor(const Bloom& bloom, float mip, float maxMip) noexcept;

// A Hdr camera with Bloom drawing this frame, and its chain's shape.
struct BloomNeed final {
    std::uint64_t camera = 0;
    // Level 0's size (BloomMipSize) and the levels (BloomMipCount).
    TargetSize size{};
    std::uint32_t mips = 0;

    friend bool operator==(const BloomNeed&, const BloomNeed&) = default;
};

// The need of a camera whose viewport is viewport and whose Bloom is bloom.
[[nodiscard]] BloomNeed BloomNeedOf(std::uint64_t camera, TargetSize viewport, const Bloom& bloom) noexcept;

// The render World's chains (camera_render registers it and keeps it in step in the extract), keyed by camera: a target
// per level, Rgba16Float, read between its texels linearly (Bevy's Rg11b10Ufloat is not taken: RC-D1-1). Each level is
// written whole by its downsample every frame before anything reads it, so no picture is carried over (RP-3).
struct BloomTargets final {
    static constexpr bool kInSummary = false;
    struct Chain {
        BloomNeed need;
        // Level 0 first.
        std::vector<TextureId> mips;
    };
    std::vector<Chain> chains;

    // The camera's chain, or nullptr (no Bloom drawing this frame).
    [[nodiscard]] const Chain* Of(std::uint64_t camera) const noexcept;
};

// Keeps the chain of each of needs (made the first time, kept while the camera draws with the same need) and lets go of
// the others: a camera that does not draw with Bloom this frame, or draws with another viewport size or levels, has a
// chain made anew (a target's size is fixed when it is made).
void SyncBloomTargets(std::span<const BloomNeed> needs, RenderTextures& textures, BloomTargets& targets);

// A camera's bloom passes (camera.bloom and camera.bloomMips, its current picture: CurrentPicture, Compose.hpp; camera_render
// puts them in its PostProcess phase after its TAA and before its tonemapping): the first downsample, reading the
// picture's viewport into level 0 (Bevy's 13 taps with Karis's average, the threshold when bloom has one); a downsample
// into each next level from the one above it; an upsample of each level, from the last, put over the level above it;
// the last upsample, of level 0, put over the picture's viewport. Each upsample is Premultiplied, its shader writing the
// tent times BloomBlendFactor and, for EnergyConserving, that factor as its alpha (Additive: 0), so it gives Bevy's
// blend-constant states (upsampling_pipeline.rs:75-121) for the colour; the picture's alpha becomes
// c + alpha * (1 - c) (EnergyConserving). shaders: the render World's (kBloomDownsample*, kBloomUpsample*,
// ShaderAbi.hpp). None for a camera without both.
[[nodiscard]] std::vector<PassFullscreen> BloomPasses(RenderShaders& shaders, const ExtractedCamera& camera);

} // namespace GYO::Engine::Render
