#pragma once

// render's shader file built byte by byte (the layout sdl_gpu's processor writes: ShaderTool.cpp, ShaderFile), for the
// render tests that load one without the processor (render.shader_data, render.extract).

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include "engine/render/ShaderData.hpp"

namespace RenderTest {

namespace R = GYO::Engine::Render;

// The shader's parameters and textures as the file lays them out (ShaderTool.cpp, WriteLayout): every variant's.
struct LayoutBytes {
    std::uint32_t parameterBytes = 16;
    std::vector<R::ShaderParameter> parameters{{"tint", 0, R::ShaderParameterType::Float4}};
    std::vector<std::string> textures{"meshTexture"};
    std::uint32_t viewTextures = 0;
};

// A variant as the file lays it out (ShaderTool.cpp, WriteVariant): its counts but the samplers, and its code.
struct VariantBytes {
    std::uint32_t storageTextures = 0;
    std::uint32_t storageBuffers = 0;
    std::uint32_t uniformBuffers = 1;
    std::vector<std::uint8_t> formats{1};
};

class FileBytes {
public:
    void U8(const std::uint8_t v) { bytes.push_back(static_cast<std::byte>(v)); }
    void U16(const std::uint16_t v) {
        for (int i = 0; i < 2; ++i) U8(static_cast<std::uint8_t>(v >> (8 * i)));
    }
    void U32(const std::uint32_t v) {
        for (int i = 0; i < 4; ++i) U8(static_cast<std::uint8_t>(v >> (8 * i)));
    }
    void String(const std::string& s) {
        U32(static_cast<std::uint32_t>(s.size()));
        for (const char c : s) U8(static_cast<std::uint8_t>(c));
    }
    void Layout(const LayoutBytes& l) {
        U32(l.parameterBytes);
        U32(static_cast<std::uint32_t>(l.parameters.size()));
        for (const R::ShaderParameter& p : l.parameters) {
            String(p.name);
            U32(p.offset);
            U8(static_cast<std::uint8_t>(p.type));
        }
        U32(static_cast<std::uint32_t>(l.textures.size()));
        for (const std::string& t : l.textures) String(t);
        U32(l.viewTextures);
    }
    void Variant(const VariantBytes& v) {
        U32(v.storageTextures);
        U32(v.storageBuffers);
        U32(v.uniformBuffers);
        U32(static_cast<std::uint32_t>(v.formats.size()));
        for (const std::uint8_t f : v.formats) {
            U8(f);
            String("main");
            U32(4);
            for (const std::uint8_t b : std::initializer_list<std::uint8_t>{3, 2, 35, 7}) U8(b);
        }
    }
    std::vector<std::byte> bytes;
};

// A file: magic, version, use, the variants present, the shader's parameters and textures, then each variant.
inline std::vector<std::byte> File(const std::uint8_t use, const LayoutBytes& layout, const VariantBytes* encoded, const VariantBytes* linear,
                                   const std::uint32_t version = 3) {
    FileBytes f;
    for (const char c : std::string("GYOSHADR")) f.U8(static_cast<std::uint8_t>(c));
    f.U32(version);
    f.U8(use);
    f.U8(static_cast<std::uint8_t>((encoded != nullptr ? 1 : 0) | (linear != nullptr ? 2 : 0)));
    f.U16(0);
    f.Layout(layout);
    if (encoded != nullptr) f.Variant(*encoded);
    if (linear != nullptr) f.Variant(*linear);
    return f.bytes;
}

} // namespace RenderTest
