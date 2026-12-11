#pragma once

// Textures, as data (docs/architecture/target/v2/render.zh-Hant.md, section 3; SDL declaration section 10.2, R2a:
// "CPU 像素的貼圖：建立與局部更新、id 誰配"; render-pipeline declaration section 13: render targets and formats). The
// data side gives the ids: RenderTextures hands out a TextureId when a texture is asked for and keeps the asks of
// this frame (make, update a region, let go, make a target) in order; a backend reads them, makes its own GPU
// objects and keys them by the id. Draws name a texture by its id (Draw2D::texture, Draw3D::texture). The users are
// Dear ImGui's font atlas (batch K), the glyph atlas (batch U), pictures and render targets.
//
// A render target is a texture a pass draws into (its id as the pass's target, Pass2D::target) and a later pass
// samples (its id as a draw's texture), as Bevy's Image made with Image::new_target_texture
// (bevy_image/src/image.rs:1279) is both a camera's RenderTarget::Image and a sprite's picture. Its pixels are what
// the passes drew: it has no CPU pixels and no updates.
//
// Pixels are in image's layout (ImageData, image.zh-Hant.md section 2): 4 bytes R, G, B, A per pixel, alpha straight,
// row 0 on top, rows with no padding; a compressed format's are its blocks of 4 x 4 pixels, 16 bytes each, a row of
// blocks after another; Rgba16Float's 8 bytes a pixel, four half floats. A texture of levels holds them one after
// another, level 0 (the largest) first, each level half the last (at least 1), as ImageData does (render-pipeline F
// declaration 1.3 point 7); a cube's level its six faces +X, -X, +Y, -Y, +Z, -Z one after another (C declaration 1.2
// point 5).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "engine/image/ImageData.hpp"

namespace GYO::Engine::Render {

// A texture's id. TextureId{} (0) is the white texture, always there, never made or let go: a draw with it shows its
// vertex colours alone.
struct TextureId final {
    std::uint32_t value = 0;

