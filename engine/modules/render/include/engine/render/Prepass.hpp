#pragma once

// A 3D camera's prepass and its screen-space ambient occlusion (C declaration section 5; Design Invariant RD-28), as
// Bevy's bevy_core_pipeline/src/prepass and bevy_pbr/src/ssao have them (at 6a911653f; line numbers below are of those
// directories). A camera with DepthPrepass, NormalPrepass or ScreenSpaceAmbientOcclusion (Drawables.hpp) draws, in its
// Prepass phase, a depth-only pass of its opaque, depth-writing draws (PrepassOf) into its target's depth (CameraPictures'
// depth of its target and samples), and with a normal prepass its normals too; with SSAO, three compute passes after it
// (SsaoPasses) write the occlusion its 3D pass's lit materials read (ViewLighting::ambientOcclusion). Its 3D pass keeps
// the depth (Pass3D::clearDepth false; LESS_OR_EQUAL, as Bevy's main pass loads the prepass's depth and tests
// GreaterEqual on reverse-Z, bevy_pbr/src/render/mesh.rs:3580,3784-3785). mesh_render puts them in (Queue3dPasses);
// camera_render keeps the targets (PrepassTargets) in the extract.
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

// A 3D camera drawing with a prepass this frame, and what its targets are.
struct PrepassNeed final {
    std::uint64_t camera = 0;
    // The pass target its own target maps to (nullopt: the main target), and its samples.
    std::optional<TextureId> output;
    std::uint32_t samples = 1;
    // With a normal prepass: its normal target (Rgb10a2Unorm, of output's size and samples).
    bool normals = false;
    // With TemporalAntiAliasing drawn: its motion target (Rg16Float, of output's size, one sample).
    bool motion = false;
    // With SSAO drawn: its viewport's size (the SSAO targets'); nullopt: none.
    std::optional<TargetSize> ssaoViewport;
    // Of one sample: the copy of its depth a material samples (E declaration E.6.2 point 4; Depth, of output's size).
    // A multisampled camera has none (its depth's samples cannot be copied to one texel each).
    bool depthCopy = false;

    friend bool operator==(const PrepassNeed&, const PrepassNeed&) = default;
};

// The need of a 3D camera with these components (depthPrepass, normalPrepass: their markers; ssao: a
// ScreenSpaceAmbientOcclusion; taa: TemporalAntiAliasing drawn, TaaSkipped not), drawing on output with samples over a
// viewport of this size: SSAO brings both prepasses (Bevy's require(DepthPrepass, NormalPrepass), ssao/mod.rs:113), a
// normal prepass the depth one, and TAA the depth one and its motion (Bevy's require(DepthPrepass, MotionVectorPrepass),
// bevy_anti_alias/src/taa/mod.rs:114); SSAO is drawn on a camera of one sample and a viewport of some size alone (a
// multisampled camera's is not: SsaoSkipped), and so is the copy of its depth a material samples (depthCopy). nullopt:
// no prepass.
[[nodiscard]] std::optional<PrepassNeed> PrepassNeedOf(std::uint64_t camera, const std::optional<TextureId>& output, std::uint32_t samples,
                                                       bool depthPrepass, bool normalPrepass, bool ssao, TargetSize viewport, bool taa = false);

// Whether a camera with TemporalAntiAliasing (taa) on these samples does not draw it (Msaa above Off: Bevy asks for
// Msaa::Off, bevy_anti_alias/src/taa/mod.rs:102,153-154; here counted, MeshRenderStatus::TaaSkipped).
[[nodiscard]] constexpr bool TaaSkipped(const bool taa, const std::uint32_t samples) noexcept { return taa && samples > 1; }

// Whether a camera with SSAO (ssao) on these samples does not draw it (Msaa above Off: Bevy leaves it out with an
// error, ssao/mod.rs:510-516; here counted, MeshRenderStatus::SsaoSkipped).
[[nodiscard]] constexpr bool SsaoSkipped(const bool ssao, const std::uint32_t samples) noexcept { return ssao && samples > 1; }

// A camera's prepass targets besides its depth: its normals, its motion, its SSAO targets (RenderTargets.hpp's
// SsaoPictures) and the copy of its depth (PassDepth::depthCopy, ViewLighting::prepassDepth).
struct PrepassPictures final {
    std::optional<TextureId> normals;
    std::optional<TextureId> motion;
    std::optional<SsaoPictures> ssao;
    std::optional<TextureId> depthCopy;

    friend bool operator==(const PrepassPictures&, const PrepassPictures&) = default;
};

// The render World's prepass targets (camera_render registers it and keeps it in step in the extract), keyed by camera.
struct PrepassTargets final {
    static constexpr bool kInSummary = false;
    struct Entry {
        PrepassNeed need;
        PrepassPictures pictures;
    };
    std::vector<Entry> entries;

    // The camera's targets, or nullptr (no prepass drawing this frame).
    [[nodiscard]] const Entry* Of(std::uint64_t camera) const noexcept;
};

// Keeps the targets of each of needs (made the first time, kept while the camera draws with the same need) and lets go
// of the others (a camera with another need has its targets made anew: a target's size and samples are fixed when it is
// made).
void SyncPrepassTargets(std::span<const PrepassNeed> needs, RenderTextures& textures, PrepassTargets& targets);

// The size of the depth chain of a viewport: each side rounded up to whole groups of the depth pass
// (ShaderAbi::kSsaoDepthGroupPixels), so its kSsaoDepthLevels levels are whole.
[[nodiscard]] TargetSize SsaoDepthChainSize(TargetSize viewport) noexcept;

// The depth-only pass of the prepass of camera, whose 3D pass is pass (Queue3d's, before Pass3D::depth is kept): pass's
// view and geometry, its opaque, depth-testing, depth-writing draws in its order (the same culling and instances as
// the 3D pass: Bevy's prepass draws the opaque and alpha-masked phases, prepass/node.rs:188-251), each with its material
// for the material's vertex stage, into pass's depth (camera.depth; cleared as the 3D pass would clear it) and the
// camera's normals (camera.normals). A TAA camera's (camera.taa and camera.motion) also writes its motion (PassDepth::motion,
// render-pipeline D declaration 3.3 point 8) by its unjittered views (camera.view's this frame, CameraTaa's the frame
// before) and previous, the frame before's instances and vertices Queue3d gave beside pass. nullopt: the camera has no
// prepass or no depth of its own.
[[nodiscard]] std::optional<PassDepth> PrepassOf(const ExtractedCamera& camera, const Pass3D& pass, PreviousGeometry previous = {});

// A camera's three SSAO passes (camera.ssao and camera.ssaoPictures, its depth and normals): the depth chain from its
// depth, the noisy occlusion and depth differences from the chain and its normals, the occlusion from those (Bevy's
// ssao_preprocess_depth, ssao and ssao_spatial_denoise, ssao/mod.rs:221-276). shaders: the render World's
// (ShaderAbi.hpp's kSsao*). None for a camera without them all.
[[nodiscard]] std::vector<PassCompute> SsaoPasses(RenderShaders& shaders, const ExtractedCamera& camera);

} // namespace GYO::Engine::Render
