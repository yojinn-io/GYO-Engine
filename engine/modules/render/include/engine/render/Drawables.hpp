#pragma once

// What an author puts in the source World to be drawn (docs/architecture/target/v2/render.zh-Hant.md, section 7; SDL
// declaration section 6.4, R2b). world_render registers these in the source World; the render World reads them
// through Extract (camera_render, sprite_render) and turns them into RenderCommands. After Bevy: Sprite
// (bevy_sprite/src/sprite.rs:17), ClearColorConfig and ClearColor (bevy_camera/src/clear_color.rs:13, :52), RenderLayers
// (bevy_camera's visibility). Shape2d is the 2D shape whose vertices the author gives every frame (a ribbon: a
// triangle strip from a chain of particles; SDL declaration section 6.4, "(1)").
//
// Coordinates are world units of the entity's GlobalTransform, y up (as Bevy 2D and the camera Module); a larger z is
// drawn in front (the 2D camera's default, the user's choice (b), X1). Texture coordinate (0, 0) is a picture's
// top-left corner, as image's ImageData has it.
//
// None of these is decided state: the hashes write nothing (as GlobalTransform's).

#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "engine/asset/AssetRef.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/Handle.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderData.hpp"
#include "engine/render/TonemappingMethods.h"

namespace GYO::Engine::Render {

// The picture a drawable shows: none (the white texture: the vertex colours alone), an image asset (drawn once it is
// loaded; until then the drawable is skipped, as Bevy skips a sprite whose image is not ready), an image the author
// holds (a glyph atlas the game rasterizes into; a new ImageData is a new picture, the old one is let go when no
// drawable shows it any more), an image another asset refers to (a material file's texture: the store keeps it
// while the referring asset lives; render-pipeline declaration 18.3 point 7), or what the cameras of a render target
// draw (RenderTargets; a mirror, a monitor, a scope, a map: Bevy names the same Image as a camera's RenderTarget and a
// material's texture).
//
// A camera's picture is bytes, sampled by its target's filter (SourceTargetDesc::filter, not the drawable's). A camera
// shows it when a camera before it (by order) that clears drew the target this frame, or no camera clears the target this
// frame and an earlier frame drew it (TargetUpdate; of a camera that draws over what is there, a camera before it shows
// the frame before). Else, on the target itself, and when the id names no live target (the main target among them), what
// shows it is not drawn on that camera this frame (ExtractedCamera::undrawnTargets).
// A plane picture where a cube is needed (Skybox, EnvironmentMapLight), or bytes where a material asks its texture
// decoded (MaterialTexture::format; StandardMaterial's colours), is refused and counted, and not drawn.
using ImageRef = std::variant<std::monostate, Asset::Handle<Image::ImageData>, std::shared_ptr<const Image::ImageData>,
                              Asset::AssetRef<Image::ImageData>, Camera::CameraTarget>;

// Which cameras draw an entity: a camera draws it when their masks share a bit. No RenderLayers: layer 0 (mask 1),
// as Bevy's default. 32 layers (Bevy's is unbounded); a HUD is a second camera on another layer.
struct RenderLayers final {
    static constexpr bool kInSummary = false;
    std::uint32_t mask = 1;
};

// A picture on a rectangle (Bevy's Sprite). Its size in world units is customSize, else the size of rect, else the
// picture's size in pixels (1 x 1 for no picture); anchor (-0.5 to 0.5 on each axis, 0 the centre, as Bevy's Anchor)
// is the point at the entity's position.
struct Sprite final {
    static constexpr bool kInSummary = false;
    ImageRef image;
    // Multiplies the picture's colours (straight alpha).
    Color8 color{255, 255, 255, 255};
    bool flipX = false;
    bool flipY = false;
    std::optional<Math::Vec2> customSize;
    // A region of the picture in its pixels (origin top-left); none: the whole picture.
    std::optional<Math::Rect> rect;
    Math::Vec2 anchor{0.0F, 0.0F};
    BlendMode blend = BlendMode::Alpha;
    TextureFilter filter = TextureFilter::Linear;
};

enum class Topology : std::uint8_t {
    // Every three indices are a triangle.
    TriangleList = 1,
    // Every index after the first two makes a triangle with the two before it (a ribbon).
    TriangleStrip,
};

// A 2D shape the author gives vertex by vertex, as often as it changes (every frame for a moving ribbon). Positions
// are in the entity's local units (GlobalTransform places them); uv picks the picture (white: none). No indices: the
// vertices in their order.
struct Shape2d final {
    static constexpr bool kInSummary = false;
    std::vector<Vertex2D> vertices;
    std::vector<std::uint32_t> indices;
    Topology topology = Topology::TriangleList;
    ImageRef image;
    BlendMode blend = BlendMode::Alpha;
    TextureFilter filter = TextureFilter::Linear;
};

// What a camera clears its target to before it draws (Bevy's ClearColorConfig on Camera). No component: Default.
struct ClearColorConfig final {
    static constexpr bool kInSummary = false;
    enum class Mode : std::uint8_t {
        // The source World's ClearColor.
        Default = 1,
        // color.
        Custom,
        // Nothing: the camera draws over what earlier cameras drew (a HUD camera).
        None,
    };
    Mode mode = Mode::Default;
    Color8 color{0, 0, 0, 255};
};

// When a camera on a render target draws (render-pipeline declaration 14.11; after Godot's SubViewport
// render_target_update_mode, scene/main/viewport.h:917-921, which is the viewport's: here it is the camera's and the
// decision is the target's). No component: Always. A Disabled camera waits while its target has a picture; a target
// no camera clears this frame (each waiting, inactive, not valid, drawing over what is there, or gone) and that has a
// picture is retained (RenderCommands::retained: its last picture stands for this frame's); if any camera draws it, its waiting cameras
// draw too. A target with no picture (made, or its size changed, and not drawn on since) is drawn by its cameras. A
// camera on the main target always draws (the window's picture is not kept from frame to frame).
struct TargetUpdate final {
    static constexpr bool kInSummary = false;
    enum class Mode : std::uint8_t {
        // Every frame (Godot's UPDATE_ALWAYS).
        Always = 1,
        // In the frame it is seen, then Disabled (Godot's UPDATE_ONCE): world_render sets Disabled at the start of the
        // next frame.
        Once,
        // Not again until its target has no picture (Godot's UPDATE_DISABLED, which this one leaves on a resize).
        Disabled,
    };
    Mode mode = Mode::Always;
};

// On a Camera3d: the camera draws its phases up to PostProcess on a picture of its own, linear light past 1 kept
// (a Rgba16Float render target of the render World's), which its tonemapping pass, after its PostProcess phase, puts
// through a curve, encodes to sRGB bytes and puts on its target (Bevy's Hdr, bevy_camera/src/components.rs:91; opt-in).
// Not looked at on a camera that is not a Camera3d: the 2D passes blend bytes (RP-4). Render-pipeline declaration 16.
struct Hdr final {
    static constexpr bool kInSummary = false;
};

// How a Hdr camera's tonemapping pass maps its picture's light into 0 to 1 before it encodes it (Bevy's Tonemapping,
// bevy_render/src/view/mod.rs:291; the curves of bevy_core_pipeline/src/tonemapping.wesl that need no lookup table). No
// component: the default method. The values are TonemappingMethods.h's (the shader's too).
struct Tonemapping final {
    static constexpr bool kInSummary = false;
    enum class Method : std::uint8_t {
        // No curve: the light clamped to 0 to 1 (Bevy's None, the pass bypassed).
        None = GYO_TONEMAP_NONE,
        // c / (1 + c) per channel (tonemapping.wesl:230).
        Reinhard = GYO_TONEMAP_REINHARD,
        // Reinhard on the Rec. 709 luminance, the colour scaled to it (tonemapping.wesl:245); black stays black.
        ReinhardLuminance = GYO_TONEMAP_REINHARD_LUMINANCE,
        // The ACES fit of Stephen Hill (Godot's ACES; tonemapping.wesl:106-140).
        AcesFitted = GYO_TONEMAP_ACES_FITTED,
        // Tomasz Stachowiak's SomewhatBoringDisplayTransform (tonemapping.wesl:39-80).
        SomewhatBoringDisplayTransform = GYO_TONEMAP_SOMEWHAT_BORING_DISPLAY_TRANSFORM,
        // Khronos PBR Neutral (tonemapping.wesl:258-301).
        KhronosPbrNeutral = GYO_TONEMAP_KHRONOS_PBR_NEUTRAL,
        // No curve, the camera's ColorGrading still applied (Bevy's Linear, tonemapping.wesl:403-404); None grades
        // nothing.
        Linear = GYO_TONEMAP_LINEAR,
    };
    // A curve that compresses the highlights by default (render-pipeline declaration 19.3 point 11, the user's choice
    // of 2026-11-30): with lights in Bevy's units at Bevy's default exposure, a white surface facing the default sun is
    // about 3.2, and no curve would clip it white. Bevy's default is TonyMcMapface (bevy_render/src/view/mod.rs:332),
    // which needs a lookup table (RC-A4-1); SomewhatBoringDisplayTransform is its author's curve that needs none. A
    // camera without Hdr tonemaps only lit materials, in their shader (the unlit ones are not tonemapped, U1).
    Method method = Method::SomewhatBoringDisplayTransform;
};

// On a Camera3d: how much of the light reaching it the camera takes, in EV100 (Bevy's Exposure,
// bevy_camera/src/camera.rs:236; render-pipeline declaration 19.3 point 2). It multiplies the light lit materials
// compute (direct and ambient; the emissive light as StandardMaterial's emissiveExposureWeight says), not the unlit
// materials' colours nor the tonemapping pass. No component: the default. A larger ev100 is a darker picture: +1 halves
// it.
struct Exposure final {
    static constexpr bool kInSummary = false;
    // Bevy's EV100_BLENDER (camera.rs:267): calibrated to Blender's default exposure.
    float ev100 = 9.7F;

