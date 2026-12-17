#pragma once

// Render targets a source World's cameras draw into (docs/architecture/target/v2/render-pipeline-declaration.zh-Hant.md,
// section 13; render.zh-Hant.md section 3). Bevy's camera names an Image of the main world as its RenderTarget::Image
// (bevy_camera/src/camera.rs:896) and camera_system reads the size from Assets<Image> (bevy_render/src/camera.rs:292);
// the render world makes the GPU texture keyed by the image's id. Here the same split, in the two Worlds:
//
// - RenderTargets (the source World's Resource, registered by world_render): the one owner of every camera target id
//   but the main one (Camera::kMainTarget). It hands out the id an author puts in a camera's CameraTarget, from 1,
//   never twice (as RenderTextures' ids, RD-3), and keeps each live target's description. world_render copies each
//   target's size into camera's CameraTargetSizes (CM-5).
// - TargetTextures (the render World's Resource, registered by camera_render): the render target of RenderTextures
//   made for each source target, kept in step by SyncTargetTextures in the extract; a camera's passes go to it.
//
// - CameraPictures (the render World's Resource, registered by camera_render): the targets the render World makes for
//   the cameras that draw on a picture of their own (render-pipeline declaration section 16, D declaration 2.3), kept
//   in step by SyncCameraPictures in the extract.
//
// A render World that draws without a source (a single World writing RenderCommands itself) makes its targets with
// RenderTextures::CreateTarget and needs neither.

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

// A source target: its size fixed, or another camera target's (the main target, or a source target made before it),
// and how a draw that samples it reads. Rgba8Unorm, as every render target for now (TextureFormat).
struct SourceTargetDesc final {
    std::variant<TargetSize, Camera::CameraTarget> size = Camera::kMainTarget;
    TextureFilter filter = TextureFilter::Linear;

    friend bool operator==(const SourceTargetDesc&, const SourceTargetDesc&) = default;
};

class RenderTargets final {
public:
    // The author's data for the render World to draw, not decided state (as the drawables, Drawables.hpp): the camera's
    // CameraTarget is hashed as the camera's setting, the table that gives it is not.
    static constexpr bool kInSummary = false;
    RenderTargets();

    // A new target with this description; its id is what a camera's CameraTarget names. A fixed size of zero width or
    // height, or following an id that is neither the main target nor a live target, is a Programmer Error.
    Camera::CameraTarget Create(SourceTargetDesc desc);
    // Lets the target go; cameras must not name it any more. A target that is not live is a Programmer Error.
    void Release(Camera::CameraTarget target);

    // The live target's description, or nullptr (also for the main target).
    [[nodiscard]] const SourceTargetDesc* Find(Camera::CameraTarget target) const noexcept;
    // The live targets, by id.
    [[nodiscard]] std::span<const std::pair<std::uint32_t, SourceTargetDesc>> Live() const noexcept { return live_; }
    // Which table this is: a new RenderTargets (a new source World) gets a new one; a copy (carried over, O-7) keeps it.
    // The render World drops what it made for another table, so a replaced World's ids, given again from 1, never
    // name the old targets.
    [[nodiscard]] std::uint64_t Table() const noexcept { return table_; }

private:
    std::uint64_t table_;
    std::uint32_t next_ = 1;
    std::vector<std::pair<std::uint32_t, SourceTargetDesc>> live_;
};

// The size camera's CameraTargetSizes should hold for a target: a fixed size with scale factor 1 (Bevy's
// ImageRenderTarget::scale_factor default), or the followed target's size and scale factor in sizes; nullopt when
// that one has no size (the window's is not known yet).
[[nodiscard]] std::optional<Camera::TargetSize> TargetSizeOf(const SourceTargetDesc& desc, const Camera::CameraTargetSizes& sizes);

// The render World's targets made for the source's.
struct TargetTextures final {
    static constexpr bool kInSummary = false;
    struct Entry {
        // The source's id (CameraTarget::id) and the render target made for it.
        std::uint32_t source = 0;
        TextureId texture{};
    };
    // The source table they were made for (RenderTargets::Table); 0 before the first.
    std::uint64_t table = 0;
    // By source id.
    std::vector<Entry> entries;

