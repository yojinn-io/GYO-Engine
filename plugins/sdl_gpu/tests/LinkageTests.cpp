// sdl_gpu.linkage (label cpu, v8-arch-gyo2-d3d12-pipeline T1a): every vertex and pixel shader pair sdl_gpu can draw with
// links on Direct3D 12, read from the DXIL the shader tool wrote (the embedded shaders and the tests' shader files),
// no GPU. Direct3D 12 links the stages by register (DxilLinkage.hpp), Vulkan and Metal by location: a pair whose pixel
// shader's inputs DXC packed apart from the vertex shader's outputs fails CreateGraphicsPipelineState with #660 on
// Windows alone. The pairs follow render's ABI: the full-screen vertex stage with each full-screen pass, the 2D one with
// the 2D passes, each 3D vertex stage (render's and a material's own) with each material, with the depth pass (its
// dithered fragment stage too) and with the prepass's normals. A compute shader has no pair.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/render/ShaderAbi.hpp"
#include "engine/render/ShaderData.hpp"

#include "DxilLinkage.hpp"
#include "EmbeddedShaders.hpp"
#include "TestShaders.hpp"

namespace GYO::Plugins::SDLGPU {

namespace {

namespace L = GYO::Plugins::SDLGPU::Linkage;
namespace R = GYO::Engine::Render;
namespace Abi = GYO::Engine::Render::ShaderAbi;

// The embedded shader's name: the HLSL file render's ABI names, without ".hlsl".
std::string_view Embedded(const std::string_view source) {
    constexpr std::string_view kSuffix = ".hlsl";
    REQUIRE(source.ends_with(kSuffix));
    return source.substr(0, source.size() - kSuffix.size());
}

struct Stage final {
    std::string name;
    L::Signatures signatures;
};

// The embedded shader's DXIL signatures; nullopt when this build compiled no DXIL.
std::optional<Stage> EmbeddedStage(const std::string_view name) {
    const EmbeddedShader* shader = FindEmbeddedShader(name);
    REQUIRE_MESSAGE(shader != nullptr, name);
    for (const CompiledShader& compiled : shader->compiled) {
        if (compiled.format != ShaderFormat::Dxil) continue;
        const std::optional<L::Signatures> signatures = L::Read(compiled.code);
        REQUIRE_MESSAGE(signatures.has_value(), name << ": not a DXIL container with both signatures");
        return Stage{std::string(name), *signatures};
    }
    return std::nullopt;
}

// Each variant of this stage of the tests' shader file, with DXIL.
std::vector<Stage> TestStages(const std::string_view name, const R::ShaderStage stage) {
    std::string why;
    const std::shared_ptr<const R::ShaderData> data = TestShaderData(name, &why);
    REQUIRE_MESSAGE(data.get() != nullptr, name << ": " << why);
    std::vector<Stage> stages;
    for (const R::ShaderVariantEntry& variant : data->variants) {
        if (variant.key.stage != stage) continue;
        for (const R::ShaderCode& code : variant.data.code) {
            if (code.format != R::ShaderCodeFormat::Dxil) continue;
            const std::optional<L::Signatures> signatures = L::Read(code.bytes);
            REQUIRE_MESSAGE(signatures.has_value(), name << ": not a DXIL container with both signatures");
            stages.push_back(Stage{std::string(name) + (variant.key.colourSpace == R::ColourSpace::Linear ? " (linear)" : "") + (variant.key.dither ? " (dither)" : ""),
                                   *signatures});
        }
    }
    return stages;
}

// The embedded shaders a pair names (every one must be in some pair).
std::vector<std::string> gPaired;

void AddEmbedded(std::vector<Stage>& stages, const std::initializer_list<std::string_view> sources) {
    for (const std::string_view source : sources) {
        const std::string_view name = Embedded(source);
        gPaired.emplace_back(name);
        if (std::optional<Stage> stage = EmbeddedStage(name)) stages.push_back(std::move(*stage));
    }
}

void AddTests(std::vector<Stage>& stages, const std::initializer_list<std::string_view> names, const R::ShaderStage stage) {
    for (const std::string_view name : names) {
        for (Stage& s : TestStages(name, stage)) stages.push_back(std::move(s));
    }
}

struct Pairs final {
    int checked = 0;
    std::vector<std::string> failures;
};

void Check(Pairs& pairs, const std::vector<Stage>& vertices, const std::vector<Stage>& pixels) {
    for (const Stage& vertex : vertices) {
        for (const Stage& pixel : pixels) {
            ++pairs.checked;
            for (const std::string& problem : L::Problems(vertex.signatures.outputs, pixel.signatures.inputs)) {
                pairs.failures.push_back(vertex.name + " x " + pixel.name + ": " + problem);
            }
        }
    }
}

L::Element E(std::string semantic, const std::uint32_t index, const std::uint32_t reg, const std::uint8_t mask, const std::uint32_t type = 3,
            const std::uint32_t systemValue = 0, const std::uint32_t minPrecision = 0) {
    return L::Element{std::move(semantic), index, reg, mask, type, systemValue, minPrecision};
}

void Put32(std::vector<std::uint8_t>& bytes, const std::size_t at, const std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) bytes[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
}

// A DXIL container with only an ISG1 and an OSG1 of one element each, laid out as DxilLinkage.hpp reads it: every
// field of the two elements a value of its own, so a field read at another's offset reads the wrong value.
std::vector<std::uint8_t> Container(const L::Element& input, const L::Element& output) {
    const auto part = [](const char* fourCc, const L::Element& e, const char* name) {
        // Signature: element count, offset of the first element (8), one 32-byte element, then the name.
        std::vector<std::uint8_t> data(8 + 32);
        Put32(data, 0, 1);
        Put32(data, 4, 8);
        Put32(data, 8 + 0, 0);  // stream
        Put32(data, 8 + 4, static_cast<std::uint32_t>(data.size()));  // name offset
        Put32(data, 8 + 8, e.index);
        Put32(data, 8 + 12, e.systemValue);
        Put32(data, 8 + 16, e.componentType);
        Put32(data, 8 + 20, e.reg);
        data[8 + 24] = e.mask;
        data[8 + 25] = 0x0F;  // read-write mask, not compared
        Put32(data, 8 + 28, e.minPrecision);
        for (const char* c = name; *c != '\0'; ++c) data.push_back(static_cast<std::uint8_t>(*c));
        data.push_back(0);
        std::vector<std::uint8_t> out(8);
        std::memcpy(out.data(), fourCc, 4);
        Put32(out, 4, static_cast<std::uint32_t>(data.size()));
        out.insert(out.end(), data.begin(), data.end());
        return out;
    };
    const std::vector<std::uint8_t> in = part("ISG1", input, "texcoord");
    const std::vector<std::uint8_t> out = part("OSG1", output, "color");
    std::vector<std::uint8_t> bytes(32 + 8);
    std::memcpy(bytes.data(), "DXBC", 4);
    Put32(bytes, 20, 1);  // version
    Put32(bytes, 28, 2);  // part count
    Put32(bytes, 32, static_cast<std::uint32_t>(bytes.size()));
    Put32(bytes, 36, static_cast<std::uint32_t>(bytes.size() + in.size()));
    bytes.insert(bytes.end(), in.begin(), in.end());
    bytes.insert(bytes.end(), out.begin(), out.end());
    Put32(bytes, 24, static_cast<std::uint32_t>(bytes.size()));  // total size
    return bytes;
}

} // namespace

TEST_CASE("sdl_gpu linkage: the signatures are read field by field from a DXIL container") {
    const L::Element input = E("TEXCOORD", 3, 5, 0x6, 2, 7, 4);
    const L::Element output = E("COLOR", 6, 4, 0x9, 1, 8, 10);
    const std::vector<std::uint8_t> bytes = Container(input, output);
    const std::optional<L::Signatures> read = L::Read(bytes);
    REQUIRE_MESSAGE(read.has_value(), "[lk-read] the container is read");
    REQUIRE_MESSAGE((read->inputs.size() == 1 && read->outputs.size() == 1), "[lk-read] one element each");
    CHECK_MESSAGE(read->inputs[0] == input, "[lk-read] input " << L::Describe(read->inputs[0]));
    CHECK_MESSAGE(read->outputs[0] == output, "[lk-read] output " << L::Describe(read->outputs[0]));
    CHECK_MESSAGE(!L::Read(std::span<const std::uint8_t>(bytes.data(), 31)).has_value(), "[lk-read-short] too short for a header");
}

TEST_CASE("sdl_gpu linkage: the comparator refuses each kind of mismatch and passes a linked pair") {
    // A vertex shader's outputs. TEXCOORD0 comes first, so a comparator that matched by semantic index alone would take
    // it for any index 0; COLOR0 is alone of its semantic, so one that matched by semantic alone would take it for COLOR1.
    const std::vector<L::Element> vertex{E("TEXCOORD", 0, 1, 0x3), E("SV_POSITION", 0, 0, 0xF), E("TEXCOORD", 1, 2, 0xF), E("COLOR", 0, 3, 0xF)};
    CHECK_MESSAGE(L::Problems(vertex, {E("SV_POSITION", 0, 0, 0xF), E("TEXCOORD", 0, 1, 0x3), E("TEXCOORD", 1, 2, 0xF), E("COLOR", 0, 3, 0xF)}).empty(),
                  "[lk-linked] every element as written");
    CHECK_MESSAGE(L::Problems(vertex, {E("TEXCOORD", 1, 2, 0x1)}).empty(), "[lk-fewer-components] a mask the vertex's covers");
    CHECK_MESSAGE(L::Problems(vertex, {E("TEXCOORD", 0, 1, 0x3), E("SV_ISFRONTFACE", 0, 3, 0x1, 1)}).empty(),
                  "[lk-pixel-made] a value the pixel shader makes itself");
    // Each refused alone: register (the #660 case: TEXCOORD1 packed to r1 because TEXCOORD0 was dropped), semantic,
    // semantic index, mask, component type, SV_Position's register (SV_Position is no value the pixel shader makes).
    CHECK_MESSAGE(L::Problems(vertex, {E("TEXCOORD", 1, 1, 0xF)}).size() == 1, "[lk-register]");
    CHECK_MESSAGE(L::Problems(vertex, {E("NORMAL", 0, 1, 0x3)}).size() == 1, "[lk-semantic]");
    CHECK_MESSAGE(L::Problems(vertex, {E("COLOR", 1, 3, 0xF)}).size() == 1, "[lk-index]");
    CHECK_MESSAGE(L::Problems(vertex, {E("TEXCOORD", 0, 1, 0x7)}).size() == 1, "[lk-mask]");
    CHECK_MESSAGE(L::Problems(vertex, {E("TEXCOORD", 0, 1, 0x3, 1)}).size() == 1, "[lk-type]");
    CHECK_MESSAGE(L::Problems(vertex, {E("SV_POSITION", 0, 1, 0xF)}).size() == 1, "[lk-position]");
    CHECK_MESSAGE(L::Problems(vertex, {E("TEXCOORD", 0, 1, 0x3, 3, 1)}).size() == 1, "[lk-system-value]");
    CHECK_MESSAGE(L::Problems(vertex, {E("TEXCOORD", 0, 1, 0x3, 3, 0, 2)}).size() == 1, "[lk-precision]");
}

TEST_CASE("sdl_gpu linkage: every pair of render's ABI links on Direct3D 12") {
    using enum R::ShaderStage;
    std::vector<Stage> fullscreenVertex;
    std::vector<Stage> fullscreenPixel;
    std::vector<Stage> vertex2D;
    std::vector<Stage> pixel2D;
    std::vector<Stage> vertex3D;
    std::vector<Stage> material;
    std::vector<Stage> depthVertex;
    std::vector<Stage> depthPixel;
    std::vector<Stage> depthDitherPixel;
    std::vector<Stage> prepassPixel;
    std::vector<Stage> motionVertex;
    std::vector<Stage> motionPixel;
    std::vector<Stage> motionStaticPixel;
    std::vector<Stage> skyVertex;
    std::vector<Stage> skyPixel;
    gPaired.clear();
    AddEmbedded(fullscreenVertex, {Abi::kFullscreenVertexSource});
    AddEmbedded(fullscreenPixel, {Abi::kTonemappingFragmentSource, Abi::kCopyFragmentSource, Abi::kOutputLinearFragmentSource, Abi::kFxaaFragmentSource, Abi::kTaaFragmentSource,
                                  Abi::kBloomDownsampleFragmentSource, Abi::kBloomUpsampleFragmentSource, Abi::kDepthOfFieldGaussianFragmentSource,
                                  Abi::kDepthOfFieldBokehFirstFragmentSource, Abi::kDepthOfFieldBokehSecondFragmentSource,
                                  Abi::kMotionBlurFragmentSource});
    AddTests(fullscreenPixel, {"test_invert", "test_shift", "test_constant", "test_reads_position", "test_depth_equal", "test_motion_bytes", "test_ssao_acos"},
             Fragment);
    AddEmbedded(vertex2D, {Abi::kPass2DVertexSource});
    AddEmbedded(pixel2D, {Abi::kPass2DFragmentSource, Abi::kPass2DLinearFragmentSource});
    AddEmbedded(vertex3D, {Abi::kMesh3DVertexSource, Abi::kParticleBillboardVertexSource, Abi::kParticleVelocityVertexSource, Abi::kTrailVertexSource,
                           Abi::kMesh3DDitherVertexSource});
    AddTests(vertex3D, {"test_material_vertex"}, Vertex);
    AddEmbedded(material, {Abi::kMesh3DFragmentSource, Abi::kMesh3DLinearFragmentSource, Abi::kStandardFragmentSource,
                           Abi::kStandardLinearFragmentSource, Abi::kStandardUnlitFragmentSource, Abi::kStandardUnlitLinearFragmentSource,
                           Abi::kMesh3DDitherFragmentSource, Abi::kMesh3DLinearDitherFragmentSource, Abi::kStandardDitherFragmentSource,
                           Abi::kStandardLinearDitherFragmentSource, Abi::kStandardUnlitDitherFragmentSource,
                           Abi::kStandardUnlitLinearDitherFragmentSource, Abi::kStandardDecalFragmentSource,
                           Abi::kStandardDecalLinearFragmentSource, Abi::kStandardUnlitDecalFragmentSource,
                           Abi::kStandardUnlitDecalLinearFragmentSource, Abi::kScreenTextureFragmentSource,
                           Abi::kScreenTextureLinearFragmentSource, Abi::kScreenTextureDitherFragmentSource,
                           Abi::kScreenTextureLinearDitherFragmentSource});
    AddTests(material,
             {"test_material_tint", "test_material_two", "test_material_swap", "test_material_view", "test_material_vertex", "test_layout",
              "test_view_slot_0", "test_view_slot_1", "test_view_slot_2", "test_view_slot_3", "test_view_slot_4", "test_view_slot_5", "test_reads_colour"},
             Fragment);
    AddEmbedded(depthVertex, {Abi::kDepthVertexSource});
    AddEmbedded(depthPixel, {Abi::kDepthFragmentSource});
    AddEmbedded(depthDitherPixel, {Abi::kDepthDitherFragmentSource});
    AddEmbedded(prepassPixel, {Abi::kPrepassNormalFragmentSource, Abi::kPrepassNormalDitherFragmentSource});
    AddEmbedded(motionVertex, {Abi::kPrepassMotionVertexSource, Abi::kPrepassMotionDitherVertexSource});
    AddEmbedded(motionPixel, {Abi::PrepassMotionFragmentSource(false, false, false), Abi::PrepassMotionFragmentSource(false, false, true),
                              Abi::PrepassMotionFragmentSource(true, false, false), Abi::PrepassMotionFragmentSource(true, false, true)});
    AddEmbedded(motionStaticPixel, {Abi::PrepassMotionFragmentSource(false, true, false), Abi::PrepassMotionFragmentSource(false, true, true),
                                    Abi::PrepassMotionFragmentSource(true, true, false), Abi::PrepassMotionFragmentSource(true, true, true)});
    AddEmbedded(skyVertex, {Abi::kSkyboxVertexSource});
    AddEmbedded(skyPixel, {Abi::kSkyboxFragmentSource, Abi::kSkyboxLinearFragmentSource});
    // Every embedded shader of a graphics pipeline is in some pair: a new one the table leaves out fails here.
    for (const EmbeddedShader& shader : EmbeddedShaders()) {
        if (shader.stage == ShaderStage::Compute) continue;
        CHECK_MESSAGE(std::find(gPaired.begin(), gPaired.end(), shader.name) != gPaired.end(), shader.name << " is in no pair");
    }
    // A depth-only pipeline with a 3D vertex stage takes depth.frag (GPUDevice.cpp), so each 3D vertex stage pairs with it too.
    std::vector<Stage> depthVertices = depthVertex;
    depthVertices.insert(depthVertices.end(), vertex3D.begin(), vertex3D.end());

    Pairs pairs;
    Check(pairs, fullscreenVertex, fullscreenPixel);
    Check(pairs, vertex2D, pixel2D);
    Check(pairs, vertex3D, material);
    Check(pairs, depthVertices, depthPixel);
    // A depth-only pipeline of a draw that crossfades takes depth_dither.frag with a 3D vertex stage (the Engine's dithered
    // one, or a material's own): never with depth.vert.
    Check(pairs, vertex3D, depthDitherPixel);
    // A depth-only pipeline with a normal target takes prepass_normal.frag with the Engine's 3D vertex stage or a
    // material's own (GPUDevice.cpp).
    Check(pairs, vertex3D, prepassPixel);
    // A TAA camera's prepass (GPUDevice.cpp): the Engine's motion vertex stage with the motion fragment stages, a
    // material's own vertex stage with the static ones (Mesh3DVarying alone; the Engine's 3D stages pair with them too).
    Check(pairs, motionVertex, motionPixel);
    Check(pairs, vertex3D, motionStaticPixel);
    // The sky's triangle with its two variants (GPUDevice.cpp's PipelineSkyboxFor).
    Check(pairs, skyVertex, skyPixel);

#if GYO_SDL_GPU_TEST_DXIL
    // Every shader was found with DXIL, so no pair was skipped: 1 x 18 + 1 x 2 + 7 x 52 + 8 x 1 + 7 x 1 + 7 x 2 + 2 x 4
    // + 7 x 4 + 1 x 2 (a material's processed shader has a dithered variant of each).
    CHECK(fullscreenVertex.size() == 1);
    CHECK(fullscreenPixel.size() == 18);
    CHECK(pixel2D.size() == 2);
    CHECK(vertex3D.size() == 7);
    CHECK(material.size() == 52);
    CHECK(depthVertices.size() == 8);
    CHECK(depthDitherPixel.size() == 1);
    CHECK(prepassPixel.size() == 2);
    CHECK(motionVertex.size() == 2);
    CHECK(motionPixel.size() == 4);
    CHECK(motionStaticPixel.size() == 4);
    CHECK(skyPixel.size() == 2);
    CHECK(pairs.checked == 451);
#else
    // No DXIL in this build: none embedded, nothing to read.
    for (const EmbeddedShader& shader : EmbeddedShaders()) {
        for (const CompiledShader& compiled : shader.compiled) CHECK_MESSAGE(compiled.format != ShaderFormat::Dxil, std::string(shader.name));
    }
    CHECK(pairs.checked == 0);
    MESSAGE("this build compiled no DXIL; only the comparator's own case runs");
#endif
    for (const std::string& failure : pairs.failures) FAIL_CHECK(failure);
    CHECK(pairs.failures.empty());
}

} // namespace GYO::Plugins::SDLGPU
