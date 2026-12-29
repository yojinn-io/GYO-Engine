#pragma once

// The 2D pipeline as data and functions (docs/architecture/target/v2/render.zh-Hant.md, section 7; SDL declaration
// section 6.4, R2b): what the render World extracts from the source World each frame and how it becomes Pass2Ds. The
// Systems that call these are camera_render's and sprite_render's; everything here runs without a World, so a test
// compares the passes directly.
//
// Each extracted thing is data for this frame only, rebuilt by every extract (SDL declaration section 6.1 point 8,
// judged kind by kind in render.zh-Hant.md section 7.3): cameras (Bevy syncs a render entity per camera; here a camera
// keeps no state of its own in the render World), sprites and shapes (Bevy's ExtractedSprites is rebuilt each frame
// too, bevy_sprite_render/src/render/mod.rs:353). What stays from frame to frame is keyed by the picture, not by the
// entity: the GPU texture of an image (RenderImages).

#include <cstdint>
#include <map>
#include <optional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/DepthOfField.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/CameraHistory.hpp"
#include "engine/world_asset/AssetView.hpp"

namespace GYO::Engine::Render {

// A camera's Skybox as extracted (C declaration 4.3 point 3): its cube's texture, its brightness (before the exposure)
// and the cube's direction of a world direction (the inverse of its rotation, as ViewEnvironment's).
struct CameraSkybox final {
    TextureId cube;
    float brightness = 0.0F;
    Math::Quaternion cubeFromWorld{};
};

// One camera of the source World as this frame's extract saw it.
struct ExtractedCamera final {
    // The source entity (Kernel's EntityId).
    std::uint64_t entity = 0;
    std::int32_t order = 0;
    // The pass target its CameraTarget maps to (nullopt: the main target).
    std::optional<TextureId> target;
    // A 3D camera with Hdr, Msaa above Off, Fxaa or a post-processing pass reading its picture (postProcessed): its pictures (CameraPictures,
    // RenderTargets.hpp), on which its phases up to PostProcess draw (PhaseTarget, Compose.hpp); its output pass then
    // puts the current one on target (ComposePasses). nullopt: it draws on target.
    std::optional<CameraPicture> picture;
    // Which of its pictures is the current one this frame: colour until a post-processing pass takes a write
    // (TakePostProcessWrite), then the one each such pass wrote last.
    bool secondCurrent = false;
    // A 3D camera with Hdr: its pictures are linear light, which its output pass encodes (else its pictures are bytes).
    bool hdr = false;
    // A 3D camera with Fxaa: a FXAA pass in its PostProcess phase (after its tonemapping, when it has Hdr).
    std::optional<Fxaa> fxaa;
    // The depth its 3D passes test and write (Pass3D::depth): the one of its target and samples when a camera with a
    // picture draws there with those samples (CameraPictures); nullopt: the target's own.
    std::optional<TextureId> depth;
    // The curve of its tonemapping pass, and of its lit materials on a target of bytes (its Tonemapping, or the default).
    Tonemapping::Method tonemapping = Tonemapping{}.method;
    // What its lit materials multiply their light by (its Exposure's Scale, or the default's).
    float exposure = Exposure{}.Scale();
    // Its DistanceFog as its lit materials take it (ViewFogOf; Off without one).
    ViewFog fog;
    // Its ColorGrading as its tonemapping takes it (ViewColorGradingOf; grading nothing without one).
    ViewColorGrading grading;
    // A 3D camera with Hdr and Bloom: its Bloom (nullopt: none, or no Hdr), and the targets of its mip chain
    // (BloomTargets, Bloom.hpp; mip 0 first), which ComposePasses' bloom passes draw on.
    std::optional<Bloom> bloom;
    std::vector<TextureId> bloomMips;
    // A 3D camera with DepthOfField drawing it this frame (DepthOfField.hpp; none on a camera with Msaa above Off
    // or a slanted nearClipPlane): its passes' values. depthOfFieldSkipped: one with DepthOfField that does not draw it (DepthOfFieldSkipped), for
    // mesh_render's count (MeshRenderStatus::DepthOfFieldSkipped).
    std::optional<ViewDepthOfField> depthOfField;
    bool depthOfFieldSkipped = false;
    // A post-processing pass reads and rewrites its picture this frame (TAA, MotionBlur, DepthOfField: set by their own
    // extract Systems, before ExtractCameraSettings, whose picture need follows it; Fxaa that System's own).
    bool postProcessed = false;
    // A 3D camera with DepthPrepass, NormalPrepass or ScreenSpaceAmbientOcclusion (Prepass.hpp): it draws a prepass into
    // depth, and with a normal prepass into normals (its normal target, PrepassTargets).
    bool prepass = false;
    std::optional<TextureId> normals;
    // A 3D camera with motion this frame (TemporalAntiAliasing, MotionBlur or MotionVectorPrepass, and Msaa Off;
    // CameraHistory.hpp): its history (its view of the frame before), and the motion target its prepass writes
    // (PrepassTargets).
    std::optional<CameraHistory> history;
    std::optional<TextureId> motion;
    // A 3D camera with TemporalAntiAliasing drawing it this frame (Taa.hpp; none on a camera with Msaa above Off): its
    // histories, its jitter and its jittered view (CameraTaa).
    std::optional<CameraTaa> taa;
    // A 3D camera with TemporalAntiAliasing that does not draw it this frame (Msaa above Off: IsMultisampled,
    // RenderTargets.hpp), for mesh_render's count (MeshRenderStatus::TaaSkipped).
    bool taaSkipped = false;
    // A 3D camera with MotionBlur and Msaa Off (MotionBlur.hpp: its pass decides whether it draws this frame);
    // motionBlurSkipped: one with Msaa above Off, for mesh_render's count (MeshRenderStatus::MotionBlurSkipped).
    std::optional<MotionBlur> motionBlur;
    bool motionBlurSkipped = false;
    // Its ScreenSpaceAmbientOcclusion (nullopt: none), and the targets SSAO draws on this frame (nullopt: not drawn, a
    // multisampled camera's: SsaoSkipped).
    std::optional<ScreenSpaceAmbientOcclusion> ssao;
    std::optional<SsaoPictures> ssaoPictures;
    // A 3D camera's Skybox and EnvironmentMapLight with their cubes' textures (Environment.hpp); nullopt: none, or a cube
    // not loaded yet or refused (RenderImages).
    std::optional<CameraSkybox> skybox;
    std::optional<ViewEnvironment> environment;
    // The copy of its prepass depth its prepass makes for the materials to sample (PrepassPictures::depthCopy; nullopt:
    // none, a multisampled camera's or one without a prepass).
    std::optional<TextureId> depthCopy;
    Camera::ComputedCamera computed;
    // The camera's view (CameraView): world to clip space and view space, the one value the pipelines take.
    Camera::CameraView view;
    // A Camera2d draws the 2D items; a Camera3d the 3D ones (batch r2b-3d).
    bool is2d = false;
    bool is3d = false;
    // The colour its first pass clears the target to; none: it draws over what is there.
    std::optional<Color8> clear;
    // A 3D camera: its pass starts with a cleared depth (Camera3dDepth).
    bool clearDepth = true;
    std::uint32_t layers = 1;
    // The camera's CulledEntities (ascending EntityId; empty when it has none): Queue3d leaves out their items.
    std::vector<std::uint64_t> culled;
    // The source's render targets with no picture this camera can sample (camera_render): none of the cameras before it
    // that clear draws on it this frame and it is not retained, or the camera draws on it itself. The pipelines leave
    // out what samples one (SamplesUndrawn): sampling it is a Programmer Error (RP-3), and a camera waiting for its
    // first picture is not.
    std::vector<TextureId> undrawnTargets;
};

// render's Resource in the render World (camera_render): the active, valid cameras of this frame, by order, then by
// source entity (Bevy sorts by order and target, bevy_render/src/camera.rs:836; the entity makes ties certain).
struct ExtractedCameras final {
    static constexpr bool kInSummary = false;
    std::vector<ExtractedCamera> cameras;
    // The source's render targets no camera clears this frame, drawn on in an earlier one: ComposePasses retains them
    // (RenderCommands::retained; render-pipeline declaration 14.11).
    std::vector<TextureId> retained;
};

// One 2D thing to draw this frame (a sprite or a shape), in triangles of its own vertices in local units.
struct Extracted2dItem final {
    std::uint64_t entity = 0;
    // The entity's GlobalTransform.
    Math::Matrix4 world{};
    std::uint32_t layers = 1;
    TextureId texture{};
    BlendMode blend = BlendMode::Alpha;
    std::vector<Vertex2D> vertices;
    // A triangle list into vertices.
    std::vector<std::uint32_t> indices;
};

// render's Resource in the render World (sprite_render): this frame's 2D items, in source entity order (sprites
// first, then shapes; the order a pass draws them in is decided by z, Queue2d).
struct Extracted2dItems final {
    static constexpr bool kInSummary = false;
    std::vector<Extracted2dItem> items;
};

// The key of an image's texture: an asset (its id, life and revision: an asset requested again or reloaded is a new
// picture, render-pipeline declaration 20, RD-6) or an image the author
// holds (its address, the image kept alive by RenderImages while it has a texture), with the filter and the format it
// is sampled with (a material's texture, MaterialTexture::format; Rgba8Unorm for the 2D pipelines): one picture sampled
// both as stored and decoded is two textures (SDL_GPU 3.4 has no view of another format, render-pipeline declaration
// 13.1); and the shape it is sampled as (a Skybox's and an EnvironmentMapLight's pictures are cubes, C declaration 4.3
// point 2).
struct ImageKey final {
    std::string asset;
    std::uint64_t life = 0;
    std::uint64_t revision = 0;
    const Image::ImageData* held = nullptr;
    TextureFilter filter = TextureFilter::Linear;
    TextureFormat format = TextureFormat::Rgba8Unorm;
    TextureShape shape = TextureShape::Plane;

