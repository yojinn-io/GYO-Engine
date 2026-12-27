#pragma once

// What a renderer is asked to draw this frame, as data (docs/architecture/target/v2/render.zh-Hant.md, section 2;
// SDL declaration section 3.3, P27; Design Invariant RD-1). No SDL, no GPU object, no backend type: a backend (today
// sdl_gpu's GPUSubmit) reads it and draws it; a test reads it and compares it. The frame is a list of passes drawn in
// their order, each a 2D pass (textures, blending, clipping), a 3D pass (meshes, instances, depth), a full-screen pass
// (one fragment shader over the target, reading other targets) or a depth-only pass (meshes into a depth target), each
// on one target: the main target, or a render target RenderTextures handed out (render-pipeline declaration sections 13
// and 14), which a later pass may sample.
//
// The order of the list is the GPU's order (Design Invariant RP-3, render-pipeline declaration section 14): nothing
// reorders, culls or aliases passes (Bevy's render graph is systems since #22144; no graph object). Each pass names
// what it writes (WritesOf) and what it samples (ReadsOf). A pass samples a render target only after an earlier pass
// of the same frame drew on it, or the frame retains it with its picture (RenderCommands::retained); one neither,
// then sampled, is a Programmer Error the backend asserts (FirstUnwrittenRead).
//
// Coordinates of a 2D pass are view units with y down: the pass's view rectangle is stretched over the whole
// target, its top-left corner on the target's top-left pixel. Texture coordinate (0, 0) is a texture's top-left
// corner and (1, 1) its bottom-right one, the layout image's ImageData has (row 0 on top; nothing is flipped). The
// one place where up and down turn round is ViewToClip (y-down view units to y-up clip space).
//
// Colours are bytes as they are stored (sRGB-encoded for colour pictures), alpha straight: the 2D pass blends the
// bytes as they are, like Dear ImGui and SDL_Renderer do (render.zh-Hant.md section 2, "colour"). A texture whose
// format is Rgba8UnormSrgb is read decoded to linear (RenderTextures.hpp); the 2D pipelines make none.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/render/LightingLimits.h"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderData.hpp"
#include "engine/render/TonemappingMethods.h"

namespace GYO::Engine::Render {

// A colour as stored: red, green, blue, alpha, 8 bits each, alpha straight.
struct Color8 final {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    friend bool operator==(const Color8&, const Color8&) = default;
};

// What a target with no picture, or a pass with no clear colour of its own, starts from.
inline constexpr Color8 kTransparentBlack{0, 0, 0, 0};

// One vertex of a 2D pass. Its byte layout is the shader's vertex input (ShaderAbi.hpp): position at 0, uv at 8,
// colour at 16, 20 bytes in all.
struct Vertex2D final {
    Math::Vec2 position{};
    Math::Vec2 uv{};
    Color8 color{};
};
static_assert(sizeof(Vertex2D) == 20 && alignof(Vertex2D) == 4);
static_assert(std::is_trivially_copyable_v<Vertex2D> && std::is_standard_layout_v<Vertex2D>);

// How a draw's colour is put on the target.
enum class BlendMode : std::uint8_t {
    // Straight alpha: colour = src * src.a + dst * (1 - src.a); alpha = src.a + dst.a * (1 - src.a).
    Alpha = 1,
    // The source replaces the target, alpha included (Bevy's AlphaMode2D::Opaque).
    Opaque,
    // Premultiplied alpha (the source's colour already times its alpha): colour = src + dst * (1 - src.a); alpha the
    // same (Bevy's BlendState::PREMULTIPLIED_ALPHA_BLENDING). A camera's picture holds such colours (its draws start
    // on transparent black), so a later camera's output pass puts it on the target with this (Q-D2R-1 A).
    Premultiplied,
    // Light added: colour = src * src.a + dst; alpha = dst.a (render-effects declaration E.4.2 point 1; Bevy's
    // AlphaMode::Add result, pbr_functions.wesl:936-950, made by the blend state as Godot's BLEND_MODE_ADD,
    // material_storage.cpp:670-678, whatever the shader writes in alpha). On a Hdr camera's picture (linear light) it is
    // light added; on a target of bytes it adds the encoded values, and either stops at what the target holds (255 on
    // bytes). Every kind of pass takes it.
    Add,
};

[[nodiscard]] constexpr const char* ToString(const BlendMode mode) noexcept {
    switch (mode) {
    case BlendMode::Alpha: return "Alpha";
    case BlendMode::Opaque: return "Opaque";
    case BlendMode::Premultiplied: return "Premultiplied";
    case BlendMode::Add: return "Add";
    }
    return "Unknown";
}

// One draw of a 2D pass: indexCount indices from indexOffset of the pass's indices, each index plus vertexOffset
// naming a vertex of the pass, as triangles. Draws are drawn in their order; a later draw lies over an earlier one.
struct Draw2D final {
    // TextureId{} is the white texture: the vertex colours alone (shapes without a picture).
    TextureId texture{};
    BlendMode blend = BlendMode::Alpha;
    // Only what lies inside is drawn, in view units; nullopt: the whole target.
    std::optional<Math::Rect> clip;
    std::uint32_t indexOffset = 0;
    std::uint32_t indexCount = 0;
    std::uint32_t vertexOffset = 0;
};

// A rectangle of whole pixels on a target.
struct PixelRect final {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const PixelRect&, const PixelRect&) = default;
};