    friend bool operator==(const TextureId&, const TextureId&) = default;
};

// How a texture is sampled between its pixels.
enum class TextureFilter : std::uint8_t {
    Linear = 1,
    // The nearest pixel (pixel art; text drawn at its own size).
    Nearest,
};

// How a texture made from pixels stores and reads its texels (Bevy's TextureFormat, of which these are the ones in use).
enum class TextureFormat : std::uint8_t {
    // Sampled as stored: the 2D pass's pictures (it blends bytes, RP-4), data pictures (the normal map _N, _ORM).
    Rgba8Unorm = 1,
    // The same bytes, R, G and B sRGB-encoded: sampling decodes them to linear (the colour pictures _D, _E that 3D
    // lights in linear space; alpha as stored). Bevy's default for colour pictures (ImageLoaderSettings::is_srgb,
    // bevy_image/src/image_loader.rs:148,176).
    Rgba8UnormSrgb,
    // BC7 blocks (an image's ImageFormat::Bc7): R, G, B, A sampled as stored. The same blocks as Bc7RgbaUnormSrgb, which
    // decodes R, G and B: one picture sampled both ways is two textures, as for Rgba8.
    Bc7RgbaUnorm,
    Bc7RgbaUnormSrgb,
    // BC5 blocks (ImageFormat::Bc5): R and G as stored, B 0, A 1 (a normal map's x and y). Never decoded: it holds no
    // colours.
    Bc5RgUnorm,
    // R, G, B, A, a half float each (ImageFormat::Rgba16Float): linear light, values past 1 kept, sampled as stored (a
    // sky's and an environment's light, C declaration 4.3 point 2; Bevy's Rgba16Float cube maps).
    Rgba16Float,
};
// Whether the format stores blocks of 4 x 4 pixels.
[[nodiscard]] constexpr bool IsCompressed(const TextureFormat format) noexcept {
    return format == TextureFormat::Bc7RgbaUnorm || format == TextureFormat::Bc7RgbaUnormSrgb || format == TextureFormat::Bc5RgUnorm;
}
// The bytes of one picture of width by height pixels, as image lays one out (Image::LevelBytes): 4 a pixel, 8 a pixel of
// half floats, or 16 a block of 4 x 4 (an edge's part block whole; BC7's and BC5's blocks are the same size).
[[nodiscard]] constexpr std::size_t TextureLevelBytes(const TextureFormat format, const std::uint32_t width, const std::uint32_t height) noexcept {
    // The image format whose texels it stores, as they are.
    Image::ImageFormat stored = Image::ImageFormat::Rgba8;
    switch (format) {
    case TextureFormat::Rgba8Unorm:
    case TextureFormat::Rgba8UnormSrgb: stored = Image::ImageFormat::Rgba8; break;
    case TextureFormat::Bc7RgbaUnorm:
    case TextureFormat::Bc7RgbaUnormSrgb: stored = Image::ImageFormat::Bc7; break;
    case TextureFormat::Bc5RgUnorm: stored = Image::ImageFormat::Bc5; break;
    case TextureFormat::Rgba16Float: stored = Image::ImageFormat::Rgba16Float; break;
    }
    return Image::LevelBytes(stored, width, height);
}
// The size of level `level` of an extent: halved for each level, at least 1 (Image::LevelExtent).
[[nodiscard]] constexpr std::uint32_t TextureLevelExtent(const std::uint32_t extent, const std::uint32_t level) noexcept {
    return Image::LevelExtent(extent, level);
}
// The levels a texture of this size has at most: down to 1 x 1 (Image::FullMipCount).
[[nodiscard]] constexpr std::uint32_t TextureMaxLevels(const std::uint32_t width, const std::uint32_t height) noexcept {
    return Image::FullMipCount(width, height);
}

// How a render target stores what passes draw on it. Its own type: a target of pixels' formats, a texture of a
// target's, cannot be written down.
enum class RenderTargetFormat : std::uint8_t {
    // R, G, B, A, 8 bits each: what colour passes draw, sampled as stored (its bytes are blended as they are). There is
    // no sRGB target (render-pipeline declaration 16): the linear path encodes in its tonemapping pass's shader and
    // writes bytes on an 8-bit target, where the 2D passes and the UI blend bytes (RP-4).
    Rgba8Unorm = 1,
    // Depth, 0 near to 1 far (render-pipeline declaration section 14): drawn on by depth-only passes and 3D passes
    // (Pass3D::depth), sampled (as a texture whose first channel is the depth) between its pixels by the nearest one
    // whatever its filter (a driver need not filter depth; Bevy binds its depth textures with non-filtering samplers).
    // The backend picks the stored format, at least 16 bits (Bevy's is Depth32Float, CORE_3D_DEPTH_FORMAT,
    // bevy_core_pipeline/src/core_3d/mod.rs:5; SDL_GPU guarantees only D16 for both drawing and sampling,
    // SDL_gpu.h:703,747).
    Depth,
    // R, G, B, A, a 16-bit float each: linear light, values past 1 kept (a Hdr camera's picture, Drawables.hpp's Hdr;
    // Bevy's Rgba16Float main texture, bevy_render/src/camera.rs:799-801). Its colours are ColourSpace::Linear's; sampled
    // as stored, so as linear light.
    Rgba16Float,
    // R, G, B 10 bits each, A 2 bits, unsigned normalized: a camera's normal prepass (C declaration 5.3 point 2; Bevy's
    // NORMAL_PREPASS_FORMAT, bevy_core_pipeline/src/prepass/mod.rs:59). Data, not colour: sampled as stored.
    Rgb10a2Unorm,
    // One 16-bit float: data a compute pass writes and samples (SSAO's depth chain and its occlusion, C declaration 5.3
    // point 4; Bevy's R16Float, bevy_pbr/src/ssao/mod.rs:306-315,553-555). Sampled as stored.
    R16Float,
    // Two 16-bit floats: a camera's motion prepass (render-pipeline D declaration 3.3 point 8; Bevy's
    // MOTION_VECTOR_PREPASS_FORMAT, bevy_core_pipeline/src/prepass/mod.rs:60), each pixel's motion in uv units. Data:
    // sampled as stored.
    Rg16Float,
};

// What the colours on a target stand for (render-pipeline declaration 16.8): the one rule every pass on it follows, a
// clear, a 2D pass, a 3D pass alike. A colour given as Color8 (a clear, a vertex's or an instance's colour) is bytes as
// stored, sRGB-encoded for a colour picture; a texel is what its texture samples: bytes for Rgba8Unorm, linear light for
// Rgba8UnormSrgb (decoded by the sampler) and for a Rgba16Float target (SampledAsLinear).
enum class ColourSpace : std::uint8_t {
    // Bytes (Rgba8Unorm, the main target): colours are taken and blended as they are, texels as sampled (RP-4: as Dear
    // ImGui and SDL_Renderer blend; the unlit 3D pass the same).
    Encoded = 1,
    // Linear light (Rgba16Float): every colour is taken to the light it stands for before it is used and blended there,
    // as Bevy takes colours to linear for its main texture (bevy_render/src/view/mod.rs:1442-1450, LinearRgba): a
    // Color8 and a texel sampled as bytes are decoded (sRGB), a texel sampled as linear light is taken as it is (never
    // decoded twice).
    Linear,
};
// A data target (normals, a compute pass's values) holds values as they are: Linear, never encoded or decoded.
[[nodiscard]] constexpr ColourSpace ColourSpaceOf(const RenderTargetFormat format) noexcept {
    switch (format) {
    case RenderTargetFormat::Rgba8Unorm:
    case RenderTargetFormat::Depth: return ColourSpace::Encoded;
    case RenderTargetFormat::Rgba16Float:
    case RenderTargetFormat::Rgb10a2Unorm:
    case RenderTargetFormat::R16Float:
    case RenderTargetFormat::Rg16Float: return ColourSpace::Linear;
    }
    return ColourSpace::Encoded;
}
// Whether a texture's texels sample as linear light (else as bytes).
[[nodiscard]] constexpr bool SampledAsLinear(const TextureFormat format) noexcept {
    return format == TextureFormat::Rgba8UnormSrgb || format == TextureFormat::Bc7RgbaUnormSrgb || format == TextureFormat::Rgba16Float;
}

// How a texture made from pixels lays out its pictures (C declaration 1.2 point 5; Design Invariant RD-2).
enum class TextureShape : std::uint8_t {
    // One picture.
    Plane = 1,
    // Six square faces sampled by a direction (a sky, an environment's light; Bevy's TextureViewDimension::Cube).
    Cube,
};
// The pictures of each level: 1, or a cube's 6.
[[nodiscard]] constexpr std::uint32_t TextureFaces(const TextureShape shape) noexcept { return shape == TextureShape::Cube ? Image::kCubeFaces : 1; }
[[nodiscard]] constexpr bool SampledAsLinear(const RenderTargetFormat format) noexcept { return ColourSpaceOf(format) == ColourSpace::Linear; }

struct TextureDesc final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    TextureFilter filter = TextureFilter::Linear;
    // Rgba8Unorm by default: the bytes are sampled as stored, as every texture was before formats (the 2D pass and the
    // unlit 3D pass blend bytes). A picture one draw needs decoded and another as stored is two textures: SDL_GPU 3.4
    // makes each texture with one format and has no view of another format (render-pipeline declaration 13.1).
    TextureFormat format = TextureFormat::Rgba8Unorm;
    // Its levels, 1 to TextureMaxLevels: a Linear filter samples between the two nearest a pixel's footprint takes
    // (trilinear), Nearest the nearest one.
    std::uint32_t levels = 1;
    // A plane, or a cube (width and height the same).
    TextureShape shape = TextureShape::Plane;