    // The texture made for the source's target, or nullptr (also for the main target).
    [[nodiscard]] const TextureId* Find(Camera::CameraTarget source) const noexcept;
};

// Brings mapped in step with the source's targets (null: the source has none). Another table than the last (a replaced
// source World) lets go of every target made for the old one: its ids, given again from 1, are other targets. A target
// seen for the first time gets a new render target of textures (one that follows a source target follows the render
// target made for it); a mapped target the source no longer has is let go, and so is one following a target the source
// let go.
void SyncTargetTextures(const RenderTargets* source, RenderTextures& textures, TargetTextures& mapped);

// A 3D camera drawing this frame on a picture of its own, and what that picture needs (PictureNeedOf).
struct CameraPictureNeed final {
    std::uint64_t camera = 0;
    // The pass target its own target maps to (nullopt: the main target).
    std::optional<TextureId> output;
    // Linear light past 1 (Rgba16Float), else bytes (Rgba8Unorm, as the target).
    bool hdr = false;
    // Its Msaa's samples (1: Off).
    std::uint32_t samples = 1;

    friend bool operator==(const CameraPictureNeed&, const CameraPictureNeed&) = default;
};

// Whether a camera of these samples has its pictures and depth multisampled (Msaa above Off): SDL_GPU samples no
// multisampled texture (render-pipeline D declaration 0.3), so the passes reading them (SSAO, TAA, motion, MotionBlur,
// DepthOfField) are not drawn on it, each counted (MeshRenderStatus). Bevy asks for Msaa::Off (TAA), leaves SSAO out with
// an error, binds the multisampled textures (MotionBlur, DepthOfField).
[[nodiscard]] constexpr bool IsMultisampled(const std::uint32_t samples) noexcept { return samples > 1; }

// What a 3D camera with these settings draws on (render-pipeline D declaration 2.3 point 2): a picture of its own when
// it has Hdr, Msaa above Off (samples above 1) or a post-processing pass that reads the picture (postProcessed: Fxaa,
// TemporalAntiAliasing, D declaration 3.3 point 1, or DepthOfField, G declaration 1.2 point 2); nullopt: it draws on its
// target.
[[nodiscard]] std::optional<CameraPictureNeed> PictureNeedOf(std::uint64_t camera, const std::optional<TextureId>& output, bool hdr,
                                                             std::uint32_t samples, bool postProcessed);

// A camera's pictures and the targets that go with them (CameraPictures makes them from its CameraPictureNeed). Two
// pictures of one format and size (Bevy's main_texture_a and main_texture_b, bevy_render/src/view/mod.rs:1453-1483):
// its scene ends on colour; a post-processing pass reads the current one and writes the other, which then becomes the
// current one (TakePostProcessWrite, Compose.hpp; Bevy's post_process_write, :1043-1065).
struct CameraPicture final {
    // What its phases up to Transparent end on (resolved into, with Msaa): Rgba16Float with Hdr, else Rgba8Unorm.
    TextureId colour{};
    // With Msaa: the multisampled picture of colour's format its phases up to Transparent draw on, resolved into colour.
    std::optional<TextureId> multisampled;
    // The second picture, of colour's format, made the first time a post-processing pass takes one (TakePostProcessWrite)
    // and let go after a frame in which none took it; nullopt: none yet.
    std::optional<TextureId> second;

    friend bool operator==(const CameraPicture&, const CameraPicture&) = default;
};

// A camera's SSAO targets (C declaration 5.3 point 4; Prepass.hpp's PrepassTargets makes them): the depth chain (its
// viewport rounded up to kSsaoDepthGroupPixels on each side, kSsaoDepthLevels levels, R16Float, storage, read between
// its texels linearly), the noisy occlusion and the depth differences (the viewport's size; R16Float and Rgba8Unorm,
// storage, read by the nearest), and the occlusion its lit materials read (R16Float, storage, its target's size: written
// at its viewport's place). Each is written whole by its pass every frame before anything reads it (RP-3).
struct SsaoPictures final {
    TextureId depthChain{};
    TargetSize depthChainSize{};
    TextureId noisy{};
    TextureId depthDifferences{};
    TextureId occlusion{};