// A 2D pass on one target. The vertices and indices of all its draws are in one list each, so a producer such as
// Dear ImGui hands its draw list over as it is.
struct Pass2D final {
    // The target: nullopt is the main target (the main window when there is one); an id is a render target of
    // RenderTextures (RenderTextures::CreateTarget). camera_render gives a camera's passes the target its CameraTarget
    // maps to. A draw of the pass that samples its own target is skipped (counted by the backend).
    std::optional<TextureId> target;
    // The whole target (not only the viewport, as a GPU clear does) is cleared to this colour before the draws (the
    // 2D pipeline gives it to a target's first camera only; Pipeline2d.hpp, Queue2d). A target's first pass of the frame with no clear starts from transparent black: a window's
    // picture is undefined when a frame begins.
    std::optional<Color8> clear;
    // The pixels of the target the pass draws on (a camera's viewport; the rest is left as it is, so a letterboxed
    // picture's bars are what the clear left); nullopt: the whole target. Cut to the target.
    std::optional<PixelRect> viewport;
    // The rectangle of view units stretched over the viewport; nullopt: the viewport's own pixels (view unit = pixel,
    // origin at the viewport's top-left pixel).
    std::optional<Math::Rect> view;
    std::vector<Vertex2D> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<Draw2D> draws;
};

// One vertex of a 3D mesh: position, normal, uv and tangent, 48 bytes (ShaderAbi.hpp's 3D vertex input). Model space
// follows math.md (left-handed, +Y up, +Z forward). The tangent is a model mesh's (Model::Mesh::tangents: x, y, z
// where u grows, w the sign that makes w * cross(normal, tangent) where v falls); all zero for none, and a lit material
// then leaves its normal map out (render-pipeline declaration 19.3 point 7).
struct Vertex3D final {
    Math::Vec3 position{};
    Math::Vec3 normal{};
    Math::Vec2 uv{};
    Math::Vec4 tangent{};
};
static_assert(sizeof(Vertex3D) == 48 && alignof(Vertex3D) == 4);
static_assert(std::is_trivially_copyable_v<Vertex3D> && std::is_standard_layout_v<Vertex3D>);

// A mesh kept from frame to frame (RenderMeshes). MeshId{} (0): none, the draw takes the pass's own vertices.
struct MeshId final {
    std::uint32_t value = 0;

    friend bool operator==(const MeshId&, const MeshId&) = default;
};

// Which triangles a 3D draw leaves out.
enum class CullMode : std::uint8_t {
    // Both faces are drawn.
    None = 1,
    // Triangles whose corners go clockwise on the screen are left out (counter-clockwise is the front, as Bevy's
    // FrontFace::Ccw).
    Back,
};

// Instance3D::flags' bits (LightingLimits.h, the one list both sides take): the mesh receives no shadow
// (NotShadowReceiver, Lights.hpp).
inline constexpr std::uint32_t kInstanceNotShadowReceiver = GYO_INSTANCE_NOT_SHADOW_RECEIVER;

// One instance of a 3D draw: where it is, its colour, its flags and its visibility range (big-map declaration section
// 16; Bevy's MeshUniform, bevy_pbr/src/render/mesh.rs:532, whose world_from_local, bindless material slot and flags are
// the first three, its flags' low 16 bits the range's index). Its byte layout is the 3D pass's instance input
// (ShaderAbi.hpp): world at 0 (Matrix4's 16 floats in order), colour at 64, flags at 68, visibility range at 72; 76
// bytes. Instances of one draw may differ in all four (IN-1's key has none of them).
struct Instance3D final {
    // Local to world.
    Math::Matrix4 world{};
    // Multiplies the texture's colours (bytes as stored, alpha straight, as the 2D pass).
    Color8 color{255, 255, 255, 255};
    // kInstance* bits; 0: none.
    std::uint32_t flags = 0;
    // An index of the pass's visibility ranges (MeshGeometry::visibilityRanges) its level of detail fades by in a draw
    // that crossfades (MeshDraw::crossfade); read by no other draw.
    std::uint32_t visibilityRange = 0;
};
static_assert(sizeof(Instance3D) == 76 && alignof(Instance3D) == 4 && offsetof(Instance3D, flags) == 68 &&
              offsetof(Instance3D, visibilityRange) == 72);
static_assert(std::is_trivially_copyable_v<Instance3D> && std::is_standard_layout_v<Instance3D>);

// One draw of meshes (a 3D pass's or a depth-only pass's): instanceCount instances from instanceOffset of the pass's
// instances, each drawing indexCount indices from indexOffset of its mesh's indices (or of the pass's own, mesh {}),
// each index plus vertexOffset naming a vertex there, as triangles, placed by the instance's world. Instances are drawn
// in their order (as draws are), so a blended draw of several instances blends them in that order. A draw of one
// thing is a draw of one instance.
struct MeshDraw {
    MeshId mesh{};
    std::uint32_t indexOffset = 0;
    std::uint32_t indexCount = 0;
    std::uint32_t vertexOffset = 0;
    std::uint32_t instanceOffset = 0;
    std::uint32_t instanceCount = 0;
    // false: drawn over whatever is nearer (an overlay in the world).
    bool depthTest = true;
    bool depthWrite = true;
    CullMode cull = CullMode::None;
    // Its instances fade their level of detail in and out in their visibility ranges' margins (F declaration 2.3 point
    // 2; Bevy's MeshPipelineKey::VISIBILITY_RANGE_DITHER, bevy_pbr/src/material.rs:1135-1140): drawn with the dithered
    // variants (ShaderVariantKey::dither), which read each instance's Instance3D::visibilityRange. Whatever the
    // distance: a draw that crossfades is one of instances whose ranges are not abrupt.
    bool crossfade = false;
};

// A shader the backend carries, by the id the data side gave its name (RenderShaders.hpp). ShaderId{} (0): none.
struct ShaderId final {
    std::uint32_t value = 0;

    friend bool operator==(const ShaderId&, const ShaderId&) = default;
};

// A variant of a material's shaders as a frame names it: its key and its id (RenderShaders).
struct ExtractedShaderVariant final {
    ShaderVariantKey key;
    ShaderId id;

    friend bool operator==(const ExtractedShaderVariant&, const ExtractedShaderVariant&) = default;
};

