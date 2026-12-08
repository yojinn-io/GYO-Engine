#pragma once

// Direct3D 12's linkage of a vertex and a pixel shader, as the tests check it (v8-arch-gyo2-d3d12-pipeline, T1):
// CreateGraphicsPipelineState refuses a pair (#660 SHADER_LINKAGE_REGISTERINDEX and its kin) unless every input element
// of the pixel shader that the pixel shader does not make itself is an output element of the vertex shader with the
// same semantic, semantic index, register, system value, component type and minimum precision, and a mask that covers
// the input's. Not compared: the never-written and always-read masks (#660's NEVERWRITTEN_ALWAYSREADS kin; both
// stages come from SPIRV-Cross here). The elements are read from the DXIL container's input and output signatures
// (ISG1, OSG1). Plain C++, no SDL: the shader tool's output is bytes.

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace GYO::Plugins::SDLGPU::Linkage {

struct Element final {
    std::string semantic;  // upper case
    std::uint32_t index = 0;
    std::uint32_t reg = 0;
    std::uint8_t mask = 0;
    std::uint32_t componentType = 0;
    std::uint32_t systemValue = 0;
    std::uint32_t minPrecision = 0;

    friend bool operator==(const Element&, const Element&) = default;
};

struct Signatures final {
    std::vector<Element> inputs;   // ISG1
    std::vector<Element> outputs;  // OSG1
};

// The system values a pixel shader makes itself, so no vertex shader writes them: a closed list. SV_Position is not
// one of them (a pixel shader reads it from the vertex shader's output).
inline constexpr std::array<std::string_view, 5> kPixelGenerated{"SV_ISFRONTFACE", "SV_SAMPLEINDEX", "SV_PRIMITIVEID", "SV_COVERAGE",
                                                                 "SV_INNERCOVERAGE"};

inline std::uint32_t U32(const std::span<const std::uint8_t> bytes, const std::size_t at) {
    std::uint32_t value = 0;
    std::memcpy(&value, bytes.data() + at, sizeof(value));
    return value;
}

// The container's ISG1 and OSG1 (DXBC header: the part count at 28, the part offsets after it; each part: four
// characters, its size, then the signature: element count, offset of the first element; each element 32 bytes:
// stream, name offset, semantic index, system value, component type, register, mask, read-write mask, pad, minimum
// precision). nullopt when bytes is not such a container.
inline std::optional<Signatures> Read(const std::span<const std::uint8_t> bytes) {
    if (bytes.size() < 32 || std::memcmp(bytes.data(), "DXBC", 4) != 0) return std::nullopt;
    const std::uint32_t parts = U32(bytes, 28);
    if (32 + std::size_t{parts} * 4 > bytes.size()) return std::nullopt;
    Signatures signatures;
    bool input = false;
    bool output = false;
    for (std::uint32_t part = 0; part < parts; ++part) {
        const std::uint32_t at = U32(bytes, 32 + std::size_t{part} * 4);
        if (std::size_t{at} + 16 > bytes.size()) return std::nullopt;
        const bool isInput = std::memcmp(bytes.data() + at, "ISG1", 4) == 0;
        const bool isOutput = std::memcmp(bytes.data() + at, "OSG1", 4) == 0;
        if (!isInput && !isOutput) continue;
        const std::size_t base = std::size_t{at} + 8;
        const std::uint32_t count = U32(bytes, base);
        const std::uint32_t first = U32(bytes, base + 4);
        std::vector<Element>& elements = isInput ? signatures.inputs : signatures.outputs;
        for (std::uint32_t e = 0; e < count; ++e) {
            const std::size_t element = base + first + std::size_t{e} * 32;
            if (element + 32 > bytes.size()) return std::nullopt;
            const std::uint32_t name = U32(bytes, element + 4);
            if (base + name >= bytes.size()) return std::nullopt;
            const auto text = bytes.begin() + static_cast<std::ptrdiff_t>(base + name);
            std::string semantic(text, std::find(text, bytes.end(), std::uint8_t{0}));
            std::transform(semantic.begin(), semantic.end(), semantic.begin(), [](const unsigned char c) { return static_cast<char>(std::toupper(c)); });
            elements.push_back(Element{std::move(semantic), U32(bytes, element + 8), U32(bytes, element + 20), bytes[element + 24],
                                       U32(bytes, element + 16), U32(bytes, element + 12), U32(bytes, element + 28)});
        }
        (isInput ? input : output) = true;
    }
    if (!input || !output) return std::nullopt;
    return signatures;
}

inline std::string Describe(const Element& e) {
    return e.semantic + std::to_string(e.index) + " r" + std::to_string(e.reg) + " mask " + std::to_string(e.mask) + " type " +
           std::to_string(e.componentType) + " sv " + std::to_string(e.systemValue) + " precision " + std::to_string(e.minPrecision);
}

// What keeps the pair from linking, one line each; empty when it links.
inline std::vector<std::string> Problems(const std::vector<Element>& vertexOutputs, const std::vector<Element>& pixelInputs) {
    std::vector<std::string> problems;
    for (const Element& in : pixelInputs) {
        if (std::find(kPixelGenerated.begin(), kPixelGenerated.end(), in.semantic) != kPixelGenerated.end()) continue;
        const auto out = std::find_if(vertexOutputs.begin(), vertexOutputs.end(),
                                      [&](const Element& o) { return o.semantic == in.semantic && o.index == in.index; });
        if (out == vertexOutputs.end()) {
            problems.push_back(in.semantic + std::to_string(in.index) + ": not written by the vertex shader");
        } else if (out->reg != in.reg || (in.mask & ~out->mask) != 0 || out->componentType != in.componentType ||
                   out->systemValue != in.systemValue || out->minPrecision != in.minPrecision) {
            problems.push_back("pixel " + Describe(in) + ", vertex " + Describe(*out));
        }
    }
    return problems;
}

} // namespace GYO::Plugins::SDLGPU::Linkage