    friend bool operator==(const SsaoPictures&, const SsaoPictures&) = default;
};

// The render World's targets for those cameras (render-pipeline declaration 16, revision 16.8; D declaration 2.3), all
// following their camera target's size:
// - a picture per camera (Rgba16Float with Hdr, else Rgba8Unorm; read between its texels linearly): the camera's phases
//   up to PostProcess draw on it alone, so its output pass puts on the target what this camera drew and nothing of the
//   cameras before it (they keep what they drew under it, as a camera without a picture). Bevy shares one main texture
//   per target among its cameras (bevy_render/src/view/mod.rs:1385), whose UI is drawn into it; here the UI draws bytes
//   on the target (RP-4).
// - with Msaa: a multisampled picture of the same format, which its phases up to Transparent draw on and a PassResolve
//   then averages into the picture; never sampled.
// - a second picture of the same format, made when a post-processing pass first takes one (TakePostProcessWrite: its
//   tonemapping, its FXAA, its TAA, an author's pass) and kept while one takes it every frame.
// - a depth per camera target and samples with such a camera, or a camera with a prepass, on it (Depth), which every 3D
//   camera on that target with those samples tests and writes (Pass3D::depth), with a picture or not: one depth per target and samples, as Bevy's
//   ViewDepthTexture keyed by (target, msaa) (bevy_core_pipeline/src/core_3d/mod.rs:699-700), so a viewmodel camera
//   that keeps the depth (Camera3dDepth{false}) keeps the world camera's when the two take the same samples.
struct CameraPictures final {
    static constexpr bool kInSummary = false;
    struct Picture {
        CameraPictureNeed need;
        CameraPicture picture;
        // A post-processing pass took the second picture since the last SyncCameraPictures.
        bool secondTaken = false;
    };
    struct Depth {
        std::optional<TextureId> output;
        std::uint32_t samples = 1;
        TextureId depth{};
    };
    std::vector<Picture> pictures;
    std::vector<Depth> depths;

    // The camera's targets, or nullptr (it draws on no picture of its own this frame).
    [[nodiscard]] const Picture* Of(std::uint64_t camera) const noexcept;
    [[nodiscard]] Picture* Of(std::uint64_t camera) noexcept;
    [[nodiscard]] std::optional<TextureId> DepthOf(const std::optional<TextureId>& output, std::uint32_t samples) const noexcept;
};

// The description of the picture of a camera of need (its colour and its second picture; its multisampled one takes
// need.samples): following its target, Rgba16Float with Hdr, else Rgba8Unorm, read between its texels linearly. A pass
// that takes a target like the picture for a frame takes it of this description (a Bokeh depth of field's auxiliary
// target, DepthOfField.hpp).
[[nodiscard]] RenderTargetDesc PictureDescOf(const CameraPictureNeed& need) noexcept;

// The picture's second picture (CameraPicture::second), made on textures the first time, and marks it taken this frame.
TextureId TakeSecondPicture(CameraPictures::Picture& picture, RenderTextures& textures);

// A camera target and samples a 3D camera draws a prepass on (Prepass.hpp): it needs the depth of that target and
// samples, with a picture or not (Bevy's prepass writes the ViewDepthTexture, bevy_core_pipeline/src/prepass/node.rs).
struct CameraDepthNeed final {
    std::optional<TextureId> output;
    std::uint32_t samples = 1;

    friend bool operator==(const CameraDepthNeed&, const CameraDepthNeed&) = default;
};

// Keeps the targets of each of needs (made the first time, kept while the camera draws on the same target with the same
// need) and a depth for each camera target and samples they or depths draw with, and lets go of the others: a camera
// that does not draw this frame, or draws with another need, a target and samples no such camera draws with, has none.
// A kept picture's second picture is let go when no pass took it since the last call.
void SyncCameraPictures(std::span<const CameraPictureNeed> needs, RenderTextures& textures, CameraPictures& pictures,
                        std::span<const CameraDepthNeed> depths = {});

} // namespace GYO::Engine::Render