// A material as a 3D pass draws it (render-pipeline declaration 17, Design Invariant RD-16; the source side is
// Drawables.hpp's Material3d): this frame's values, which the backend binds for each draw that names it and keeps
// nothing of (no GPU object). Its shaders are a table of variants (E declaration E.3.3 point 3: its vertex stage, when
// it has its own, and a fragment stage for each target colour space it draws on), from which ResolveVariant picks what
// a pass wants (ShaderIdFor): no fragment variant for a target's colour space, and a draw of it on such
// a target draws nothing (counted by the backend); no vertex variant, and it draws with the Engine's. The ABI is
// ShaderAbi.hpp's material one: the textures at fragment sampler slots 0, 1, ... in this order, the parameters (float4
// lanes, a multiple of 16 bytes; empty: none) at fragment uniform slot 0 (and at vertex uniform slot 1 for a vertex
// stage that declares them).
struct ExtractedMaterial final {
    // In ascending key order, no key twice, no ShaderId{} (SetShader).
    std::vector<ExtractedShaderVariant> shaders;
    std::vector<std::uint8_t> parameters;
    std::vector<TextureId> textures;
    // The material came from content (a material file, render-pipeline declaration 18.3 point 4): its misfits with its
    // shader are the data's error (skipped, counted) rather than a Programmer Error. Not part of its value: equal
    // materials are one, from content when any of them is (AddMaterial).
    bool fromContent = false;

    // Two materials that differ in their vertex stage alone are two materials (IN-1: a batch is one material).
    friend bool operator==(const ExtractedMaterial& a, const ExtractedMaterial& b) {
        return a.shaders == b.shaders && a.parameters == b.parameters && a.textures == b.textures;
    }
};

// Sets the id of a material's variant of this key, keeping its table in key order (ShaderId{}: takes the variant out).
inline void SetShader(ExtractedMaterial& material, const ShaderVariantKey key, const ShaderId id) {
    const auto at = std::lower_bound(material.shaders.begin(), material.shaders.end(), key,
                                     [](const ExtractedShaderVariant& v, const ShaderVariantKey k) { return v.key < k; });
    const bool present = at != material.shaders.end() && at->key == key;
    if (id == ShaderId{}) {
        if (present) material.shaders.erase(at);
    } else if (present) {
        at->id = id;
    } else {
        material.shaders.insert(at, ExtractedShaderVariant{key, id});
    }
}

// The id of the material's variant ResolveVariant picks for wanted; ShaderId{} when it picks none (a vertex stage: the
// Engine's; a fragment stage: the draw draws nothing).
[[nodiscard]] inline ShaderId ShaderIdFor(const ExtractedMaterial& material, const ShaderVariantKey wanted) {
    const auto find = [&material](const ShaderVariantKey key) {
        return std::find_if(material.shaders.begin(), material.shaders.end(), [key](const ExtractedShaderVariant& v) { return v.key == key; });
    };
    const std::optional<ShaderVariantKey> picked = ResolveVariantBy(wanted, [&](const ShaderVariantKey key) { return find(key) != material.shaders.end(); });
    return picked ? find(*picked)->id : ShaderId{};
}

// One draw of a 3D pass: a MeshDraw drawn with a material of its pass (Pass3D::materials), each instance's colour
// handed to the material's shader, put on the target by blend.
struct Draw3D final : MeshDraw {
    // An index of the pass's materials.
    std::uint32_t material = 0;
    BlendMode blend = BlendMode::Opaque;
};

// Whether a 3D pass's draw is in its camera's prepass (C declaration 5.3 points 3 and 5): an opaque draw that tests and
// writes depth. The prepass draws these alone, and these alone read the screen-space ambient occlusion: the rest is not
// in the depth it was computed from (Bevy's: "transparent meshes don't contribute to the depth prepass, so SSAO should
// not be applied", bevy_pbr/src/render/mesh.rs:3591-3594).
[[nodiscard]] constexpr bool InPrepass(const Draw3D& draw) noexcept {
    return draw.blend == BlendMode::Opaque && draw.depthTest && draw.depthWrite;
}

// What a pass that draws meshes holds besides its targets and draws (a 3D pass, a depth-only pass).
struct MeshGeometry {
    // As Pass2D's: the pixels of the target the pass draws on; nullopt: the whole target.
    std::optional<PixelRect> viewport;
    // World to clip space (math.md: depth 0 at near, 1 at far; y up).
    Math::Matrix4 clipFromWorld{};
    // View to world space (a camera's GlobalTransform: its axes and position), and the position distances to it choose
    // a level of detail by (a camera's position), for a material's vertex stage (ShaderAbi.hpp's Mesh3DViewUniform; E
    // declaration E.3.3 point 5).
    Math::Matrix4 worldFromView{};
    Math::Vec3 lodPosition{};
    // The visibility ranges the dithered vertex stages read (Bevy's RenderVisibilityRanges' layout: x, y the start
    // margin's two ends, z, w the end margin's; VisibilityRangeVec4), each value once, the instances naming them by
    // index (Instance3D::visibilityRange), at vertex storage buffer slot 0 (ShaderAbi.hpp's kMeshVisibilityRangesSlot).
    std::vector<Math::Vec4> visibilityRanges;
    // Geometry made for this frame only (a mesh skinned on the CPU, a shape that changes), named by draws with mesh {}.
    std::vector<Vertex3D> vertices;
    std::vector<std::uint32_t> indices;
    // The draws' instances, each draw naming its range.
    std::vector<Instance3D> instances;
};

// One cascade of a directional light's shadow (Bevy's GpuDirectionalCascade, bevy_pbr/src/render/light.rs:203): world to
// the cascade's clip space (an orthographic projection along the light, depth 0 nearest the light, 1 farthest), the
// world size of one texel of its layer, and the view-space distance its part of the camera's frustum ends at.
struct ViewCascade final {
    Math::Matrix4 clipFromWorld{};
    float texelSize = 0.0F;
    float farBound = 0.0F;
};

// A shadow's biases as a shader takes them (RC-C1-7): the depth bias in world units towards the light, and the normal
// bias scaled to its shadow map, worst case on the diagonal (times sqrt 2, as Bevy's): a directional light's in texels
// of the cascade (light.rs:867; the shader times the cascade's texel size), a point light's 2 / face size and a spot
// light's 2 tan(outer angle) / layer size (a texel's size at one metre from the light; the shader times the distance
// to the light, light.rs:453,569-571,689,708-710).
struct ViewShadowBiases final {
    float depth = 0.0F;
    float normal = 0.0F;
};

