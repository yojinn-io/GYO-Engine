#pragma once

// A game's shader as the Engine draws with it (render-pipeline declaration 18.3 point 3 and 18.13, Design Invariant
// RD-19; E declaration E.3.3): a catalog entry of type "shader" whose HLSL a backend's processor compiled at build time,
// a table of variants, each one stage compiled for one pass and one target colour space (ShaderVariantKey), with the
// code of this platform's formats and what it uses; its reflected parameters and textures (ShaderLayout) are the
// shader's, one for every variant. ShaderLoader reads the processed file; the asset system holds the value (asset type
// "shader"). RenderShaders gives a frame's ids to its variants (Loaded), a backend makes its GPU shaders from them, and
// ResolveVariant is the one rule that picks a variant for what a pass wants.
//
// The file, version 4 (render's Data Contract; a processor writes it, ShaderLoader reads it; render-pipeline
// declaration 18.13). Integers little-endian; a string is its u32 byte length and its UTF-8 bytes:
//   "GYOSHADR" | u32 version | u8 use (ShaderUse) | u8 0 | u16 variant count (not 0)
//   u32 parameter bytes (the cbuffer's size)
//   u32 parameter count, each: string name, u32 offset, u8 type (ShaderParameterType)
//   u32 texture count, each: string name (sampler slot order)
//   u32 view textures (the view's textures read after them, a set of bits: ShaderAbi.hpp's kViewTextures)
//   each variant, in ascending key order with no key twice:
//     u8 stage (ShaderStage) | u8 pass (ShaderPass) | u8 colour space (ColourSpace) | u8 dither (0 or 1)
//     u32 storage textures, storage buffers, uniform buffers (a fragment variant's samplers: one for each texture name
//       and view texture; a vertex variant's: none)
//     u32 code count (not 0), each: u8 format (ShaderCodeFormat), string entry point, u32 size, bytes
// The values of ShaderUse, ShaderStage, ShaderPass, ColourSpace, ShaderParameterType and ShaderCodeFormat below are the
// file's. A new value of an axis (a pass, dither on) keeps the version; a new axis is a new version (RC-E0-2).

#include <algorithm>
#include <bit>
#include <compare>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/asset/AssetTypeName.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

// What the shader is for, which ABI it follows (ShaderAbi.hpp): a material's stages, or a full-screen pass's fragment
// stage.
enum class ShaderUse : std::uint8_t {
    Material = 1,
    Fullscreen = 2,
};

// The stage a variant is compiled for.
enum class ShaderStage : std::uint8_t {
    Vertex = 1,
    Fragment = 2,
};

// The pass a variant draws in: the main one (a 3D pass's colour; a full-screen pass) or the prepass (a depth-only
// pass, C declaration 5.3 point 3: a camera's depth and normal prepass and the lights' shadow passes; Bevy's
// prepass_vertex_shader, bevy_pbr/src/prepass/mod.rs:205-219). A material's prepass variant is its vertex stage's alone:
// the prepass's fragment stage is the Engine's (RC-C4-2).
enum class ShaderPass : std::uint8_t {
    Main = 1,
    Prepass = 2,
};

// Which variant of a shader (E declaration E.3.3 point 1): its stage, its pass, the colour space of the target it
// draws on (a Fragment and Main variant's alone; Encoded for every other) and whether it fades a level of detail by
// dithering (F declaration 2.3 point 4: a draw of instances whose VisibilityRange crossfades, MeshDraw::crossfade; its
// vertex stage writes the level, its fragment stage discards by it; Bevy's VISIBILITY_RANGE_DITHER). Ordered field by
// field, the order a shader file lists its variants in.
struct ShaderVariantKey final {
    ShaderStage stage = ShaderStage::Fragment;
    ShaderPass pass = ShaderPass::Main;
    ColourSpace colourSpace = ColourSpace::Encoded;
    bool dither = false;

    friend auto operator<=>(const ShaderVariantKey&, const ShaderVariantKey&) = default;
};

// The variant a material's fragment stage draws a 3D pass's colour with on a target of this colour space (and a
// full-screen pass's fragment stage on one), dithered for a draw that crossfades.
[[nodiscard]] constexpr ShaderVariantKey FragmentKey(const ColourSpace space, const bool dither = false) noexcept {
    return ShaderVariantKey{ShaderStage::Fragment, ShaderPass::Main, space, dither};
}

// The variant a material's vertex stage draws in this pass with (a 3D pass's colour: Main; a depth-only pass: Prepass),
// dithered for a draw that crossfades.
[[nodiscard]] constexpr ShaderVariantKey VertexKey(const ShaderPass pass = ShaderPass::Main, const bool dither = false) noexcept {
    return ShaderVariantKey{ShaderStage::Vertex, pass, ColourSpace::Encoded, dither};
}

