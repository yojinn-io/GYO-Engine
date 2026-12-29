// sdl_gpu without a GPU (docs/architecture/target/v2/sdl.zh-Hant.md, "sdl_gpu"): the startup error without a window
// and the embedded shaders against render's shader ABI (RD-4). Tags "[sg-...]" and "[g3-...]" are the mutants'
// expectations.
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/ShaderData.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "plugins/sdl_gpu/SDLGPUPlugin.hpp"

#include "EmbeddedShaders.hpp"
#include "GPUDevice.hpp"
#include "PresentModes.hpp"
#include "TestShaders.hpp"
#include "Validation.hpp"

// The whole file is in the Plugin's namespace (naming N17: a unit opens only its own root, aliases included).
namespace GYO::Plugins::SDLGPU {

namespace O = GYO::Engine::Orchestration;
namespace Abi = GYO::Engine::Render::ShaderAbi;
namespace G = GYO::Plugins::SDLGPU;

namespace {

O::RegisterRow Row(std::string name, O::UnitKind kind, bool library, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = kind;
    row.libraryOnly = library;
    row.defaultOn = kind == O::UnitKind::Module;
    row.depends = std::move(depends);
    return row;
}

} // namespace

TEST_CASE("sdl_gpu startup: without sdl_window there is no window to draw to (SDL-E2)") {
    O::RegisteredUnits units;
    units.rows.push_back(Row("render", O::UnitKind::Module, true));
    units.rows.push_back(Row("render_world", O::UnitKind::Module, false, {"render"}));
    units.modules.push_back({"render_world", std::make_unique<GYO::Engine::RenderWorld::RenderWorldModule>()});
    units.rows.push_back(Row("sdl", O::UnitKind::Plugin, true));
    units.rows.push_back(Row("sdl_gpu", O::UnitKind::Plugin, false, {"sdl", "render", "render_world"}));
    units.plugins.push_back({"sdl_gpu", std::make_unique<G::SDLGPUPlugin>()});
    O::ProductDescription d;
    d.name = "draws";
    O::WorldDescription w;
    w.name = "Render";
    d.worlds.push_back(std::move(w));
    auto built = O::Product::Build(std::move(d), std::move(units));
    REQUIRE_MESSAGE(!built, "[sg-e2-refused] no Product without a window");
    bool reported = false;
    for (const auto& error : built.error().unitErrors) reported = reported || error.code == "SDL-E2";
    CHECK_MESSAGE(reported, "[sg-e2-code] sdl_gpu reports SDL-E2");
}

TEST_CASE("sdl_gpu shaders: the 2D pass's shaders use what render's ABI says, in every embedded format") {
    const G::EmbeddedShader* vertex = G::FindEmbeddedShader("pass2d.vert");
    const G::EmbeddedShader* fragment = G::FindEmbeddedShader("pass2d.frag");
    REQUIRE(vertex != nullptr);
    REQUIRE(fragment != nullptr);
    CHECK_MESSAGE(vertex->stage == G::ShaderStage::Vertex, "[sg-abi-vertex-stage] the vertex shader is a vertex stage");
    CHECK_MESSAGE(fragment->stage == G::ShaderStage::Fragment, "[sg-abi-fragment-stage] the fragment shader is a fragment stage");
    CHECK_MESSAGE(vertex->resources.uniformBuffers == Abi::kPass2DVertexUniformBuffers, "[sg-abi-vertex-uniforms] one vertex uniform buffer");
    CHECK_MESSAGE(vertex->resources.samplers == Abi::kPass2DVertexSamplers, "[sg-abi-vertex-samplers] no vertex sampler");
    CHECK_MESSAGE(fragment->resources.samplers == Abi::kPass2DFragmentSamplers, "[sg-abi-fragment-samplers] one fragment sampler");
    CHECK_MESSAGE(fragment->resources.uniformBuffers == Abi::kPass2DFragmentUniformBuffers, "[sg-abi-fragment-uniforms] no fragment uniform");
    for (const G::EmbeddedShader* shader : {vertex, fragment}) {
        CHECK_MESSAGE(shader->resources.storageTextures == 0, "[sg-abi-no-storage] no storage textures");
        CHECK_MESSAGE(shader->resources.storageBuffers == 0, "[sg-abi-no-storage] no storage buffers");
        REQUIRE_MESSAGE(!shader->compiled.empty(), "[sg-compiled] at least one format is embedded");
        for (const G::CompiledShader& compiled : shader->compiled) {
            CHECK_MESSAGE(!compiled.code.empty(), "[sg-compiled-code] each format has code");
            CHECK_MESSAGE(compiled.entryPoint == (compiled.format == G::ShaderFormat::Metallib ? "main0" : "main"),
                          "[sg-entry] the entry point of the format (SPIRV-Cross renames main in Metal)");
        }
    }
}

TEST_CASE("sdl_gpu shaders: the 3D pass's shaders use what render's ABI says, in every embedded format") {
    const G::EmbeddedShader* vertex = G::FindEmbeddedShader("mesh3d.vert");
    const G::EmbeddedShader* fragment = G::FindEmbeddedShader("mesh3d.frag");
    REQUIRE_MESSAGE(vertex != nullptr, "[g3-abi-embedded] the 3D vertex shader is embedded");
    REQUIRE_MESSAGE(fragment != nullptr, "[g3-abi-embedded] the 3D fragment shader is embedded");
    CHECK_MESSAGE(vertex->stage == G::ShaderStage::Vertex, "[g3-abi-vertex-stage] the vertex shader is a vertex stage");
    CHECK_MESSAGE(fragment->stage == G::ShaderStage::Fragment, "[g3-abi-fragment-stage] the fragment shader is a fragment stage");
    CHECK_MESSAGE(vertex->resources.uniformBuffers == Abi::kMesh3DVertexUniformBuffers, "[g3-abi-vertex-uniforms] one vertex uniform buffer");
    CHECK_MESSAGE(vertex->resources.samplers == Abi::kMesh3DVertexSamplers, "[g3-abi-vertex-samplers] no vertex sampler");
    CHECK_MESSAGE(fragment->resources.samplers == Abi::kMesh3DFragmentSamplers, "[g3-abi-fragment-samplers] one fragment sampler");
    CHECK_MESSAGE(fragment->resources.uniformBuffers == Abi::kMesh3DFragmentUniformBuffers,
                  "[g3-abi-fragment-uniforms] no fragment uniform buffer (the colour comes with the instance)");
    for (const G::EmbeddedShader* shader : {vertex, fragment}) {
        CHECK_MESSAGE(shader->resources.storageTextures == 0, "[g3-abi-no-storage] no storage textures");
        CHECK_MESSAGE(shader->resources.storageBuffers == 0, "[g3-abi-no-storage] no storage buffers");
        REQUIRE_MESSAGE(!shader->compiled.empty(), "[g3-abi-compiled] at least one format is embedded");
        for (const G::CompiledShader& compiled : shader->compiled) {
            CHECK_MESSAGE(!compiled.code.empty(), "[g3-abi-compiled-code] each format has code");
            CHECK_MESSAGE(compiled.entryPoint == (compiled.format == G::ShaderFormat::Metallib ? "main0" : "main"),
                          "[g3-abi-entry] the entry point of the format (SPIRV-Cross renames main in Metal)");
        }
    }
}

TEST_CASE("sdl_gpu shaders: the depth-only and full-screen passes' built-in shaders use what render's ABI says") {
    const G::EmbeddedShader* depthVertex = G::FindEmbeddedShader("depth.vert");
    const G::EmbeddedShader* depthFragment = G::FindEmbeddedShader("depth.frag");
    const G::EmbeddedShader* fullscreen = G::FindEmbeddedShader("fullscreen.vert");
    REQUIRE_MESSAGE((depthVertex != nullptr && depthFragment != nullptr && fullscreen != nullptr), "[sg-phase-embedded] they are embedded");
    CHECK_MESSAGE((depthVertex->stage == G::ShaderStage::Vertex && depthFragment->stage == G::ShaderStage::Fragment &&
                   fullscreen->stage == G::ShaderStage::Vertex),
                  "[sg-phase-stages] each shader's stage");
    CHECK_MESSAGE((depthVertex->resources.uniformBuffers == Abi::kDepthVertexUniformBuffers && depthVertex->resources.samplers == Abi::kDepthVertexSamplers),
                  "[sg-phase-depth-vertex] the depth-only vertex stage takes the 3D pass's view uniform, no sampler");
    CHECK_MESSAGE((depthFragment->resources.uniformBuffers == Abi::kDepthFragmentUniformBuffers &&
                   depthFragment->resources.samplers == Abi::kDepthFragmentSamplers),
                  "[sg-phase-depth-fragment] the depth-only fragment stage uses nothing");
    CHECK_MESSAGE((fullscreen->resources.uniformBuffers == Abi::kFullscreenVertexUniformBuffers &&
                   fullscreen->resources.samplers == Abi::kFullscreenVertexSamplers),
                  "[sg-phase-fullscreen-vertex] the full-screen vertex stage uses nothing");
    for (const G::EmbeddedShader* shader : {depthVertex, depthFragment, fullscreen}) {
        CHECK_MESSAGE((shader->resources.storageTextures == 0 && shader->resources.storageBuffers == 0), "[sg-phase-no-storage]");
        CHECK_MESSAGE(!shader->compiled.empty(), "[sg-phase-compiled] at least one format is embedded");
    }
}

TEST_CASE("sdl_gpu shaders: the tonemapping pass's and the linear target's 2D and 3D built-in shaders use what render's ABI says") {
    const G::EmbeddedShader* tonemapping = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kTonemappingFragmentSource)));
    const G::EmbeddedShader* linear2d = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kPass2DLinearFragmentSource)));
    const G::EmbeddedShader* linear3d = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kMesh3DLinearFragmentSource)));
    REQUIRE_MESSAGE((tonemapping != nullptr && linear2d != nullptr && linear3d != nullptr), "[sg-hdr-embedded] they are embedded");
    CHECK_MESSAGE((tonemapping->stage == G::ShaderStage::Fragment && linear2d->stage == G::ShaderStage::Fragment &&
                   linear3d->stage == G::ShaderStage::Fragment),
                  "[sg-hdr-stages] fragment stages");
    CHECK_MESSAGE((tonemapping->resources.samplers == Abi::kTonemappingInputs && tonemapping->resources.uniformBuffers == 1),
                  "[sg-hdr-tonemapping] one input (the picture) and its parameters");
    for (const G::EmbeddedShader* shader : {linear2d, linear3d}) {
        CHECK_MESSAGE((shader->resources.samplers == Abi::kLinearFragmentSamplers && shader->resources.uniformBuffers == Abi::kLinearFragmentUniformBuffers),
                      "[sg-hdr-linear] the draw's texture and the linear colour uniform");
    }
    for (const G::EmbeddedShader* shader : {tonemapping, linear2d, linear3d}) {
        CHECK_MESSAGE((shader->resources.storageTextures == 0 && shader->resources.storageBuffers == 0), "[sg-hdr-no-storage]");
        CHECK_MESSAGE(!shader->compiled.empty(), "[sg-hdr-compiled] at least one format is embedded");
    }
}