// A directional light's shadow in one view (C declaration 2.3 point 6): its cascades (at most kMaxCascadesPerLight,
// ShaderAbi.hpp), the layer of the view's shadow array the first one is drawn on (the next ones on the layers after
// it), its biases and the part of a cascade blended with the next one.
struct ViewDirectionalShadow final {
    std::vector<ViewCascade> cascades;
    std::uint32_t firstLayer = 0;
    ViewShadowBiases biases;
    float overlapProportion = 0.0F;
};

// A point light's shadow in a view (C declaration 3.3 points 3 and 6; Design Invariant RD-21): the cube of the view's
// point shadows (ViewLighting::pointShadows; faces cube * 6 to cube * 6 + 5) its six faces are drawn on, its biases,
// and how a face's depth follows from the distance m along the face's axis: depth = depthOfDistance.x +
// depthOfDistance.y / m (its faces' projection, a perspective one from its near plane to its range: depth 0 near, 1
// far; Bevy keeps its reverse-Z projection's terms the same way, shadows.wesl:44-50).
struct ViewCubeShadow final {
    std::uint32_t cube = 0;
    ViewShadowBiases biases;
    Math::Vec2 depthOfDistance{};
};

// A spot light's shadow in a view (C declaration 3.3 points 4 and 6): the layer of the view's shadow array
// (ViewLighting::shadows) it is drawn on, its biases and world to its view's clip space (a perspective projection of
// twice its outer angle along its direction, from its near plane to its range).
struct ViewSpotShadow final {
    std::uint32_t layer = 0;
    ViewShadowBiases biases;
    Math::Matrix4 clipFromWorld{};
};

// A directional light as a view's lighting holds it (Bevy's GpuDirectionalLight, bevy_pbr/src/render/light.rs:210):
// the unit direction towards the light, its colour (linear) times its illuminance (lux), and its shadow in this view
// (nullopt: none).
struct ViewDirectionalLight final {
    Math::Vec3 towardLight{};
    Math::Vec3 colour{};
    std::optional<ViewDirectionalShadow> shadow;
};

// A point or spot light as a view's lighting holds it (Bevy's GpuClusteredLight): where it is, its colour (linear)
// times its luminous intensity (candela), 1 / range^2 (its light fades to nothing at its range,
// pbr_lighting.wesl's getDistanceAttenuation), and the cone: the unit direction it shines along, and the scale and
// offset of the cosine to the light's axis (spot_scale, spot_offset, light.rs:1335-1336): the cone's falloff is
// saturate(cos * spotScale + spotOffset) squared. A point light's is scale 0, offset 1: no cone. Its shadow in this
// view: none, a point light's cube or a spot light's layer.
struct ViewPointLight final {
    Math::Vec3 position{};
    float inverseSquareRange = 0.0F;
    Math::Vec3 colour{};
    Math::Vec3 spotDirection{};
    float spotScale = 0.0F;
    float spotOffset = 1.0F;
    std::variant<std::monostate, ViewCubeShadow, ViewSpotShadow> shadow;
};

// A camera's colour grading as its tonemapping takes it (render-pipeline D declaration 1.3 point 4; Bevy's
// ColorGradingUniform, bevy_render/src/view/mod.rs:576-588, made by ColorGrading's From, :818-882): the white balance as
// one linear 3x3 (rows, row times the colour), each section's saturation, contrast, gamma, gain and lift (x shadows, y
// midtones, z highlights), the midtones' range, the exposure in stops, the hue rotation in radians, the saturation after
// the curve, and which parts run (kColorGrading*: Bevy's pipeline flags, tonemapping/mod.rs:340-356; a part that does
// not run is skipped, as Bevy's shader without its define). Its defaults grade nothing. render's ViewColorGradingOf
// (Lights.hpp) makes it from a camera's ColorGrading; the tonemapping pass and a lit material on a target of bytes take
// the same.
inline constexpr std::uint8_t kColorGradingHueRotate = 1;
inline constexpr std::uint8_t kColorGradingWhiteBalance = 2;
inline constexpr std::uint8_t kColorGradingSectional = 4;
struct ViewColorGrading final {
    Math::Vec3 balance[3]{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}};
    Math::Vec3 saturation{1.0F, 1.0F, 1.0F};
    Math::Vec3 contrast{1.0F, 1.0F, 1.0F};
    Math::Vec3 gamma{1.0F, 1.0F, 1.0F};
    Math::Vec3 gain{1.0F, 1.0F, 1.0F};
    Math::Vec3 lift{};
    Math::Vec2 midtonesRange{0.2F, 0.7F};
    float exposure = 0.0F;
    float hue = 0.0F;
    float postSaturation = 1.0F;
    std::uint8_t parts = 0;
};

// A camera's distance fog as a lit material takes it (render-pipeline D declaration 1.3 point 3; Bevy's GpuFog,
// bevy_pbr/src/render/fog.rs:18-33): its falloff (kFog*; Off: no fog), its colour and the colour towards the directional
// lights (linear, alpha its strength), the exponent of that colour's alignment, and the falloff's values: Linear be.x the
// start, be.y the end; Exponential and ExponentialSquared be.x the density; Atmospheric be the extinction and bi the
// inscattering per channel. render's ViewFogOf (Lights.hpp) makes it from a camera's DistanceFog.
inline constexpr std::uint8_t kFogOff = 0;
inline constexpr std::uint8_t kFogLinear = 1;
inline constexpr std::uint8_t kFogExponential = 2;
inline constexpr std::uint8_t kFogExponentialSquared = 3;
inline constexpr std::uint8_t kFogAtmospheric = 4;
struct ViewFog final {
    std::uint8_t falloff = kFogOff;
    Math::Vec4 colour{};
    Math::Vec4 directionalLightColour{};
    float directionalLightExponent = 0.0F;
    Math::Vec3 be{};
    Math::Vec3 bi{};
};

