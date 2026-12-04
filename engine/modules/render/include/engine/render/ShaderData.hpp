#pragma once

// A game's shader as the Engine draws with it (render-pipeline declaration 18.3 point 3 and 18.13, Design Invariant
// RD-19): a catalog entry of type "shader" whose HLSL a backend's processor compiled at build time, one fragment shader
// for each variant (the colour space of the target it draws on, ColourSpace), each with the code of this platform's
// formats and what it uses; its reflected parameters and textures (ShaderLayout) are the shader's, one for every
// variant. ShaderLoader reads the processed file; the asset system holds the value (asset type "shader"). RenderShaders
// gives a frame's ids to it (Loaded), a backend makes its GPU shaders from it.
//
// The file, version 3 (render's Data Contract; a processor writes it, ShaderLoader reads it; render-pipeline
// declaration 18.13). Integers little-endian; a string is its u32 byte length and its UTF-8 bytes:
//   "GYOSHADR" | u32 version | u8 use (ShaderUse) | u8 variants (bit 0 encoded, bit 1 linear; not 0) | u16 0
//   u32 parameter bytes (the cbuffer's size)
//   u32 parameter count, each: string name, u32 offset, u8 type (ShaderParameterType)
//   u32 texture count, each: string name (sampler slot order)
//   u32 view textures (the view's textures read after them, a set of bits: ShaderAbi.hpp's kViewTextures; version 3)
//   each variant present, encoded first:
//     u32 storage textures, storage buffers, uniform buffers (its samplers: one for each texture name and view texture)
//     u32 code count (not 0), each: u8 format (ShaderCodeFormat), string entry point, u32 size, bytes
// The values of ShaderUse, ShaderParameterType and ShaderCodeFormat below are the file's.

#include <bit>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/asset/AssetTypeName.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

// What the shader is for, which ABI it follows (ShaderAbi.hpp): a material's fragment stage, or a full-screen pass's.
enum class ShaderUse : std::uint8_t {
    Material = 1,
    Fullscreen = 2,
};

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

// One variant: what it declares besides its samplers (those are the shader's textures' and the view's it reads, one
// each: ResourcesOf) and its code in each format this platform's build compiled.
struct ShaderVariantData final {
    std::uint32_t storageTextures = 0;
    std::uint32_t storageBuffers = 0;
    std::uint32_t uniformBuffers = 0;
    std::vector<ShaderCode> code;

    [[nodiscard]] friend bool operator==(const ShaderVariantData&, const ShaderVariantData&) = default;
};

struct ShaderData final {
    ShaderUse use = ShaderUse::Material;
    ShaderLayout layout;
    // The variant drawn on a target of bytes, and the one drawn on a target of linear light; at least one is present.
    std::optional<ShaderVariantData> encoded;
    std::optional<ShaderVariantData> linear;

    // The variant drawn on a target of this colour space; nullptr when the shader has none of that kind.
    [[nodiscard]] const ShaderVariantData* VariantFor(const ColourSpace space) const noexcept {
        const std::optional<ShaderVariantData>& variant = space == ColourSpace::Linear ? linear : encoded;
        return variant ? &*variant : nullptr;
    }

    // What the variant of this colour space declares (ResourcesOf); nullopt when the shader has none of that kind.
    [[nodiscard]] std::optional<ShaderResourceCounts> ResourcesFor(ColourSpace space) const noexcept;

    [[nodiscard]] friend bool operator==(const ShaderData&, const ShaderData&) = default;
};

// What a variant of a shader of this layout declares, as SDL_GPU's shader creation and ShaderAbi.hpp's rules take it:
// a sampler for each of the layout's textures and each of the view's it reads. ShaderData::ResourcesFor is this for a whole shader; the loader calls
// it before the shader is whole.
[[nodiscard]] inline ShaderResourceCounts ResourcesOf(const ShaderLayout& layout, const ShaderVariantData& variant) noexcept {
    return ShaderResourceCounts{.samplers = static_cast<std::uint32_t>(layout.textures.size()) + ViewTextureCount(layout.viewTextures),
                                .storageTextures = variant.storageTextures,
                                .storageBuffers = variant.storageBuffers,
                                .uniformBuffers = variant.uniformBuffers,
                                .viewTextures = layout.viewTextures};
}

inline std::optional<ShaderResourceCounts> ShaderData::ResourcesFor(const ColourSpace space) const noexcept {
    const ShaderVariantData* variant = VariantFor(space);
    if (variant == nullptr) return std::nullopt;
    return ResourcesOf(layout, *variant);
}

} // namespace GYO::Engine::Render

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Render::ShaderData> {
    static constexpr std::string_view value = "shader";
};