TEST_CASE("sdl_gpu shaders: the bloom passes' built-in shaders use what render's ABI says") {
    const G::EmbeddedShader* down = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kBloomDownsampleFragmentSource)));
    const G::EmbeddedShader* up = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kBloomUpsampleFragmentSource)));
    REQUIRE_MESSAGE((down != nullptr && up != nullptr), "[sg-bloom-embedded] they are embedded");
    CHECK_MESSAGE((down->resources.samplers == Abi::kBloomDownsampleInputs && up->resources.samplers == Abi::kBloomUpsampleInputs),
                  "[sg-bloom-inputs] one input each");
    for (const G::EmbeddedShader* shader : {down, up}) {
        CHECK_MESSAGE(shader->stage == G::ShaderStage::Fragment, "[sg-bloom-stages] fragment stages");
        CHECK_MESSAGE(shader->resources.uniformBuffers == 1, "[sg-bloom-parameters] their parameters");
        CHECK_MESSAGE((shader->resources.storageTextures == 0 && shader->resources.storageBuffers == 0), "[sg-bloom-no-storage]");
        CHECK_MESSAGE(!shader->compiled.empty(), "[sg-bloom-compiled] at least one format is embedded");
    }
}

TEST_CASE("sdl_gpu shaders: the depth of field passes' built-in shaders use what render's ABI says") {
    struct Expected {
        std::string_view source;
        std::uint32_t inputs;
    };
    for (const Expected& e : {Expected{Abi::kDepthOfFieldGaussianFragmentSource, Abi::kDepthOfFieldGaussianInputs},
                              Expected{Abi::kDepthOfFieldBokehFirstFragmentSource, Abi::kDepthOfFieldBokehFirstInputs},
                              Expected{Abi::kDepthOfFieldBokehSecondFragmentSource, Abi::kDepthOfFieldBokehSecondInputs}}) {
        const G::EmbeddedShader* shader = G::FindEmbeddedShader(std::string(Abi::ShaderName(e.source)));
        REQUIRE_MESSAGE(shader != nullptr, "[sg-dof-embedded] " << e.source << " is embedded");
        const G::ShaderResources& r = shader->resources;
        CHECK_MESSAGE((shader->stage == G::ShaderStage::Fragment && r.samplers == e.inputs && r.uniformBuffers == 1),
                      "[sg-dof-abi] " << e.source << ": a fragment stage, a sampler per input, its parameters");
        CHECK_MESSAGE((r.storageTextures == 0 && r.storageBuffers == 0 && r.viewTextures == 0), "[sg-dof-no-storage] " << e.source);
        CHECK_MESSAGE(!shader->compiled.empty(), "[sg-dof-compiled] at least one format is embedded");
    }
}