// A camera's environment light as its lit materials take it (its EnvironmentMapLight, C declaration 4.3 point 4; Design
// Invariant RD-30): the view's textures at slots 2 and 3, two cubes filtered beforehand from one sky. A material samples
// the diffuse cube at level 0 along its normal and the specular cube along its reflection, at level roughness times
// (specularLevels - 1), each direction turned by cubeFromWorld, and adds intensity times them (Bevy's
// environment_map.wesl:240-276, 343-394) to its ambient light.
struct ViewEnvironment final {
    TextureId diffuse;
    TextureId specular;
    // The specular cube's levels: its smoothest is level 0, its roughest the last.
    std::uint32_t specularLevels = 1;
    // cd/m^2 (the camera's exposure multiplies it with the rest of the light).
    float intensity = 0.0F;
    // The cubes' direction of a world direction: the inverse of EnvironmentMapLight::rotation (Bevy's view_rotation,
    // bevy_pbr/src/light_probe/mod.rs:540).
    Math::Quaternion cubeFromWorld{};
};

// The lights one camera's lit materials see (render-pipeline declaration 19.3 points 3 and 6; Design Invariant RD-17;
// Bevy's view uniform and its lights' buffers): where the camera is, its exposure (Exposure::Scale; it multiplies the
// lit light), the ambient light (its colour, linear, times its brightness), the curve a material drawn on a target of
// bytes tonemaps with (the camera's Tonemapping method's value, TonemappingMethods.h), and its lights: the directional
// ones, then the point lights and the spot lights (points first). The values are the ones a shader takes as they are.
// Its defaults are the backend's identity (no exposure scaling, no curve, no light); a camera's values are render's
// ViewLightingOf (Lights.hpp), which Queue3d's pass starts with.
//
// The shadows (C declaration 2.3 point 6): the camera's view-space depth of a world position, dot(viewDepth, (p, 1))
// (viewFromWorld's third row, as Bevy's view_z, which picks a cascade), how the shadows are filtered (the camera's
// ShadowFilteringMethod's value, LightingLimits.h), the view's shadow array (a Depth array target the passes before
// this one drew its directional lights' cascades and its spot lights' shadows on this frame; nullopt: none, the
// backend's fallback, every layer of kMaxTargetLayers cleared to far) and its point shadows (C declaration 3.3 point 3; view texture slot
// 1: a Depth cube array target the passes before this one drew its point lights' cubes on this frame; nullopt: none,
// the backend's fallback, kMaxPointLightShadows cubes cleared to far).
struct ViewLighting final {
    Math::Vec3 cameraPosition{};
    float exposure = 1.0F;
    Math::Vec3 ambient{};
    std::uint8_t tonemapping = GYO_TONEMAP_NONE;
    std::vector<ViewDirectionalLight> directional;
    std::vector<ViewPointLight> points;
    Math::Vec4 viewDepth{0.0F, 0.0F, 1.0F, 0.0F};
    std::uint8_t shadowFiltering = GYO_SHADOW_FILTER_GAUSSIAN;
    std::optional<TextureId> shadows;
    std::optional<TextureId> pointShadows;
    // The camera's ambient occlusion (C declaration 5.3 point 5; view texture slot 4): a render target of format R16Float
    // the size of the pass's target, read pixel by pixel, the occlusion of the indirect light at each; nullopt: none
    // (the backend binds its white texture). A draw that does not write depth reads white (Bevy gives it to the
    // depth-writing pipelines alone, bevy_pbr/src/render/mesh.rs:3591-3594).
    std::optional<TextureId> ambientOcclusion;
    // The camera's fog (a lit material mixes it in before it tonemaps) and its colour grading (a lit material on a
    // target of bytes grades before its curve, as the tonemapping pass does).
    ViewFog fog;
    ViewColorGrading grading;
    // The camera's environment light (view texture slots 2 and 3); nullopt: none (the backend binds its black cubes and
    // a material adds none).
    std::optional<ViewEnvironment> environment;
    // The camera's prepass depth as a material samples it (E declaration E.6.2 points 3 and 4; view texture slot 5;
    // Bevy's prepass depth texture, bevy_core_pipeline/src/prepass/node.rs:245-253): a render target of format Depth the
    // size of the pass's target, the copy its prepass made of its depth (PassDepth::depthCopy), read texel by texel;
    // nullopt: none (a draw whose shader reads it is not drawn, counted). It is not the pass's depth target, which the
    // pass tests and writes and so cannot sample.
    std::optional<TextureId> prepassDepth;
    // The camera's view from clip (its clipFromView's inverse; identity where it has none): a depth back in view space.
    Math::Matrix4 viewFromClip{};
};

// A 3D pass's sky (its camera's Skybox, C declaration 4.3 point 3; Design Invariant RD-30): drawn in the pass after its
// first drawsBefore draws, before the rest (Queue3d puts it after the draws that blend nothing and test depth: so only
// where nothing opaque stands, and under what blends, as Bevy draws it in its opaque pass after the opaque and
// alpha-mask phases, main_opaque_pass_3d_node.rs:83-110): one
// triangle over the viewport at the far plane, tested LESS_OR_EQUAL, writing no depth, blending nothing. Each pixel
// shows the cube along the camera's direction through it (the pass's worldFromView), turned by cubeFromWorld, times
// brightness; on a target of bytes tonemapped with the pass's curve and grading and encoded, as a lit material's (the
// pass's lighting).
struct PassSkybox final {
    TextureId cube;
    // cd/m^2 times the camera's exposure (Bevy's, bevy_core_pipeline/src/skybox/mod.rs:79).
    float brightness = 0.0F;
    // The inverse of Skybox::rotation (Bevy's transform, skybox/mod.rs:80).
    Math::Quaternion cubeFromWorld{};
    // The camera's projection undone (clip to view space): with the pass's worldFromView a pixel's clip position becomes
    // its world direction (Bevy's skybox.wesl:29-44).
    Math::Matrix4 viewFromClip{};
    // The pass's draws before it (past the last: after all of them).
    std::size_t drawsBefore = 0;
};