    friend bool operator==(const TextureDesc&, const TextureDesc&) = default;
};
// The bytes of all of a texture's levels, each level all its faces.
[[nodiscard]] constexpr std::size_t TextureBytes(const TextureDesc& desc) noexcept {
    std::size_t bytes = 0;
    for (std::uint32_t level = 0; level < desc.levels; ++level) {
        bytes += TextureLevelBytes(desc.format, TextureLevelExtent(desc.width, level), TextureLevelExtent(desc.height, level)) *
                 TextureFaces(desc.shape);
    }
    return bytes;
}

// A target's size in pixels.
struct TargetSize final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const TargetSize&, const TargetSize&) = default;
};

// A target whose size is another target's: the main target (nullopt: the window, or the picture a backend captures) or
// a render target of the same RenderTextures. The backend makes it again whenever that size changes (an HDR camera's
// picture follows the camera's target, a post-processing step's input follows its output; Bevy's ViewTarget textures
// take the camera's physical target size, bevy_render/src/view/mod.rs:1416).
struct FollowTarget final {
    std::optional<TextureId> target;

    friend bool operator==(const FollowTarget&, const FollowTarget&) = default;
};

// How a render target's pictures are laid out (C declaration 1.2 point 2; Design Invariant RD-2).
enum class TargetShape : std::uint8_t {
    // One picture.
    Plane = 1,
    // Layers of the same size and format: a depth-only pass draws on one of them (PassDepth::layer), a shader samples
    // them as one array (the directional lights' cascades, Bevy's directional_shadow_textures, a Depth32Float 2D array,
    // bevy_pbr/src/render/light.rs:1524-1567).
    Array,
    // Cubes of six layers each (layer cube * 6 + face, the faces +X, -X, +Y, -Y, +Z, -Z): a depth-only pass draws on one
    // layer as an Array's, a shader samples them as an array of cubes by a direction (the point lights' shadows, C
    // declaration 3.3 point 3; Bevy's point_light_depth_texture, a Depth32Float cube array, light.rs:1476-1522).
    CubeArray,
};