    // exp2(-ev100) / 1.2 (camera.rs:278-280; Filament's physically based camera).
    [[nodiscard]] float Scale() const noexcept;
};

// On a Camera3d: how many samples each pixel of its scene takes (Bevy's Msaa, bevy_render/src/view/mod.rs:241-262;
// the values are the counts). The camera then draws its phases up to Transparent on a multisampled picture of its own
// and resolves it into its picture before PostProcess (render-pipeline D declaration 2.3). No component: Off (as
// Godot's msaa_3d, servers/rendering/rendering_server.cpp:3767; Bevy's cameras carry Sample4 unless told otherwise).
// Not looked at on a camera that is not a Camera3d: the 2D passes blend bytes (RP-4).
struct Msaa final {
    static constexpr bool kInSummary = false;
    enum class Samples : std::uint8_t {
        Off = 1,
        Sample2 = 2,
        Sample4 = 4,
        Sample8 = 8,
    };
    // Bevy's default.
    Samples samples = Samples::Sample4;
};

// On a Camera3d: fast approximate anti-aliasing over its picture after PostProcess (Bevy's Fxaa,
// bevy_anti_alias/src/fxaa/mod.rs:58-82; NVIDIA's FXAA 3.11 by Timothy Lottes), on its sRGB bytes: after a Hdr
// camera's tonemapping. Present is on (Bevy's enabled is not kept). Not looked at on a camera that is not a Camera3d.
struct Fxaa final {
    static constexpr bool kInSummary = false;
    // How much local contrast an edge needs (Bevy's Sensitivity, mod.rs:31-46).
    enum class Sensitivity : std::uint8_t {
        Low = 1,
        Medium,
        High,
        Ultra,
        Extreme,
    };
    // The contrast, relative to the brightest of the five pixels around one, below which it is not an edge (Bevy's
    // edge_threshold).
    Sensitivity edgeThreshold = Sensitivity::High;
    // The contrast below which a dark pixel is not an edge whatever the relative one says (edge_threshold_min).
    Sensitivity edgeThresholdMin = Sensitivity::High;
};

// On a Camera3d: a depth prepass (Bevy's DepthPrepass, bevy_core_pipeline/src/prepass/mod.rs:62-65; C declaration 5.3
// point 3): before its 3D pass, a depth-only pass in its Prepass phase draws its opaque, depth-writing meshes into its
// target's depth, which the 3D pass then keeps (Pass3D::clearDepth false) and later passes may sample. Not looked at on
// a camera that is not a Camera3d.
struct DepthPrepass final {
    static constexpr bool kInSummary = false;
};

// On a Camera3d: a motion vector prepass (Bevy's MotionVectorPrepass, bevy_core_pipeline/src/prepass/mod.rs; render-pipeline
// G declaration 2.3 point 1): its depth prepass also writes each pixel's motion since the frame before (Rg16Float, uv
// units, this frame's place less the frame before's) to a picture of its own, its view of the frame before kept from
// frame to frame. TemporalAntiAliasing and MotionBlur bring it; an author's own temporal effect asks for it alone. Not
// written on a camera with Msaa above Off (its motion target is single-sampled; not counted: no Engine effect is left
// out, and the author's effect finds the camera without its motion target). On the frame its camera's history starts
// again (CameraHistory::reset) its motion is not to be trusted: the meshes' frames before are kept only while the World
// has a camera with motion, so one back after none reads a stale one (TAA and MotionBlur do not read it then).
struct MotionVectorPrepass final {
    static constexpr bool kInSummary = false;
};

// On a Camera3d: a normal prepass (Bevy's NormalPrepass, prepass/mod.rs:67-71): the depth prepass also writes each
// pixel's world-space normal, n * 0.5 + 0.5, to a picture of its own (Rgb10a2Unorm). The geometry's normal, not a normal
// map's (RC-C4-2). A camera with it has a depth prepass too.
struct NormalPrepass final {
    static constexpr bool kInSummary = false;
};

// On a Camera3d: screen-space ambient occlusion (Bevy's ScreenSpaceAmbientOcclusion, bevy_pbr/src/ssao/mod.rs:111-175;
// its algorithm, Visibility Bitmask AO on XeGTAO, C declaration 5.3 point 4): from its prepass's depth and normals, how
// much of the indirect light reaches each pixel, which its lit materials take on their ambient light and environment
// alone (direct light is not occluded, as in Bevy and Godot's default). A camera with it has both prepasses (Bevy's
// require(DepthPrepass, NormalPrepass)). Not drawn on a camera with Msaa above Off (counted: Bevy asks for Msaa::Off).
struct ScreenSpaceAmbientOcclusion final {
    static constexpr bool kInSummary = false;
    // How many directions it looks in around each pixel and how many samples on each side of one (Bevy's
    // ScreenSpaceAmbientOcclusionQualityLevel, :160-184): Low (1, 2), Medium (2, 2), High (3, 3), Ultra (9, 3), Custom
    // its own (customSlices, customSamplesPerSliceSide).
    enum class QualityLevel : std::uint8_t {
        Low = 1,
        Medium,
        High,
        Ultra,
        Custom,
    };
    QualityLevel qualityLevel = QualityLevel::High;
    // Custom's counts (not looked at for the others); each at least 1.
    std::uint32_t customSlices = 2;
    std::uint32_t customSamplesPerSliceSide = 2;
    // How far it samples, in view-space units (greater than 0).
    float radius = 0.5F * 1.457F;
    // How thick a thing is taken to be: a ray that passes behind it by more than this is not occluded.
    float constantObjectThickness = 0.25F;
};

// The (slices, samples per slice side) of its quality level (Bevy's sample_counts, ssao/mod.rs:172-184).
struct SsaoSampleCounts final {
    std::uint32_t slices = 0;
    std::uint32_t samplesPerSliceSide = 0;