// A 3D pass on one target (one camera's 3D scene). Its depth starts cleared unless clearDepth is false (each camera
// has a depth of its own by default, as in Bevy: a viewmodel camera after the world camera draws over the world); its
// colour starts as the target is (the camera's clear is a pass of its own before it). Draws are drawn in their order.
struct Pass3D final : MeshGeometry {
    // As Pass2D's.
    std::optional<TextureId> target;
    // The depth it tests and writes: a render target of format Depth the size of target (a depth-only pass of the
    // prepass wrote it, Bevy's DepthPrepass); nullopt: the target's own depth, which no other pass names (Bevy's
    // ViewDepthTexture). A draw that samples it draws nothing (counted by the backend).
    std::optional<TextureId> depth;
    // false: the depth the passes before it left (Bevy's Camera3dDepthLoadOp::Load); a depth no pass wrote this frame
    // is undefined, as in Bevy (a depth target no pass drew on since it was made starts cleared).
    bool clearDepth = true;
    // Whether what lies before near or past far is cut away; false: it is drawn, its depth clamped to them (PassDepth).
    // Queue3d sets it for a camera whose nearClipPlane is in force: what is between the eye and that plane must not
    // show. Bevy cuts for every camera (its mesh pipeline's unclipped_depth false, bevy_pbr/src/render/mesh.rs:3777).
    bool clipDepth = false;
    // The materials its draws name, each one once.
    std::vector<ExtractedMaterial> materials;
    std::vector<Draw3D> draws;
    // The lights its lit materials see (its camera's); a material that reads none is drawn as it is.
    ViewLighting lighting;
    // Its camera's sky; nullopt: none.
    std::optional<PassSkybox> skybox;
};

// A full-screen pass (render-pipeline declaration section 14; Bevy's FullscreenShader with a FullscreenMaterial,
// bevy_core_pipeline/src/fullscreen_material.rs): one triangle over the viewport, each pixel the fragment shader's
// colour from its inputs and parameters, put on the target by blend (by default replacing what is there, Bevy's
// blend: None, fullscreen_material.rs:129). Post-processing and tonemapping are such passes. Its colour starts as the
// target is (as Pass3D's).
struct PassFullscreen final {
    // As Pass2D's. A pass that samples its own target draws nothing (counted by the backend).
    std::optional<TextureId> target;
    // As Pass2D's: the pixels the triangle covers; nullopt: the whole target.
    std::optional<PixelRect> viewport;
    // The fragment shader, by the id RenderShaders gave the name the backend carries it under (an HLSL file's name
    // without ".hlsl"; render's ShaderAbi.hpp names the built-in ones: the Engine's one is the tonemapping pass's, A4,
    // render-pipeline declaration 16). Its stage takes FullscreenVarying (shaders/Fullscreen.hlsli). A shader the
    // backend does not carry draws nothing (counted).
    ShaderId shader;
    // What the shader samples: its textures and samplers 0, 1, ... in this order (render targets, pictures). As many
    // as the shader declares.
    std::vector<TextureId> inputs;
    // The shader's fragment uniform at slot 0, as its bytes in float4 lanes (a multiple of 16 bytes); empty when the
    // shader declares none.
    std::vector<std::uint8_t> parameters;
    // How its colour goes on the target: Opaque replaces (the default), Alpha blends straight alpha over it (as a 2D
    // draw does): a later camera's tonemapping on a target others drew on, Bevy's upscaling of a camera not the first
    // on its output (bevy_core_pipeline/src/upscaling/mod.rs:70-78).
    BlendMode blend = BlendMode::Opaque;
    // The render targets its shader also writes, its colour targets 1, 2, ... in this order (SV_Target1, ...; the TAA
    // pass's history, Bevy's TAA node's second attachment, bevy_anti_alias/src/taa/mod.rs:225-238): each of target's size
    // and samples, replaced over the same viewport by blend Opaque. Empty: the one target. A pass that names the main
    // target (target nullopt) writes no more targets.
    std::vector<TextureId> moreTargets;
};

// A depth-only pass (render-pipeline declaration section 14; Bevy's prepass and the lights' shadow passes): meshes drawn
// into a depth target, no colour. A later pass tests against it (Pass3D::depth) or samples it. Depths past near and far
// are clamped to them, not clipped, in every mesh pass that does not ask for it (clipDepth): so what stands between a
// light and a cascade's box still casts its shadow, at the box's near face (Bevy asks for unclipped depth for its
// directional shadows alone, bevy_pbr/src/render/mesh.rs:3118, light.rs:2377-2381).
//
// A draw is placed by its material's vertex stage when it names a material that has one (the variant ResolveVariant
// picks for VertexKey(ShaderPass::Prepass): its prepass variant, else its main one), else by the Engine's: so a mesh
// that a material's vertex stage moves casts its shadow and fills the prepass where the 3D pass draws it. Bevy's prepass
// and shadow passes take the material's prepass vertex shader, else the default prepass one, not its main vertex
// shader (bevy_pbr/src/prepass/mod.rs:655-666): GYO falls back to the main one so the prepass's depth is the 3D pass's
// (RD-28).
struct DepthDraw final : MeshDraw {
    // An index of the pass's materials; nullopt: the Engine's vertex stage.
    std::optional<std::uint32_t> material;
};