TEST_CASE("sdl_gpu shaders: the motion blur pass's built-in shader uses what render's ABI says") {
    const G::EmbeddedShader* shader = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kMotionBlurFragmentSource)));
    REQUIRE_MESSAGE(shader != nullptr, "[sg-motion-blur-embedded] motion_blur.frag is embedded");
    const G::ShaderResources& r = shader->resources;
    CHECK_MESSAGE((shader->stage == G::ShaderStage::Fragment && r.samplers == Abi::kMotionBlurInputs && r.uniformBuffers == 1),
                  "[sg-motion-blur-abi] a fragment stage, a sampler per input (picture, motion, depth), its parameters");
    CHECK_MESSAGE((r.storageTextures == 0 && r.storageBuffers == 0 && r.viewTextures == 0 && !shader->compiled.empty()),
                  "[sg-motion-blur-compiled] no storage; at least one format is embedded");
}

TEST_CASE("sdl_gpu shaders: the copy and FXAA passes' built-in shaders use what render's ABI says") {
    const G::EmbeddedShader* copy = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kCopyFragmentSource)));
    const G::EmbeddedShader* fxaa = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kFxaaFragmentSource)));
    REQUIRE_MESSAGE((copy != nullptr && fxaa != nullptr), "[sg-aa-embedded] they are embedded");
    CHECK_MESSAGE((copy->stage == G::ShaderStage::Fragment && fxaa->stage == G::ShaderStage::Fragment), "[sg-aa-stages] fragment stages");
    CHECK_MESSAGE((copy->resources.samplers == Abi::kCopyInputs && copy->resources.uniformBuffers == 0), "[sg-aa-copy] one input (the picture), no parameters");
    CHECK_MESSAGE((fxaa->resources.samplers == Abi::kFxaaInputs && fxaa->resources.uniformBuffers == 1), "[sg-aa-fxaa] one input (the picture) and its parameters");
    for (const G::EmbeddedShader* shader : {copy, fxaa}) {
        CHECK_MESSAGE((shader->resources.storageTextures == 0 && shader->resources.storageBuffers == 0), "[sg-aa-no-storage]");
        CHECK_MESSAGE(!shader->compiled.empty(), "[sg-aa-compiled] at least one format is embedded");
    }
}