    friend bool operator==(const SsaoSampleCounts&, const SsaoSampleCounts&) = default;
};
[[nodiscard]] constexpr SsaoSampleCounts SampleCountsOf(const ScreenSpaceAmbientOcclusion& ssao) noexcept {
    switch (ssao.qualityLevel) {
    case ScreenSpaceAmbientOcclusion::QualityLevel::Low: return {1, 2};
    case ScreenSpaceAmbientOcclusion::QualityLevel::Medium: return {2, 2};
    case ScreenSpaceAmbientOcclusion::QualityLevel::High: return {3, 3};
    case ScreenSpaceAmbientOcclusion::QualityLevel::Ultra: return {9, 3};
    case ScreenSpaceAmbientOcclusion::QualityLevel::Custom: break;
    }
    return {ssao.customSlices, ssao.customSamplesPerSliceSide};
}

// The luminance a Skybox and an EnvironmentMapLight take by default, cd/m^2: about 1 at the camera's default exposure
// (Bevy's examples' 1000; Bevy's own default 0 draws and lights nothing).
inline constexpr float kDefaultEnvironmentLuminance = 1000.0F;

// On a Camera3d: a sky behind everything (Bevy's Skybox, bevy_light/src/probe.rs:242-271; C declaration 4.3; Design
// Invariant RD-30): a cube picture drawn where nothing opaque stands, before what blends, seen in the camera's direction
// of each pixel. It lights nothing (an EnvironmentMapLight does). A picture that is not a cube (CubeOf: a cube image, or
// a PNG of six faces stacked) is not drawn (counted by RenderImages).
struct Skybox final {
    static constexpr bool kInSummary = false;
    // The cube; none: nothing drawn.
    ImageRef image;
    // cd/m^2, times the camera's exposure.
    float brightness = kDefaultEnvironmentLuminance;
    // Turns the sky (Bevy's rotation): a direction d of the world shows what the picture has at Inverse(rotation) d.
    Math::Quaternion rotation{};
};

// On a Camera3d: the light of a far environment from every direction (Bevy's EnvironmentMapLight,
// bevy_light/src/probe.rs:116-148; C declaration 4.3 point 4; Design Invariant RD-30): two cubes filtered beforehand
// from one sky (ibl_bake, or the KTX2 Khronos's glTF-IBL-Sampler writes), the diffuse (Lambert) and the specular (GGX, a
// level for each roughness, the smoothest first). Its lit materials add their light to the ambient light's (it does
// not replace it, probe.rs:52-54). Both cubes, or no light from it.
struct EnvironmentMapLight final {
    static constexpr bool kInSummary = false;
    ImageRef diffuseMap;
    ImageRef specularMap;
    // cd/m^2, times the camera's exposure with the rest of the light.
    float intensity = kDefaultEnvironmentLuminance;
    // Turns the environment as Skybox's rotation turns the sky.
    Math::Quaternion rotation{};
};

// On a Camera3d with Hdr: the bright parts of its picture spread into a glow around them before its tonemapping (Bevy's
// Bloom, bevy_post_process/src/bloom/settings.rs; the values and defaults of its NATURAL, :132-144, 185-189). The
// picture's viewport is made smaller step by step into a chain of pictures, at most maxMipDimension tall at its first,
// which are made larger again and added back, each step as Bevy's (render-pipeline D declaration 1.3 point 2). Not looked
// at on a camera without Hdr (Bevy's require(Hdr)) nor on one that is not a Camera3d.
struct Bloom final {
    static constexpr bool kInSummary = false;
    // How the glow is put back over the picture (Bevy's BloomCompositeMode, settings.rs:218-221).
    enum class CompositeMode : std::uint8_t {
        // Blended in: the picture takes less of itself where it takes more glow (src·c + dst·(1 − c)).
        EnergyConserving = 1,
        // Added: the picture as it was plus the glow (src·c + dst).
        Additive,
    };
    // Which light the first step lets through (Bevy's BloomPrefilter, settings.rs:201-214): light below threshold is
    // left out, softened over thresholdSoftness (0: a hard cut, 1: the whole range). threshold 0: all of it.
    struct Prefilter final {
        float threshold = 0.0F;
        float thresholdSoftness = 0.0F;
    };
    // How strong the glow is at its sharpest, before the boost.
    float intensity = 0.15F;
    // How much more of the wide (low-frequency) glow there is, and how fast the boost falls off to the narrow parts.
    float lowFrequencyBoost = 0.7F;
    float lowFrequencyBoostCurvature = 0.95F;
    // How much of the narrow (high-frequency) glow is kept (1: all of it).
    float highPassFrequency = 1.0F;
    Prefilter prefilter{};
    CompositeMode compositeMode = CompositeMode::EnergyConserving;
    // The first picture of the chain's height at most (and the chain's length: log2 of it, less one, at least one).
    std::uint32_t maxMipDimension = 512;
    // The glow's stretch on each axis (1, 1: round).
    Math::Vec2 scale{1.0F, 1.0F};
};

// On a Camera3d: depth of field, the focus of a lens (Bevy's DepthOfField, bevy_post_process/src/dof/mod.rs:78-145; its
// defaults, :330-342; render-pipeline G declaration 1.2): each pixel of its picture is blurred by its circle of
// confusion, from its distance against focalDistance, in its PostProcess phase after the bloom and before the
// tonemapping. The camera draws on a picture of its own for it (its depth read there). Not drawn on a camera with Msaa
// above Off (counted: SDL samples no multisampled depth), nor on one whose nearClipPlane is not across its view direction
// (counted: a depth is then no distance by itself). Not looked at on a camera that is not a Camera3d.
struct DepthOfField final {
    static constexpr bool kInSummary = false;
    // How the blur looks (Bevy's DepthOfFieldMode, :150-167).
    enum class Mode : std::uint8_t {
        // A hexagonal bokeh: three one-sided box blurs in two passes (Barré-Brisebois, "Hexagonal Bokeh Blur Revisited").
        Bokeh = 1,
        // A separable Gaussian blur in two passes (Bevy's default).
        Gaussian,
    };
    Mode mode = Mode::Gaussian;
    // The distance in front of the camera, in world units, of what is in focus (an orthographic camera's too).
    float focalDistance = 10.0F;
    // The image sensor's height in world units (Bevy's PhysicalCameraParameters default, Super 35: 18.66 mm): the focal
    // length is the one it and the projection's field of view give.
    float sensorHeight = 0.01866F;
    // The aperture in f-stops: the smaller, the stronger the blur out of focus.
    float apertureFStops = 1.0F;
    // The largest circle of confusion's diameter, in pixels (not physical: it bounds the passes' samples).
    float maxCircleOfConfusionDiameter = 64.0F;
    // No pixel is taken to be farther than this from the camera (the background's blur; infinity: none).
    float maxDepth = std::numeric_limits<float>::infinity();
};

// On a Camera3d: fog that grows with the distance from the camera (Bevy's DistanceFog, bevy_pbr/src/fog.rs:56-75; its
// defaults, :469-479). The lit StandardMaterials (and their unlit flag) with fogEnabled mix it in after their light,
// before the curve (render-pipeline D declaration 1.3 point 3); B1's UnlitMaterial and a Mesh3d without a material do
// not (Q-D1-1 A). The background (the clear colour) is not fogged: as in Bevy, the author clears to the fog's colour.
struct DistanceFog final {
    static constexpr bool kInSummary = false;
    // Distances from start to end, the fog's alpha 0 to 1 (Bevy's FogFalloff::Linear).
    struct Linear final {
        float start = 0.0F;
        float end = 100.0F;
    };
    // 1 − 1 / e^(distance × density) (FogFalloff::Exponential).
    struct Exponential final {
        float density = 0.0F;
    };
    // 1 − 1 / e^((distance × density)²) (FogFalloff::ExponentialSquared).
    struct ExponentialSquared final {
        float density = 0.0F;
    };
    // Each channel of the light taken away (extinction) and the fog's colour added (inscattering) at its own rate
    // (FogFalloff::Atmospheric, fog.rs:240-284).
    struct Atmospheric final {
        Math::Vec3 extinction{};
        Math::Vec3 inscattering{};
    };
    // Its colour, sRGB bytes, alpha its strength (decoded to linear light when extracted).
    Color8 color{255, 255, 255, 255};
    // The colour added looking towards a directional light (alpha its strength; 0: none), as bytes.
    Color8 directionalLightColor{0, 0, 0, 0};
    // How narrow that colour is around the light's direction.
    float directionalLightExponent = 8.0F;
    std::variant<Linear, Exponential, ExponentialSquared, Atmospheric> falloff = Linear{};
};

// On a Camera3d: colour grading in its tonemapping, before and after the curve (Bevy's ColorGrading,
// bevy_render/src/view/mod.rs:498-669, its defaults grade nothing). In the tonemapping pass of a Hdr camera, and in the
// shader of a lit material on a camera without Hdr (as its curve); a curve of None grades nothing (Bevy's None runs no
// tonemapping). render's ViewColorGradingOf (Lights.hpp) makes what the shaders take.
struct ColorGrading final {
    static constexpr bool kInSummary = false;
    // What applies to every pixel (Bevy's ColorGradingGlobal).
    struct Global final {
        // Stops: the light times 2^exposure.
        float exposure = 0.0F;
        // The white balance's shift of the white point: temperature along x (warmer below 0), tint along y.
        float temperature = 0.0F;
        float tint = 0.0F;
        // The hue rotation in radians.
        float hue = 0.0F;
        // The saturation after the curve (1: as it is, 0: grey).
        float postSaturation = 1.0F;
        // Where the midtones are, by a pixel's mean of its channels: below the start shadows, past the end highlights,
        // a margin of 0.1 blended either side.
        Math::Vec2 midtonesRange{0.2F, 0.7F};
    };
    // What applies to the shadows, the midtones or the highlights (Bevy's ColorGradingSection; the ASC CDL with
    // saturation and contrast first): ((c × gain + lift) ^ (1 / gamma)).
    struct Section final {
        float saturation = 1.0F;
        float contrast = 1.0F;
        float gamma = 1.0F;
        float gain = 1.0F;
        float lift = 0.0F;