struct PassDepth final : MeshGeometry {
    // The depth target it writes: a render target of format Depth.
    TextureId target;
    // The normal target it also writes, cleared first (C declaration 5.3 point 3; Bevy's NormalPrepass): a render target
    // of format Rgb10a2Unorm of target's size and samples, each pixel the drawn surface's world-space normal
    // n * 0.5 + 0.5 (the geometry's, interpolated: RC-C4-2) by the Engine's prepass fragment stage. nullopt: none. A
    // plane target's alone (layer 0).
    std::optional<TextureId> normals;
    // The motion target it also writes (render-pipeline D declaration 3.3 point 8; Bevy's MotionVectorPrepass,
    // bevy_core_pipeline/src/prepass/mod.rs:59-60): a render target of format Rg16Float of target's size and samples,
    // cleared to 0 first, each pixel the drawn surface's motion since the frame before in uv units, (this frame's
    // place - the frame before's) * (0.5, -0.5) by the unjittered views (motionClipFromWorld, previousClipFromWorld), the
    // frame before's place by each instance's previousInstances world and each vertex's previousVertices position (a
    // retained mesh's: its own). A draw placed by its material's own vertex stage moves with the camera alone (its world
    // place taken as the frame before's). After normals (SV_Target1 when it has normals). nullopt: none. A plane target's
    // alone (layer 0).
    std::optional<TextureId> motion;
    // With motion: this frame's world to clip space without the jitter, and the frame before's (Bevy's
    // PreviousViewData::unjittered_clip_from_world).
    Math::Matrix4 motionClipFromWorld{};
    Math::Matrix4 previousClipFromWorld{};
    // With motion: each instance as the frame before left it, in instances' order (its world its PreviousGlobalTransform's;
    // the rest as instances'), and each of vertices as the frame before left it (a skinned mesh's by its
    // PreviousSkinPose), in vertices' order. The prepass's own copy: Instance3D and MeshGeometry stay as they are.
    std::vector<Instance3D> previousInstances;
    std::vector<Vertex3D> previousVertices;
    // The layer of target it writes (an Array target's; 0 for a plane). Drawing on any layer is drawing on the target
    // (WritesOf, RP-3). A layer past the target's is a Programmer Error.
    std::uint32_t layer = 0;
    // Where its depth is copied whole once it is drawn (E declaration E.6.2 point 4; Bevy's prepass node copies the
    // view's depth to its prepass depth texture, bevy_core_pipeline/src/prepass/node.rs:245-253): a render target of
    // format Depth of target's size, one sample, a plane; the copy is a write of it (WritesOf). nullopt: none. A plane
    // target's alone (layer 0).
    std::optional<TextureId> depthCopy;
    // false: the depth the target has (a target no pass drew on since it was made starts cleared).
    bool clearDepth = true;
    // As Pass3D's; a camera's prepass takes its 3D pass's (PrepassOf), a light's pass never clips.
    bool clipDepth = false;
    // The materials its draws name, each one once (their textures are not read: a depth-only pass samples nothing).
    std::vector<ExtractedMaterial> materials;
    std::vector<DepthDraw> draws;
};

// A level of a render target a compute pass writes (PassCompute::outputs).
struct ComputeOutput final {
    // A render target made storage (RenderTargetDesc::storage).
    TextureId target;
    // Its level (0 to the target's levels less one).
    std::uint32_t level = 0;

    friend bool operator==(const ComputeOutput&, const ComputeOutput&) = default;
};

// A compute pass (C declaration 1.2 point 6, Q-C4-1 A; Design Invariant RD-2; Bevy's compute nodes, as its SSAO's three,
// bevy_pbr/src/ssao/mod.rs:221-276): the compute shader run over groups (its thread groups along x, y, z), reading its
// inputs and writing its outputs, no target drawn on. It writes its outputs' targets (WritesOf: RP-3 counts them
// written) and samples its inputs (ReadsOf); an input that is one of its outputs' targets is a Programmer Error (a GPU
// cannot sample a texture while it writes it; the backend asserts it).
struct PassCompute final {
    // The compute shader, by the id RenderShaders gave the name the backend carries it under (an HLSL file's name
    // without ".hlsl"; render's ShaderAbi.hpp names the built-in ones). A shader the backend does not carry runs nothing
    // (counted).
    ShaderId shader;
    // What the shader samples: its textures and samplers 0, 1, ... in this order (render targets, each read between its
    // texels by its filter; a Depth target by the nearest).
    std::vector<TextureId> inputs;
    // What it writes: its read-write storage textures 0, 1, ... in this order. At least one.
    std::vector<ComputeOutput> outputs;
    // The shader's uniform at slot 0, as its bytes in float4 lanes (a multiple of 16 bytes); empty when the shader
    // declares none.
    std::vector<std::uint8_t> parameters;
    // Its thread groups along x, y and z, each at least 1.
    std::array<std::uint32_t, 3> groups{1, 1, 1};
};

// A resolve (render-pipeline D declaration 2.3 point 3; Godot's RenderingDevice::texture_resolve_multisample,
// servers/rendering/rendering_device.h:489): each pixel of target becomes the average of source's samples at it, the
// whole target replaced. source is multisampled (RenderTargetDesc::samples above 1), target is not; both of one format
// and one size: otherwise a Programmer Error (FirstMismatchedResolve). It draws on target and reads source (WritesOf,
// ReadsOf: RP-3 holds for source as for what a pass samples); what source holds after it is undefined until it is
// cleared again (a backend need not write its samples back). Bevy resolves at the store of each pass on its
// multisampled main texture (bevy_render/src/view/mod.rs, get_color_attachment); here the resolve is a pass of its own,
// so the data says which picture is written where (RP-3; RC-D2-1).
struct PassResolve final {
    TextureId source;
    TextureId target;
};

using RenderPass = std::variant<Pass2D, Pass3D, PassFullscreen, PassDepth, PassResolve, PassCompute>;

// What a pass draws on. Its colour target when it draws colour (every pass but a depth-only one and a compute pass):
// colourTarget, nullopt being the main target. Its depth target when it names one (Pass3D::depth, a depth-only pass's
// target). The other render targets it writes: a depth-only pass's normals, a compute pass's outputs (each once).
struct PassWrites final {
    bool colour = true;
    std::optional<TextureId> colourTarget;
    std::optional<TextureId> depthTarget;
    std::vector<TextureId> others;

    // Whether it draws on this render target (as colour, as depth or otherwise).
    [[nodiscard]] bool Writes(const TextureId id) const noexcept {
        return (colour && colourTarget == id) || depthTarget == id || std::find(others.begin(), others.end(), id) != others.end();
    }
    // Whether it draws colour on this target (nullopt: the main one).
    [[nodiscard]] bool WritesColour(const std::optional<TextureId>& target) const noexcept { return colour && colourTarget == target; }
};
[[nodiscard]] PassWrites WritesOf(const RenderPass& pass);