TEST_CASE("sdl_gpu shaders: the prepass's normal stage and SSAO's compute shaders use what render's ABI says; their thread groups its group sizes") {
    const G::EmbeddedShader* normals = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kPrepassNormalFragmentSource)));
    const G::EmbeddedShader* chain = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kSsaoPreprocessDepthSource)));
    const G::EmbeddedShader* ssao = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kSsaoSource)));
    const G::EmbeddedShader* denoise = G::FindEmbeddedShader(std::string(Abi::ShaderName(Abi::kSsaoSpatialDenoiseSource)));
    REQUIRE_MESSAGE((normals != nullptr && chain != nullptr && ssao != nullptr && denoise != nullptr), "[sg-ssao-embedded] they are embedded");
    CHECK_MESSAGE((normals->stage == G::ShaderStage::Fragment && normals->resources.samplers == 0 && normals->resources.uniformBuffers == 0 &&
                   normals->resources.storageBuffers == 0),
                  "[sg-ssao-normals] the prepass's normal stage reads nothing");
    struct Expected {
        const G::EmbeddedShader* shader;
        std::uint32_t inputs;
        std::uint32_t outputs;
    };
    for (const Expected& e : {Expected{chain, 1, Abi::kSsaoDepthLevels}, Expected{ssao, 2, 2}, Expected{denoise, 2, 1}}) {
        const G::ShaderResources& r = e.shader->resources;
        CHECK_MESSAGE((e.shader->stage == G::ShaderStage::Compute && r.samplers == e.inputs && r.readWriteStorageTextures == e.outputs &&
                       r.uniformBuffers == 1 && r.storageTextures == 0 && r.storageBuffers == 0 && r.readWriteStorageBuffers == 0),
                      "[sg-ssao-compute] " << e.shader->name << ": a sampler per input, a storage texture per output, the parameters");
        CHECK_MESSAGE(!e.shader->compiled.empty(), "[sg-ssao-compiled] at least one format is embedded");
    }
    CHECK_MESSAGE((chain->resources.threadsX * 2 == Abi::kSsaoDepthGroupPixels && chain->resources.threadsY * 2 == Abi::kSsaoDepthGroupPixels &&
                   ssao->resources.threadsX == Abi::kSsaoGroupPixels && denoise->resources.threadsY == Abi::kSsaoGroupPixels && chain->resources.threadsZ == 1),
                  "[sg-ssao-groups] the depth pass's thread does 2 x 2 pixels of a 16 x 16 group; the others' groups are 8 x 8");
}