        friend bool operator==(const Section&, const Section&) = default;
    };
    Global global{};
    Section shadows{};
    Section midtones{};
    Section highlights{};
};

// The source World's default clear colour (Bevy's ClearColor; opaque black here, where Bevy's is a dark grey: the
// letterbox bars of a fixed-resolution game are black).
struct ClearColor final {
    static constexpr bool kInSummary = false;
    Color8 color{0, 0, 0, 255};
};

// A model the author hands to the render World (Bevy's RenderAssetUsages::RENDER_WORLD with Mesh::take_gpu_data:
// bevy_asset/src/render_asset.rs:32, bevy_render/src/render_asset.rs:348-358, bevy_mesh/src/mesh.rs:2722). Once the
// render World has made the GPU mesh of every mesh without a skin, it takes their vertices and indices: the model
// that stays has its nodes (where its meshes are placed), its skinned meshes whole (skinned on the CPU every frame)
// and the other meshes empty. As in Bevy, what was taken cannot be drawn again: a GPU mesh let go (no Mesh3d drew the
// model in a frame) is not made again. The author keeps only this object; Model() shows what is left.
class HandedModel final {
public:
    explicit HandedModel(std::shared_ptr<const Model::ModelData> model) : model_(std::move(model)) {}

    // The model now: whole until its vertices are taken, then what stays.
    [[nodiscard]] std::shared_ptr<const Model::ModelData> Model() const {
        const std::lock_guard lock(mutex_);
        return model_;
    }
    [[nodiscard]] bool Taken() const {
        const std::lock_guard lock(mutex_);
        return taken_;
    }
    // mesh_render's, once the GPU meshes are made: the model without the vertices and indices of its meshes that have
    // no skin. The whole model goes when nothing else holds it.
    void TakeVertices();

private:
    mutable std::mutex mutex_;
    std::shared_ptr<const Model::ModelData> model_;
    bool taken_ = false;
};

// The model a Mesh3d draws: a model asset (drawn once it is loaded), a model the author holds (geometry the game
// makes at run time, such as a map's region; as ImageRef's held image: a new ModelData is a new model, the old one's
// GPU meshes are let go when no Mesh3d draws it any more), or one the author hands to the render World (HandedModel:
// its vertices are then only on the GPU). Bevy adds such a mesh to Assets<Mesh> (Assets::add); gyo2's asset has no
// run-time add, so the held forms follow ImageRef instead.
using ModelRef = std::variant<Asset::Handle<Model::ModelData>, std::shared_ptr<const Model::ModelData>, std::shared_ptr<HandedModel>>;

// One mesh of a model (an asset or a held one, ModelRef), drawn by 3D cameras (Bevy's Mesh3d, bevy_mesh; render
// batch r2b-3d). A mesh without a skin sits at its node (its rest pose, or the entity's SkinPose when it has one); a
// skinned mesh's vertices are placed by its skin and the entity's SkinPose (model.zh-Hant.md section 2.1), on the CPU
// (render.zh-Hant.md section 8.4). The entity's GlobalTransform places the model.
//
// Its material (render-pipeline declaration 17.3 point 5; as Godot's surface material and material_override): the
// entity's MeshMaterial3d when it has one; else the built-in unlit material of its own image, filter, blend, depth and
// cull (UnlitMaterial: color times image; none: white). With a MeshMaterial3d those six are not used (the image is not
// loaded); model, mesh and color are used either way. The model's own material is data the author reads
// (model.zh-Hant.md: Material).
struct Mesh3d final {
    static constexpr bool kInSummary = false;
    ModelRef model;
    // An index of ModelData::meshes; past the end: nothing is drawn.
    std::uint32_t mesh = 0;
    // The instance's colour (Instance3D::color), whatever the material: the built-in unlit one multiplies its picture
    // by it; another material's shader takes it as it chooses (Mesh3DVarying::color).
    Color8 color{255, 255, 255, 255};
    // Used when the entity has no MeshMaterial3d, as are blend, depthTest, depthWrite, cull and filter.
    ImageRef image;
    BlendMode blend = BlendMode::Opaque;
    // false: drawn over whatever is nearer (an overlay in the world).
    bool depthTest = true;
    // None: written when opaque, not when blended (Bevy's AlphaMode::Blend writes no depth, so crossing translucent
    // meshes do not hide each other).
    std::optional<bool> depthWrite;
    CullMode cull = CullMode::None;
    TextureFilter filter = TextureFilter::Linear;
};

// A variant of a built-in material's shaders: its key and the name a backend carries it under (RenderShaders.hpp).
struct NamedShaderVariant final {
    ShaderVariantKey key;
    std::string name;