// The target the backend begins the pass on: its colour target (nullopt: the main target), a depth-only pass's depth
// target, or a compute pass's first output's target.
[[nodiscard]] std::optional<TextureId> TargetOf(const RenderPass& pass) noexcept;

// The name of a pass's kind: its type's ("Pass2D", "Pass3D", "PassFullscreen", "PassDepth", "PassResolve",
// "PassCompute"), for a backend's debug labels and reports (render-pipeline declaration 15).
[[nodiscard]] const char* PassKindName(const RenderPass& pass) noexcept;

// What a pass samples, in the order it names them: its draws' textures (a 3D draw's: every texture of its material;
// the white texture left out; then a 3D pass's view textures, its lighting's shadows and its ambient occlusion) or a
// full-screen or compute pass's inputs; a resolve's source (read, not sampled). What it draws on (WritesOf) is not
// sampled: a backend skips a draw that names it.
[[nodiscard]] std::vector<TextureId> ReadsOf(const RenderPass& pass);

// This frame's passes, drawn in their order (render_world's Resource; empty at the start of each frame).
struct RenderCommands final {
    // The render World is not decided state: nothing of it goes into a consistency fingerprint (as sdl_window's
    // handle).
    static constexpr bool kInSummary = false;
    std::vector<RenderPass> passes;
    // Render targets whose picture of the last frame stands for this frame's (render-pipeline declaration 14.11, "明示
    // 沿用"): nothing clears them, and for what the passes sample they count as written this frame (RP-3) when a frame
    // drew them (RenderTextures::WasDrawn). camera_render retains a target no camera clears this frame; an author's System may retain a target it draws itself. Emptied with the passes.
    std::vector<TextureId> retained;
};

// RP-3 (render-pipeline declaration 14.3 point 5 and 14.11): "讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言" —
// the first pass that samples a render target of textures when no earlier pass of the frame drew on it and it is not
// retained with a picture (a retained target with none, made or made again and not drawn on since, has nothing to
// stand for this frame's). What a pass samples of what it draws on itself is not counted (the backend skips that
// draw). Data alone; the backend asserts it before it draws (sdl_gpu's RequireRenderContracts).
struct UnwrittenRead final {
    std::size_t pass = 0;
    TextureId target;

    friend bool operator==(const UnwrittenRead&, const UnwrittenRead&) = default;
};
[[nodiscard]] std::optional<UnwrittenRead> FirstUnwrittenRead(const RenderCommands& commands, const RenderTextures& textures);

// The first Pass3D whose depth target's size, as the data side decides it (RenderTextures::SizeOf), is not its colour
// target's (the main target's: RenderTextures::MainSize); nullopt when every one matches or a size is not known yet.
// The backend asserts it before it draws (a Programmer Error); on the GPU, where the main target is the window's picture
// and may differ from the data side's size for a frame, the backend skips such a pass's draws and counts them.
[[nodiscard]] std::optional<std::size_t> FirstDepthOfAnotherSize(const RenderCommands& commands, const RenderTextures& textures);

// The first pass that samples a multisampled render target (RenderTargetDesc::samples above 1; a resolve reads its
// source, it does not sample it); nullopt when none does. Such a target is drawn on and resolved only. The backend
// asserts it before it draws (a Programmer Error).
[[nodiscard]] std::optional<std::size_t> FirstMultisampledRead(const RenderCommands& commands, const RenderTextures& textures);

// The first PassResolve whose source is not multisampled or whose target is, or whose two are of other formats or, as
// the data side decides them (RenderTextures::SizeOf), of other sizes; nullopt when every one fits. Asserted by the
// backend.
[[nodiscard]] std::optional<std::size_t> FirstMismatchedResolve(const RenderCommands& commands, const RenderTextures& textures);

// The first Pass3D whose depth target's samples are not its colour target's (the main target's: 1); nullopt when every
// one matches. Asserted by the backend.
[[nodiscard]] std::optional<std::size_t> FirstDepthOfOtherSamples(const RenderCommands& commands, const RenderTextures& textures);

// Clip space of a view: clip = position * scale + offset (x right and y up, -1 to 1 over the target).
struct ViewTransform final {
    Math::Vec2 scale{};
    Math::Vec2 offset{};
};

// The view rectangle's top-left corner goes to clip (-1, 1), its bottom-right corner to (1, -1). A view with zero
// width or height is a Programmer Error.
[[nodiscard]] ViewTransform ViewToClip(Math::Rect view);

// The pixels a pass draws on: its viewport cut to the target, or the whole target. Empty (zero width or height)
// when the viewport lies outside the target.
[[nodiscard]] PixelRect ViewportOf(const Pass2D& pass, TargetSize target);
// The same for a pass that draws meshes (a 3D pass, a depth-only pass) and a full-screen pass.
[[nodiscard]] PixelRect ViewportOf(const MeshGeometry& pass, TargetSize target);
[[nodiscard]] PixelRect ViewportOf(const PassFullscreen& pass, TargetSize target);

// The view of a pass on a target of this size: its own view, or the pixels of its viewport (ViewportOf).
[[nodiscard]] Math::Rect ViewOf(const Pass2D& pass, TargetSize target);

// The pixels a draw's clip lets through, the view stretched over viewport: those whose centre lies inside the clip,
// left and top edges included, right and bottom edges not (the rasterizer's own rule, so a clip on whole pixels is
// exact), cut to the viewport; nullopt clip: the whole viewport. Empty (zero width or height) when nothing is let
// through.
[[nodiscard]] PixelRect ClipToPixels(const std::optional<Math::Rect>& clip, Math::Rect view, PixelRect viewport);
// The same with the view stretched over the whole target.
[[nodiscard]] PixelRect ClipToPixels(const std::optional<Math::Rect>& clip, Math::Rect view, TargetSize target);

} // namespace GYO::Engine::Render