// The variant of those available (available(key): whether a shader has that one) drawn for wanted; nullopt when none
// is. The one place variants fall back (E declaration E.3.3 point 2): the variant wanted; for a Vertex stage in the
// Prepass, else the material's Main vertex stage (so the prepass draws where the main pass does, C declaration 5.3 point
// 3; Bevy does not fall back to the material's vertex shader but to its default prepass one,
// bevy_pbr/src/prepass/mod.rs:655-666, so a material moving its vertices must give both); a dithered one wanted, else
// the same without dither (F declaration 2.3 point 4: a shader with no dithered variant draws its instances whole in the
// margins, both levels of detail, as before the crossfade); else none — no stage stands in for another, no colour space
// for another, a Fragment stage in the Prepass is the Engine's (RC-C4-2). With none, a Vertex stage is the Engine's own
// (the backend's default vertex shader) and a Fragment stage draws nothing (counted).
template <class Available>
[[nodiscard]] constexpr std::optional<ShaderVariantKey> ResolveVariantBy(const ShaderVariantKey wanted, Available&& available) {
    const auto inPass = [&available](const ShaderVariantKey key) -> std::optional<ShaderVariantKey> {
        if (available(key)) return key;
        if (key.stage == ShaderStage::Vertex && key.pass == ShaderPass::Prepass) {
            const ShaderVariantKey main{ShaderStage::Vertex, ShaderPass::Main, key.colourSpace, key.dither};
            if (available(main)) return main;
        }
        return std::nullopt;
    };
    if (const std::optional<ShaderVariantKey> picked = inPass(wanted)) return picked;
    if (wanted.dither) return inPass(ShaderVariantKey{wanted.stage, wanted.pass, wanted.colourSpace, false});
    return std::nullopt;
}

// The same, of the keys a shader has (in any order).
[[nodiscard]] constexpr std::optional<ShaderVariantKey> ResolveVariant(const std::span<const ShaderVariantKey> available,
                                                                     const ShaderVariantKey wanted) {
    return ResolveVariantBy(wanted, [available](const ShaderVariantKey key) { return std::find(available.begin(), available.end(), key) != available.end(); });
}

// A format of compiled shader code (the graphics APIs': Vulkan's SPIR-V, Direct3D 12's DXIL, a Metal library).
enum class ShaderCodeFormat : std::uint8_t {
    Spirv = 1,
    Dxil = 2,
    Metallib = 3,
};

// A parameter's type: float, int and uint scalars and vectors, and float4x4 (HLSL's types in a cbuffer).
enum class ShaderParameterType : std::uint8_t {
    Float = 1,
    Float2,
    Float3,
    Float4,
    Float4x4,
    Int,
    Int2,
    Int3,
    Int4,
    Uint,
    Uint2,
    Uint3,
    Uint4,
};

// How many 4-byte elements a value of the type has (a float4x4: 16).
[[nodiscard]] constexpr std::uint32_t ElementsOf(const ShaderParameterType type) noexcept {
    switch (type) {
    case ShaderParameterType::Float4x4: return 16;
    case ShaderParameterType::Float: case ShaderParameterType::Int: case ShaderParameterType::Uint: return 1;
    case ShaderParameterType::Float2: case ShaderParameterType::Int2: case ShaderParameterType::Uint2: return 2;
    case ShaderParameterType::Float3: case ShaderParameterType::Int3: case ShaderParameterType::Uint3: return 3;
    case ShaderParameterType::Float4: case ShaderParameterType::Int4: case ShaderParameterType::Uint4: return 4;
    }
    return 0;
}

// Whether the type's elements are floats (else 32-bit integers).
[[nodiscard]] constexpr bool IsFloat(const ShaderParameterType type) noexcept {
    return type <= ShaderParameterType::Float4x4;
}

// A set of the view's textures a material's shader reads: bit s for slot s (ShaderAbi.hpp's kViewTextures and
// ViewTextureBit).
[[nodiscard]] constexpr std::uint32_t ViewTextureCount(const std::uint32_t viewTextures) noexcept {
    return static_cast<std::uint32_t>(std::popcount(viewTextures));
}

// The counts of what a shader stage declares (SDL_GPU's shader creation wants them), and which of its samplers are the
// view's textures (ShaderAbi.hpp; none in a stage other than a material's fragment stage).
struct ShaderResourceCounts final {
    std::uint32_t samplers = 0;
    std::uint32_t storageTextures = 0;
    std::uint32_t storageBuffers = 0;
    std::uint32_t uniformBuffers = 0;
    std::uint32_t viewTextures = 0;