// The layers a render target holds at most: what every GPU API SDL_GPU runs on gives a 2D array (Vulkan's
// maxImageArrayLayers is at least 256; Bevy takes the device's own limit, light.rs:1229-1234).
inline constexpr std::uint32_t kMaxTargetLayers = 256;

// A render target: a texture passes draw into and later draws sample.
struct RenderTargetDesc final {
    // Its size: fixed, or another target's.
    std::variant<TargetSize, FollowTarget> size = FollowTarget{};
    RenderTargetFormat format = RenderTargetFormat::Rgba8Unorm;
    // How a draw that samples a colour target reads between its pixels (a Depth target: always the nearest).
    TextureFilter filter = TextureFilter::Linear;
    // Plane: one picture (layers 1). Array: layers pictures, 1 to kMaxTargetLayers. CubeArray: layers a multiple of 6,
    // 6 to kMaxTargetLayers. Only a Depth target is an array or a cube array. Another number of layers is another
    // target (made anew, with no picture).
    TargetShape shape = TargetShape::Plane;
    std::uint32_t layers = 1;
    // The samples of each pixel: 1, 2, 4 or 8 (render-pipeline D declaration 2.3 point 3; SDL_GPUSampleCount). Above 1
    // (multisampled, a plane): passes draw on it and a PassResolve averages it into a target of one sample; nothing
    // samples it, a limit of today's backend rather than of the data (SDL_GPU makes such a texture with no sampler use,
    // SDL_gpu.c:1265-1271; wgpu samples one). A 3D pass's depth takes as many as its colour target. A device that takes
    // fewer draws it with the most it takes for every target format, so a colour target and its depth stay alike
    // (counted by the backend).
    std::uint32_t samples = 1;
    // Its levels, 1 to TextureMaxLevels of its size (C declaration 1.2 point 6; Design Invariant RD-2): each half the one
    // above it, as a texture's. A pass draws on level 0; a compute pass writes any level (ComputeOutput::level), and a
    // shader samples them all. More than one level is a plane of one sample, of a format other than Depth.
    std::uint32_t levels = 1;
    // A compute pass may write it (PassCompute::outputs; Bevy's TextureUsages::STORAGE_BINDING). Only a plane of one
    // sample of format Rgba8Unorm, Rgba16Float or R16Float is.
    bool storage = false;

    friend bool operator==(const RenderTargetDesc&, const RenderTargetDesc&) = default;
};

// A rectangle of a texture's pixels.
struct TextureRegion final {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const TextureRegion&, const TextureRegion&) = default;
};