    friend bool operator==(const NamedShaderVariant&, const NamedShaderVariant&) = default;
};

// A built-in material's shaders by name (E declaration E.3.3 point 3): a table of variants, as a game shader's
// (ShaderData), each a shader of its own (shaders are compiled offline; Bevy specializes at run time with shader defs,
// bevy_pbr/src/render/mesh.rs:3100-3147). A material with no fragment variant for a target's colour space draws nothing
// on such a target (the backend counts it); one with no vertex variant draws with the Engine's (mesh3d.vert).
struct MaterialShader final {
    std::vector<NamedShaderVariant> variants;

    friend bool operator==(const MaterialShader&, const MaterialShader&) = default;
};

// The fragment shaders drawn on a target of bytes (encoded) and on a target of linear light (a Hdr camera's picture;
// ColourSpace), by name; an empty name: none of that kind. A built-in one brings its dithered variant for a draw that
// crossfades (ShaderVariantKey::dither, ShaderAbi::DitheredFragmentOf); another has none, and such a draw takes it plain
// (ResolveVariant).
[[nodiscard]] MaterialShader MaterialShaderOf(std::string_view encoded, std::string_view linear);

// A material's shader (Bevy's ShaderRef, bevy_shader/src/shader.rs:357): a built-in one by its names, or a game's
// shader (ShaderData, render-pipeline declaration 18) — an asset (drawn once it is loaded), one another asset refers
// to (a material file's), or one the author holds; the variant a pass wants is drawn (ResolveVariant).
using ShaderRef = std::variant<MaterialShader, Asset::Handle<ShaderData>, Asset::AssetRef<ShaderData>, std::shared_ptr<const ShaderData>>;

// One of a material's parameters by its name (render-pipeline declaration 18.3 point 6): its values, as many as its
// type in the shader has elements (a float4: 4; a float4x4: 16, row by row as the cbuffer lays it out), written as the
// type's elements are (float, or 32-bit integers).
struct NamedParameter final {
    std::string name;
    std::vector<double> values;