    friend auto operator<=>(const ImageKey&, const ImageKey&) = default;
};

// A picture as this frame shows it: its key, its pixels (null: an asset not loaded yet, or no source asset view), and
// for an image the author holds, the holder that keeps it alive. No picture: an empty key, null data. A camera's picture
// has no pixels here: null data (TextureOf gives its texture).
struct ResolvedImage final {
    ImageKey key;
    const Image::ImageData* data = nullptr;
    std::shared_ptr<const Image::ImageData> holder;
};
// view: the source World's AssetView (read through ExtractRes), or null when the source has none.
[[nodiscard]] ResolvedImage ResolveImage(const ImageRef& image, TextureFilter filter, const WorldAsset::AssetView* view);

// The format of the texture of an image stored as `image` and sampled as `sampled` asks (decoded to linear light when
// SampledAsLinear(sampled), else as stored): the image's own blocks or pixels, as they are (render-pipeline F
// declaration 1.3 point 7); half floats are linear light either way. nullopt: a BC5 picture decoded (it holds a normal
// map's data, not colours).
[[nodiscard]] std::optional<TextureFormat> TextureFormatOf(Image::ImageFormat image, TextureFormat sampled) noexcept;

// An image as a cube's faces (C declaration 4.3 point 2): a cube image as it is; a plane of one level whose height is six
// times its width, the six faces stacked top to bottom in the cube's order (+X, -X, +Y, -Y, +Z, -Z: an LDR sky drawn as
// one PNG, Bevy's reinterpret_stacked_2d_as_array(6), bevy_image/src/image.rs:1442-1470), as six faces of its width
// (the same bytes). nullopt: neither (Bevy skips such a skybox, bevy_core_pipeline/src/skybox/mod.rs:261-281).
struct CubeFaces final {
    std::uint32_t size = 0;
    std::uint32_t levels = 1;
};
[[nodiscard]] std::optional<CubeFaces> CubeOf(const Image::ImageData& image) noexcept;

// render's Resource in the render World (sprite_render): the textures made from images, made the first time a
// drawable shows the image (Bevy's RenderAssets<GpuImage>, made in prepare_assets, bevy_render/src/render_asset.rs:393).
// An asset's texture stays while the render World lives; an image the author holds is let go after a frame in which no
// drawable showed it.
class RenderImages final {
public:
    static constexpr bool kInSummary = false;
    // The texture of image for this frame, made from its pixels (all its levels, in its format; TextureFormatOf) when
    // there is none (asked on textures); the white texture for no picture. Null image data (an asset not loaded, a null
    // pointer): nullopt, the drawable is skipped. A picture that cannot be sampled as the key asks (TextureFormatOf, or
    // its shape: CubeOf for a cube, a plane image for a plane): nullopt, counted once (Refused) until the picture
    // changes. The size of the picture in pixels in size (a cube's face; 1 x 1 for none).
    std::optional<TextureId> Use(const ImageKey& key, const Image::ImageData* data, std::shared_ptr<const Image::ImageData> holder,
                                 RenderTextures& textures, Math::Vec2& size);
    // Refuses the picture of this key for why, as Use does one it cannot sample: counted once.
    void Refuse(const ImageKey& key, std::string why);
    // After a frame's extract: lets go of the textures of held images no drawable showed this frame.
    void EndFrame(RenderTextures& textures);
    [[nodiscard]] std::size_t Count() const noexcept { return entries_.size(); }
    // The pictures refused (a data error: the drawables that show one are skipped), and the last one's why.
    [[nodiscard]] std::size_t Refused() const noexcept { return refused_; }
    [[nodiscard]] const std::string& LastRefusal() const noexcept { return lastRefusal_; }

private:
    struct Entry {
        // None: the picture was refused.
        std::optional<TextureId> texture;
        Math::Vec2 size;
        std::shared_ptr<const Image::ImageData> holder;
        bool used = false;
    };
    std::map<ImageKey, Entry> entries_;
    std::size_t refused_ = 0;
    std::string lastRefusal_;
};

// The texture a drawable's picture is sampled from this frame, by this filter and format, and its size in pixels: an
// image's through images (ResolveImage, RenderImages::Use), a camera's picture the render target made for it (its own
// filter and format, SourceTargetDesc). nullopt: not ready yet, refused, or no live target; the drawable is skipped.
[[nodiscard]] std::optional<TextureId> TextureOf(const ImageRef& image, TextureFilter filter, TextureFormat format, const WorldAsset::AssetView* view,
                                                 RenderImages& images, RenderTextures& textures, const TargetTextures& targets, Math::Vec2& size);

// Whether one of these textures is a render target with no picture camera can sample (ExtractedCamera::undrawnTargets).
[[nodiscard]] bool SamplesUndrawn(const ExtractedCamera& camera, std::span<const TextureId> textures) noexcept;

// The rectangle a sprite is drawn on, in its entity's local units (its GlobalTransform places it): its size is
// customSize, else the size of rect, else pictureSize; anchor puts the entity's position in it. SpriteGeometry draws
// this one; sprite_picking hits it.
[[nodiscard]] Math::Rect SpriteBounds(const Sprite& sprite, Math::Vec2 pictureSize) noexcept;

// The vertices and indices of a sprite of this size (world units), uv over region (0..1 of the picture), as two
// triangles over SpriteBounds.
void SpriteGeometry(const Sprite& sprite, Math::Vec2 pictureSize, std::vector<Vertex2D>& vertices, std::vector<std::uint32_t>& indices);

// A shape's triangles as a list: a list as it is (a trailing partial triangle dropped), a strip unrolled (each
// triangle keeps the strip's facing order: odd triangles swap their first two corners, as GPUs do); no indices: the
// vertices in order.
[[nodiscard]] std::vector<std::uint32_t> TriangleListOf(const Shape2d& shape);

// The 2D pass one camera draws: its viewport and the items whose layers it draws, back to front by the
// z of their position (smaller z first, as Bevy's Transparent2d sort key, bevy_sprite_render/src/render/mod.rs:504;
// ties by source entity), each vertex taken through the item's world matrix and the camera's clip-from-world matrix
// to pixels of the viewport. An item whose position lies before the near or past the far plane is not drawn, nor one of
// a camera's picture this camera cannot sample (SamplesUndrawn).
// Consecutive items with the same texture and blend become one draw (Bevy batches such sprites). The pass clears
// nothing: the camera's clear is composed before it (Compose.hpp). nullopt: the camera is not valid (no target size)
// or not a 2D camera.
[[nodiscard]] std::optional<Pass2D> Queue2d(const ExtractedCamera& camera, std::span<const Extracted2dItem> items);

} // namespace GYO::Engine::Render