struct TextureCreate final {
    TextureId id;
    TextureDesc desc;
    // Its levels one after another, level 0 first: TextureBytes(desc) bytes.
    std::vector<std::uint8_t> pixels;
};

struct TextureUpdate final {
    TextureId id;
    TextureRegion region;
    // region.width * region.height * 4 bytes, the region's rows only.
    std::vector<std::uint8_t> pixels;
};

struct TextureRelease final {
    TextureId id;
};

struct TextureTargetCreate final {
    TextureId id;
    RenderTargetDesc desc;
};

// A target's size from this frame on (after its TextureTargetCreate): the backend makes its texture at this size, or
// makes it again, with no picture (render-pipeline declaration 14.11).
struct TextureTargetSize final {
    TextureId id;
    TargetSize size;
};

using TextureOp = std::variant<TextureCreate, TextureUpdate, TextureRelease, TextureTargetCreate, TextureTargetSize>;

struct RenderCommands;

// The frame's receipt: a buffer the backend writes each frame and the data side reads and then clears, recording the
// render targets actually drawn on and the sizes actually applied this frame; one entry per target. render_world's
// Resource: the backend writes it in the Submit stage (the one thing it writes, SDL-5), render_world's Cleanup of the
// same frame reads it (RenderTextures::EndFrame) and then clears it (render-pipeline declaration 14.13). A frame the backend
// did not get done (no backend, a failed upload or submission) leaves no target drawn; a size it did not apply
// (refused) is not in it, and is asked for again the next frame.
class RenderFrameReceipt final {
public:
    static constexpr bool kInSummary = false;
    // A pass of this frame drew on the target (as colour or as depth) and the frame was handed to the GPU.
    void RecordDrawn(TextureId target);
    // The target's texture is now this size (made at it); a later size of the same frame replaces it.
    void RecordApplied(TextureId target, TargetSize size);
    [[nodiscard]] std::span<const TextureId> DrawnTargets() const noexcept { return drawn_; }
    [[nodiscard]] std::span<const TextureTargetSize> AppliedSizes() const noexcept { return applied_; }
    [[nodiscard]] bool Empty() const noexcept { return drawn_.empty() && applied_.empty(); }
    void Clear() noexcept;

private:
    std::vector<TextureId> drawn_;
    std::vector<TextureTargetSize> applied_;
};

// render_world's Resource. The asks of a frame stay until render_world clears them after the frame was drawn (its
// Cleanup stage); a backend reads them in order before it draws. Ids are never given twice.
class RenderTextures final {
public:
    static constexpr bool kInSummary = false;
    // A new texture with these pixels (all its levels). A zero width or height, levels not 1 to TextureMaxLevels, a cube
    // that is not square, or pixels of another size than TextureBytes, is a Programmer Error.
    TextureId Create(TextureDesc desc, std::vector<std::uint8_t> pixels);
    // Replaces a region of a plane of one level of Rgba8Unorm or Rgba8UnormSrgb (what is drawn into as it goes: Dear
    // ImGui's atlas, the glyph atlas). An id that is not live (never made, or let go), a texture of another format, of
    // levels or a cube, a region not inside the texture or of zero size, or pixels of another size, is a Programmer
    // Error.
    void Update(TextureId id, TextureRegion region, std::vector<std::uint8_t> pixels);
    // Lets the texture (or the target) go; draws and passes must not name it any more. An id that is not live is a
    // Programmer Error. A target that follows it keeps its last size (it has no size to follow).
    void Release(TextureId id);
    // A new render target: passes name it as their target, draws sample it by the id. Its size is decided here, on
    // the data side (render-pipeline declaration 14.11): fixed, the main target's (SetMainSize) or another target's,
    // each change asked of the backend as a TextureTargetSize. Its texture is kept from frame to frame (a pass with no
    // clear draws over it, as Bevy's LoadOp::Load); it has no picture when it is made and whenever its size changes,
    // until the backend draws on it (RenderFrameReceipt, EndFrame): the first pass that draws on it then starts from
    // transparent black (a Depth target: cleared to 1). A pass samples it only after a pass of the same frame drew on
    // it, or the frame retains it after a frame drew on it at its size (WasDrawn; RenderCommands.hpp, RP-3). A fixed
    // size of zero width or height, following an id that is not a live target, a plane of other than one layer, an
    // array of no layers, more than kMaxTargetLayers or a format other than Depth, a cube array of layers that are not
    // a multiple of 6 (or as an array's), samples other than 1, 2, 4 or 8, or a multisampled array, is a Programmer
    // Error.
    TextureId CreateTarget(RenderTargetDesc desc);
    // The main target's size this frame (the window's, as the source World's cameras computed with it; camera_render
    // sets it in the extract; a render World without cameras sets it itself): targets that follow it take it.
    // nullopt: not known (they keep the size they have).
    void SetMainSize(std::optional<TargetSize> size);
    // After a frame was drawn (render_world's Cleanup; the one way a frame ends): what the frame's passes drew on
    // (WasDrawn: the program's account, RP-3 and retaining go by it), what the backend got done (the receipt:
    // HasPicture, the sizes applied; render_world clears it after), then this frame's asks are gone and the next
    // frame's begin: a
    // target whose size was not applied is asked for again, whole (its making, then its size), each frame until it
    // is (render-pipeline declaration 14.13, 14.14).
    void EndFrame(const RenderCommands& commands, const RenderFrameReceipt& receipt);