    friend bool operator==(const NamedParameter&, const NamedParameter&) = default;
};

// A material's parameters: the fragment uniform's bytes as they are (float4 lanes, a multiple of 16 bytes; empty: the
// shader declares none), or values by name, laid out as the game shader's reflection says when the material is drawn
// (Godot's ShaderMaterial parameters, servers/rendering/renderer_rd/storage_rd/material_storage.cpp:747-825).
using MaterialParameters = std::variant<std::vector<std::uint8_t>, std::vector<NamedParameter>>;

// A texture of a material: a picture (as a drawable's: none is the white texture) and how it is sampled: between its
// pixels (filter) and its texels (format: Rgba8Unorm as stored; Rgba8UnormSrgb decoded to linear light, a colour
// picture a lit material reads). One picture used with two formats is two textures (RenderImages).
struct MaterialTexture final {
    ImageRef image;
    TextureFilter filter = TextureFilter::Linear;
    TextureFormat format = TextureFormat::Rgba8Unorm;
};

// A material for meshes (render-pipeline declaration 17, Design Invariant RD-16; the data layer of Godot's
// ShaderMaterial, servers/rendering/rendering_server.h:183-188): its shaders, their parameters and textures, and how it
// goes on the target. The fragment stage takes the 3D pass's Mesh3DVarying (uv and the instance's colour), the
// textures at sampler slots 0, 1, ... in this order and the parameters at fragment uniform slot 0; its linear variant
// takes the Engine's LinearColourUniform at the slot after them; a vertex stage of its own takes Mesh3DVertex and gives
// the whole Mesh3DVarying (ShaderAbi.hpp). A built-in material is a function that makes one (UnlitMaterial; Godot's
// BaseMaterial3D makes its shader and parameters the same way).
struct Material3d final {
    ShaderRef shader;
    // A vertex stage given apart (Bevy's Material::vertex_shader, bevy_pbr/src/material.rs:151): its shader's vertex
    // variants stand for shader's own (it has at least one: a material whose vertexShader has none is refused). None: the
    // vertex variants of shader, and the Engine's when it has none.
    std::optional<ShaderRef> vertexShader;
    MaterialParameters parameters;
    std::vector<MaterialTexture> textures;
    BlendMode blend = BlendMode::Opaque;
    // false: drawn over whatever is nearer (an overlay in the world).
    bool depthTest = true;
    // None: written when opaque, not when blended (as Mesh3d's).
    std::optional<bool> depthWrite;
    CullMode cull = CullMode::None;
};

// The built-in unlit material: one texture (image, sampled by filter; none: white) times the instance's colour, alpha
// straight, decoded to linear light on a linear target (ShaderAbi.hpp's mesh3d and mesh3d_linear fragment shaders, no
// parameters). What a Mesh3d without a MeshMaterial3d draws, with its own image, filter, blend, depth and cull.
[[nodiscard]] Material3d UnlitMaterial(ImageRef image, TextureFilter filter = TextureFilter::Linear, BlendMode blend = BlendMode::Opaque,
                                       bool depthTest = true, std::optional<bool> depthWrite = std::nullopt, CullMode cull = CullMode::None);

// The built-in material that shows image where it lies on the screen: each pixel takes the image's pixel at the same
// place of the target, whatever the mesh's shape and uv (Bevy's assets/shaders/screen_space_texture_material.wesl, its
// mirror example's), times the instance's colour, opaque, unlit; decoded to linear light on a linear target. For the
// picture of a camera placed to see what the mesh is an opening onto: the picture has to be of the size of the target it
// is shown on, drawn through the same viewport.
[[nodiscard]] Material3d ScreenTextureMaterial(ImageRef image);

} // namespace GYO::Engine::Render