TEST_CASE("sdl_gpu shaders: the crossfade's dithered shaders use what their plain ones do, the vertex stage the visibility ranges besides (F2-T4)") {
    // F declaration 2.4 F2-T4, Design Invariants RD-4 and RD-16.
    namespace R = GYO::Engine::Render;
    const auto find = [](const std::string_view source) { return G::FindEmbeddedShader(std::string(Abi::ShaderName(source))); };
    struct Pair {
        std::string_view plain;
        std::string_view dithered;
    };
    for (const Pair& pair : {Pair{Abi::kMesh3DVertexSource, Abi::kMesh3DDitherVertexSource}, Pair{Abi::kMesh3DFragmentSource, Abi::kMesh3DDitherFragmentSource},
                             Pair{Abi::kMesh3DLinearFragmentSource, Abi::kMesh3DLinearDitherFragmentSource},
                             Pair{Abi::kStandardFragmentSource, Abi::kStandardDitherFragmentSource},
                             Pair{Abi::kStandardLinearFragmentSource, Abi::kStandardLinearDitherFragmentSource},
                             Pair{Abi::kStandardUnlitFragmentSource, Abi::kStandardUnlitDitherFragmentSource},
                             Pair{Abi::kStandardUnlitLinearFragmentSource, Abi::kStandardUnlitLinearDitherFragmentSource},
                             Pair{Abi::kScreenTextureFragmentSource, Abi::kScreenTextureDitherFragmentSource},
                             Pair{Abi::kScreenTextureLinearFragmentSource, Abi::kScreenTextureLinearDitherFragmentSource},
                             Pair{Abi::kDepthFragmentSource, Abi::kDepthDitherFragmentSource},
                             Pair{Abi::kPrepassNormalFragmentSource, Abi::kPrepassNormalDitherFragmentSource}}) {
        const G::EmbeddedShader* plain = find(pair.plain);
        const G::EmbeddedShader* dithered = find(pair.dithered);
        REQUIRE_MESSAGE((plain != nullptr && dithered != nullptr), "[lf-abi-embedded] " << pair.dithered << " is embedded");
        CHECK_MESSAGE(dithered->stage == plain->stage, "[lf-abi-stage] " << pair.dithered << ": its plain one's stage");
        const bool vertex = plain->stage == G::ShaderStage::Vertex;
        CHECK_MESSAGE(dithered->resources.storageBuffers == plain->resources.storageBuffers + (vertex ? 1U : 0U),
                      "[lf-abi-ranges] " << pair.dithered << ": the dithered vertex stage reads the visibility ranges besides, a fragment stage nothing more");
        if (vertex) CHECK_MESSAGE(plain->resources.storageBuffers == 0, "[lf-abi-ranges] the plain vertex stage reads no range");
        CHECK_MESSAGE((dithered->resources.samplers == plain->resources.samplers && dithered->resources.uniformBuffers == plain->resources.uniformBuffers &&
                       dithered->resources.storageTextures == plain->resources.storageTextures),
                      "[lf-abi-same] " << pair.dithered << ": otherwise its plain one's resources");
        CHECK_MESSAGE(!dithered->compiled.empty(), "[lf-abi-compiled] at least one format is embedded");
    }
    // A material's shader processed as a game's: each colour space's variant dithered too, laid out alike.
    std::string why;
    const std::shared_ptr<const R::ShaderData> data = G::TestShaderData("test_material_tint", &why);
    REQUIRE_MESSAGE(data.get() != nullptr, why);
    for (const R::ColourSpace space : {R::ColourSpace::Encoded, R::ColourSpace::Linear}) {
        const std::optional<R::ShaderResourceCounts> plain = data->ResourcesFor(R::FragmentKey(space));
        const std::optional<R::ShaderResourceCounts> dithered = data->ResourcesFor(R::FragmentKey(space, true));
        REQUIRE_MESSAGE(dithered.has_value(), "[lf-processed-dither] the processor compiles a material's dithered variant");
        CHECK_MESSAGE((plain.has_value() && dithered->samplers == plain->samplers && dithered->uniformBuffers == plain->uniformBuffers &&
                       dithered->storageBuffers == plain->storageBuffers),
                      "[lf-processed-same] laid out as the plain one");
    }
}