    [[nodiscard]] friend bool operator==(const ShaderResourceCounts&, const ShaderResourceCounts&) = default;
};

// A member of the shader's parameters (the cbuffer at b0, space3): its name, its byte offset and its type.
struct ShaderParameter final {
    std::string name;
    std::uint32_t offset = 0;
    ShaderParameterType type = ShaderParameterType::Float;

    [[nodiscard]] friend bool operator==(const ShaderParameter&, const ShaderParameter&) = default;
};

// The shader's code in one format, with its entry point in that format.
struct ShaderCode final {
    ShaderCodeFormat format = ShaderCodeFormat::Spirv;
    std::string entryPoint;
    std::vector<std::uint8_t> bytes;

    [[nodiscard]] friend bool operator==(const ShaderCode&, const ShaderCode&) = default;
};

// The shader's parameters (parameterBytes: the cbuffer's size; 0 and none: no parameters), its own textures' names in
// sampler slot order, and the view's textures it reads after them (ShaderAbi.hpp's kViewTextures, a set of bits):
// every variant's.
struct ShaderLayout final {
    std::uint32_t parameterBytes = 0;
    std::vector<ShaderParameter> parameters;
    std::vector<std::string> textures;
    std::uint32_t viewTextures = 0;

    [[nodiscard]] friend bool operator==(const ShaderLayout&, const ShaderLayout&) = default;
};

// One variant: what it declares besides its samplers (a fragment variant's are the shader's textures' and the view's it
// reads, one each; a vertex variant has none: ResourcesOf) and its code in each format this platform's build compiled.
struct ShaderVariantData final {
    std::uint32_t storageTextures = 0;
    std::uint32_t storageBuffers = 0;
    std::uint32_t uniformBuffers = 0;
    std::vector<ShaderCode> code;

    [[nodiscard]] friend bool operator==(const ShaderVariantData&, const ShaderVariantData&) = default;
};

// A variant of a shader: its key and its data.
struct ShaderVariantEntry final {
    ShaderVariantKey key;
    ShaderVariantData data;

    [[nodiscard]] friend bool operator==(const ShaderVariantEntry&, const ShaderVariantEntry&) = default;
};

struct ShaderData final {
    ShaderUse use = ShaderUse::Material;
    ShaderLayout layout;
    // Its variants in ascending key order, no key twice; at least one.
    std::vector<ShaderVariantEntry> variants;

    // The variant of this key; nullptr when the shader has none of that kind.
    [[nodiscard]] const ShaderVariantData* VariantFor(const ShaderVariantKey key) const noexcept {
        const auto found = std::find_if(variants.begin(), variants.end(), [key](const ShaderVariantEntry& v) { return v.key == key; });
        return found != variants.end() ? &found->data : nullptr;
    }

    // What the variant of this key declares (ResourcesOf); nullopt when the shader has none of that kind.
    [[nodiscard]] std::optional<ShaderResourceCounts> ResourcesFor(ShaderVariantKey key) const noexcept;

    [[nodiscard]] friend bool operator==(const ShaderData&, const ShaderData&) = default;
};

// What a variant of this stage of a shader of this layout declares, as SDL_GPU's shader creation and ShaderAbi.hpp's
// rules take it: a fragment variant a sampler for each of the layout's textures and each of the view's it reads, a
// vertex variant none (RC-E0-1). ShaderData::ResourcesFor is this for a whole shader; the loader calls it before the
// shader is whole.
[[nodiscard]] inline ShaderResourceCounts ResourcesOf(const ShaderLayout& layout, const ShaderStage stage, const ShaderVariantData& variant) noexcept {
    const bool fragment = stage == ShaderStage::Fragment;
    return ShaderResourceCounts{
        .samplers = fragment ? static_cast<std::uint32_t>(layout.textures.size()) + ViewTextureCount(layout.viewTextures) : 0,
        .storageTextures = variant.storageTextures,
        .storageBuffers = variant.storageBuffers,
        .uniformBuffers = variant.uniformBuffers,
        .viewTextures = fragment ? layout.viewTextures : 0};
}

inline std::optional<ShaderResourceCounts> ShaderData::ResourcesFor(const ShaderVariantKey key) const noexcept {
    const ShaderVariantData* variant = VariantFor(key);
    if (variant == nullptr) return std::nullopt;
    return ResourcesOf(layout, key.stage, *variant);
}

} // namespace GYO::Engine::Render

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Render::ShaderData> {
    static constexpr std::string_view value = "shader";
};