// A material file's value is a Material3d (MaterialLoader).
template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Render::Material3d> {
    static constexpr std::string_view value = "material";
};

namespace GYO::Engine::Render {

// On an entity with a Mesh3d: the material its mesh is drawn with (Bevy's MeshMaterial3d, bevy_pbr/src/mesh_material.rs:41):
// a material file's asset when file names one (MaterialLoader; drawn once it is loaded), else the value the author
// holds (as ImageRef's held image: gyo2's asset has no run-time add; a new Material3d is a new material, as changing a
// parameter is). Neither: the Mesh3d's own unlit material. (Two members rather than a std::variant: GCC warns falsely
// on moving such a variant inside a component's storage, and the warning gate counts it; v8-arch-gyo2-ci-warnings-maybe-uninit.)
struct MeshMaterial3d final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const Material3d> material{};
    Asset::Handle<Material3d> file{};
};

// A 3D camera's depth (Bevy's Camera3d::depth_load_op): clear: each camera starts with a cleared depth (the default:
// a viewmodel camera draws over the world); false: it keeps the depth the cameras before it on the target left (a
// second camera that draws into the same scene). No component: cleared.
struct Camera3dDepth final {
    static constexpr bool kInSummary = false;
    bool clear = true;
};

// The model-space matrix of every node of the entity's model this frame (Model::ComputeModelSpace of the pose the game
// sampled; the game keeps the animation, as the user's layer 2 decision leaves it, v8-arch-gyo2-skeletal-animation-
// layers). Sizes other than the model's node count: the rest pose is used.
struct SkinPose final {
    static constexpr bool kInSummary = false;
    std::vector<Math::Matrix4> nodes;
};

// Temporal anti-aliasing (render-pipeline D declaration section 3, Design Invariant RD-31; Bevy's
// bevy_anti_alias/src/taa).
//
// On a Camera3d: temporal anti-aliasing (Bevy's TemporalAntiAliasing, taa/mod.rs:114-130). The camera's 3D passes are
// drawn with its projection moved by a subpixel offset that changes every frame (Halton(2, 3), 8 of them), its prepass
// writes each pixel's motion, and a TAA pass first in its PostProcess phase blends its picture with the history of the
// frames before, reprojected by the motion. It stands for Bevy's required TemporalJitter, MipBias, DepthPrepass and
// MotionVectorPrepass: the camera draws a depth prepass with motion. Not drawn on a camera with Msaa above Off (counted:
// Bevy asks for Msaa::Off). Its history starts again on a CameraCut (Bevy's TemporalAntiAliasing::reset, here the
// camera's: render-pipeline G declaration Q-G-1 A).
struct TemporalAntiAliasing final {
    static constexpr bool kInSummary = false;
};