TEST_CASE("sdl_gpu present: render's PresentMode falls back along Bevy's chain to what the window supports") {
    using PM = GYO::Engine::Render::PresentMode;
    using SM = G::SwapchainPresentMode;
    for (const bool immediate : {false, true}) {
        for (const bool mailbox : {false, true}) {
            CHECK_MESSAGE(G::ChoosePresentMode(PM::AutoVsync, immediate, mailbox) == SM::Vsync, "[sg-present-vsync] VSync on is VSYNC, always");
        }
    }
    CHECK_MESSAGE(G::ChoosePresentMode(PM::AutoNoVsync, true, true) == SM::Immediate, "[sg-present-immediate-first] VSync off: IMMEDIATE first");
    CHECK_MESSAGE(G::ChoosePresentMode(PM::AutoNoVsync, true, false) == SM::Immediate, "[sg-present-immediate] IMMEDIATE without MAILBOX");
    CHECK_MESSAGE(G::ChoosePresentMode(PM::AutoNoVsync, false, true) == SM::Mailbox, "[sg-present-mailbox] then MAILBOX");
    CHECK_MESSAGE(G::ChoosePresentMode(PM::AutoNoVsync, false, false) == SM::Vsync, "[sg-present-last-vsync] then VSYNC");
}

TEST_CASE("sdl_gpu validation: the option when given, else GYO_GPU_VALIDATION") {
    for (const bool asked : {false, true}) {
        for (const char* const environment : {static_cast<const char*>(nullptr), "", "0", "1"}) {
            CHECK_MESSAGE(G::ValidationFrom(asked, environment) == asked, "[sg-validation-given] a given option is kept");
        }
    }
    const std::optional<bool> unset;
    CHECK_MESSAGE(!G::ValidationFrom(unset, nullptr), "[sg-validation-unset] neither: off");
    CHECK_MESSAGE(!G::ValidationFrom(unset, ""), "[sg-validation-empty] empty: off");
    CHECK_MESSAGE(!G::ValidationFrom(unset, "0"), "[sg-validation-zero] \"0\": off");
    CHECK_MESSAGE(G::ValidationFrom(unset, "1"), "[sg-validation-one] \"1\": on");
    CHECK_MESSAGE(G::ValidationFrom(unset, "true"), "[sg-validation-other] any other value: on");
    CHECK_MESSAGE(G::ValidationFrom(unset, "00"), "[sg-validation-not-zero] only \"0\" is off");
}

// The adapter reads the variable through SDL (GPUDevice::ValidationWith). Skipped in other runs: they need the variable
// set (ctest sdl_gpu.validation_on and sdl_gpu.validation_off set it and run them with --no-skip).
TEST_CASE("sdl_gpu validation_on: GYO_GPU_VALIDATION=1 turns it on where the option is unset" * doctest::skip()) {
    CHECK_MESSAGE(G::GPUDevice::ValidationWith(std::nullopt), "[sg-validation-env-on] the variable turns it on");
    CHECK_MESSAGE(!G::GPUDevice::ValidationWith(false), "[sg-validation-env-on-given] a given false is kept");
}

TEST_CASE("sdl_gpu validation_off: GYO_GPU_VALIDATION=0 leaves it off where the option is unset" * doctest::skip()) {
    CHECK_MESSAGE(!G::GPUDevice::ValidationWith(std::nullopt), "[sg-validation-env-off] the variable leaves it off");
    CHECK_MESSAGE(G::GPUDevice::ValidationWith(true), "[sg-validation-env-off-given] a given true is kept");
}

} // namespace GYO::Plugins::SDLGPU