    // The live target's size as decided here, or nullopt (not known yet: it follows a size not known; or not a live
    // target).
    [[nodiscard]] std::optional<TargetSize> SizeOf(TextureId id) const noexcept;
    // The main target's size as last set.
    [[nodiscard]] std::optional<TargetSize> MainSize() const noexcept { return main_; }
    // Whether a frame's passes drew on the live target at its size since it was made or its size last changed: what
    // the program did, whatever the GPU made of it. A frame may retain it (RP-3).
    [[nodiscard]] bool WasDrawn(TextureId id) const noexcept;
    // Whether the live target has a picture: the backend drew on it at its size, and said so in a receipt, since it
    // was made or its size last changed. A camera that does not update draws a target without one again.
    [[nodiscard]] bool HasPicture(TextureId id) const noexcept;
    // The same for a pass target: the main target (nullopt) keeps no picture from frame to frame.
    [[nodiscard]] bool HasPicture(const std::optional<TextureId>& target) const noexcept { return target && HasPicture(*target); }

    // The live texture's description, or nullptr (also for a target).
    [[nodiscard]] const TextureDesc* Find(TextureId id) const noexcept;
    // The live target's description, or nullptr (also for a texture made from pixels).
    [[nodiscard]] const RenderTargetDesc* FindTarget(TextureId id) const noexcept;
    // Textures and targets.
    [[nodiscard]] std::size_t LiveCount() const noexcept { return live_.size(); }
    // This frame's asks, in the order they were made.
    [[nodiscard]] std::span<const TextureOp> Pending() const noexcept { return pending_; }
private:
    // EndFrame's steps, in this order: the receipt before the asks are cleared (a size applied is not asked for again).
    void Apply(const RenderFrameReceipt& receipt);
    void ClearPending();

    // Each target's size as decided here, the size the backend last applied (none since a new size was asked: the
    // backend lets the old texture go first, as Bevy's prepare_assets drops the old asset), whether this frame's asks
    // hold its size, whether its last ask went unanswered (asked for again whole), whether a frame drew on it, and its
    // picture; in id order.
    struct TargetState {
        std::uint32_t id = 0;
        std::optional<TargetSize> size{};
        std::optional<TargetSize> applied{};
        bool asked = false;
        bool unanswered = false;
        bool drawn = false;
        bool picture = false;
    };
    // Gives every target the size its description says now (in id order: a followed target before its follower); a
    // change loses the picture. A size the backend has not applied is asked for, once a frame.
    void ResolveSizes();

    std::uint32_t next_ = 1;
    // One table for both: one id space, one counter (RD-3).
    std::vector<std::pair<std::uint32_t, std::variant<TextureDesc, RenderTargetDesc>>> live_;
    std::vector<TargetState> targets_;
    std::optional<TargetSize> main_;
    std::vector<TextureOp> pending_;
};

} // namespace GYO::Engine::Render