// On a Camera3d: a camera cut (render-pipeline G declaration 2.3 point 4, Q-G-1 A; Unreal's FSceneView::bCameraCut).
// reset true: what the camera keeps from frame to frame (its view of the frame before, its TAA history) is let go and
// this frame starts it again, so neither TAA nor MotionBlur blends this frame's view with the one before: the author's
// hard cut of one camera (a key on a track moving its Transform elsewhere). world_render sets it back to false at the
// start of the frame after the one that drew with it (as TargetUpdate::Once). Set it in the frame of the cut, before the
// render World extracts that frame: a System in Update, or one that reacts to world_timeline's TimelineMarker ordered
// after its TimelineSet (PostUpdate); a frame later, the cut's frame is blurred and the next one is not. A camera made
// anew, or with no history yet, starts its history anyway.
struct CameraCut final {
    static constexpr bool kInSummary = false;
    bool reset = false;
};

// On a Camera3d: motion blur (render-pipeline G declaration section 2; Bevy's MotionBlur,
// bevy_post_process/src/motion_blur/mod.rs:75-116, its names and defaults). A pass in the camera's PostProcess phase
// after its TAA and before its bloom blurs each pixel along its motion (its prepass's motion vectors) for the fraction of
// the frame the shutter is open. It stands for Bevy's required MotionVectorPrepass and TonemappingPass: the camera draws
// on a picture and its prepass writes motion. Not drawn on the frame its history starts (a CameraCut, a camera without
// one yet), nor on a camera with Msaa above Off (counted).
struct MotionBlur final {
    static constexpr bool kInSummary = false;
    // The fraction of the frame the shutter is open: 0.5 is film's 180 degrees. Above 1 is not physical (Bevy lets it, for
    // its look); 0 or below draws no motion blur.
    float shutterAngle = 0.5F;
    // Samples each way along the motion (2 * samples in all, Bevy's); 0 draws no motion blur.
    std::uint32_t samples = 1;
};

// The entity's GlobalTransform as the frame before left it (Bevy's PreviousGlobalTransform,
// bevy_pbr/src/prepass/mod.rs:221): world_render writes it at the start of each frame, on every entity with a Mesh3d,
// while a camera of the World has TemporalAntiAliasing, MotionBlur or MotionVectorPrepass (one with none yet is given the
// current one). A prepass writing motion takes the motion of each instance from it. Not the author's to write.
struct PreviousGlobalTransform final {
    static constexpr bool kInSummary = false;
    Math::Matrix4 matrix{};
};

// The entity's SkinPose as the frame before left it, written as PreviousGlobalTransform is, on every entity with a
// Mesh3d and a SkinPose: a TAA camera's prepass skins the mesh with it a second time for its motion (Bevy keeps the
// joints of the frame before, bevy_pbr/src/render/skin.rs:69-85; GYO skins on the CPU).
struct PreviousSkinPose final {
    static constexpr bool kInSummary = false;
    std::vector<Math::Matrix4> nodes;
};

// Visibility (big-map declaration section 13; after bevy_camera's visibility: Aabb in primitives.rs, NoFrustumCulling
// in visibility/mod.rs:318, VisibilityRange in visibility/range.rs:80). The visibility Module's CheckVisibility decides,
// per camera, which entities with an Aabb or a VisibilityRange it does not see and writes them into the camera's
// CulledEntities; Queue3d leaves those out. Bevy keeps the positive list (VisibleEntities, :344) and lets the queue
// read it per visibility class; the negative list keeps "which entities are culled at all" in the visibility Module
// alone, so a renderer only asks "is it in the list". An entity with neither component is never culled, and without
// the visibility Module no camera has a list, so everything is drawn.

// The entity's bounds in its own space (Bevy's Aabb): the frustum test puts its eight corners through the entity's
// GlobalTransform and tests the box around them.
struct Aabb final {
    static constexpr bool kInSummary = false;
    Math::Aabb local{};
};

// The entity is not tested against the frustum (it still is against its VisibilityRange).
struct NoFrustumCulling final {
    static constexpr bool kInSummary = false;
};

// A half-open range of distances [start, end) (Bevy's Range<f32>).
struct DistanceRange final {
    float start = 0.0F;
    float end = 0.0F;
};

// Seen only from distances in [startMargin.start, endMargin.end) (Bevy's VisibilityRange and is_visible_at_all): the
// distance from the camera's position to the entity's (or, with useAabb, to its Aabb's centre); whether it is seen is
// visibility's CheckVisibility's alone (VS-1). In the margins it fades in (the start margin) and out (the end margin) by
// dithering (VS-4; Bevy's crossfade): a level from -16 to 16 that 3D's vertex stage computes from the distance between
// the pass's level of detail position and the instance's origin (Mesh3D.hlsli's VisibilityRangeDitherLevel; the origin,
// whatever useAabb), by which its fragment stage discards that many pixels of each 4x4. Where one level's end margin is
// the next level's start margin, the two draw complementary pixels at every distance in it. A zero-width margin
// switches at once; a range whose margins are both zero-width is abrupt (IsAbrupt) and drawn whole, without dithering.
struct VisibilityRange final {
    static constexpr bool kInSummary = false;
    DistanceRange startMargin{};
    DistanceRange endMargin{};
    bool useAabb = false;
};

// Both margins of zero width: no crossfade (Bevy's is_abrupt, bevy_camera/src/visibility/range.rs:146-150).
[[nodiscard]] constexpr bool IsAbrupt(const VisibilityRange& range) noexcept {
    return range.startMargin.start == range.startMargin.end && range.endMargin.start == range.endMargin.end;
}

// On a camera, written by CheckVisibility: the entities with an Aabb or a VisibilityRange this camera does not see, in
// ascending EntityId. A camera without it (no visibility Module, or not checked yet) culls nothing.
struct CulledEntities final {
    static constexpr bool kInSummary = false;
    std::vector<std::uint64_t> entities;

    friend bool operator==(const CulledEntities&, const CulledEntities&) = default;
};

} // namespace GYO::Engine::Render
