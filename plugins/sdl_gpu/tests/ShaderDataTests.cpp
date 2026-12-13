// render's ShaderLoader against what sdl_gpu's shader processor writes (render-pipeline declaration 18.3 points 2 and 3;
// label cpu, ctest sdl_gpu.shader_data): the Tool writes the file and the Engine reads it, and only the file passes
// between them (AGENTS §1.7), so this is the test that keeps the two in line. The files are the tests' own shaders,
// processed at build time with the command sdl_gpu registers (tests/CMakeLists.txt). Tags "[gs-...]" are the mutants'
// expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "engine/asset/LoadContext.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/ShaderLoader.hpp"

#include "TestShaders.hpp"

namespace GYO::Plugins::SDLGPU {

namespace G = GYO::Plugins::SDLGPU;
namespace R = GYO::Engine::Render;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

constexpr R::ShaderVariantKey kEncoded = R::FragmentKey(R::ColourSpace::Encoded);
constexpr R::ShaderVariantKey kLinear = R::FragmentKey(R::ColourSpace::Linear);

bool HasCode(const R::ShaderVariantData& variant) {
    if (variant.code.empty()) return false;
    for (const R::ShaderCode& code : variant.code) {
        if (code.bytes.empty() || code.entryPoint.empty()) return false;
    }
    return true;
}

} // namespace

TEST_CASE("sdl_gpu shader data: a material's two variants come with their parameters, textures and counts") {
    std::string why;
    const std::shared_ptr<const R::ShaderData> tint = G::TestShaderData("test_material_tint", &why);
    REQUIRE_MESSAGE(tint.get() != nullptr, why);
    CHECK_MESSAGE(tint->use == R::ShaderUse::Material, "[gs-use] the settings' use");
    REQUIRE_MESSAGE((tint->VariantFor(kEncoded) && tint->VariantFor(kLinear)), "[gs-variants] both variants the settings ask for");
    const std::vector<R::ShaderParameter> parameters{{"tint", 0, R::ShaderParameterType::Float4}};
    CHECK_MESSAGE((tint->layout.parameters == parameters && tint->layout.parameterBytes == 16), "[gs-parameters] the cbuffer's member, offset, type and size");
    CHECK_MESSAGE(tint->layout.textures == std::vector<std::string>{"meshTexture"}, "[gs-textures] the texture's name");
    for (const R::ShaderVariantData* variant : {tint->VariantFor(kEncoded), tint->VariantFor(kLinear)}) CHECK_MESSAGE(HasCode(*variant), "[gs-code] code in this build's formats");
    CHECK_MESSAGE((tint->ResourcesFor(kEncoded) == R::ShaderResourceCounts{1, 0, 0, 1} &&
                   tint->ResourcesFor(kLinear) == R::ShaderResourceCounts{1, 0, 0, 2}),
                  "[gs-counts] the linear variant declares the linear colour uniform besides the parameters'");
    const std::shared_ptr<const R::ShaderData> two = G::TestShaderData("test_material_two", &why);
    REQUIRE_MESSAGE(two.get() != nullptr, why);
    CHECK_MESSAGE((two->layout.textures == std::vector<std::string>{"meshTexture", "secondTexture"} && two->layout.parameters.empty() && two->layout.parameterBytes == 0),
                  "[gs-textures] two textures in sampler order, no parameters");
    const std::shared_ptr<const R::ShaderData> view = G::TestShaderData("test_material_view", &why);
    REQUIRE_MESSAGE(view.get() != nullptr, why);
    const std::uint32_t read = Abi::ViewTextureBit(Abi::kViewShadowsTexture) | Abi::ViewTextureBit(Abi::kViewAmbientOcclusionTexture);
    CHECK_MESSAGE((view->layout.textures == std::vector<std::string>{"meshTexture"} && view->layout.viewTextures == read &&
                   view->ResourcesFor(kEncoded) == R::ShaderResourceCounts{3, 0, 1, 0, read}),
                  "[gs-view-textures] its own texture, then the view's two it reads (their set; a sampler each), and the view's buffer");
}

TEST_CASE("sdl_gpu shader data: a material of a vertex and a fragment stage comes with a vertex variant, its entry point and counts") {
    // test_material_vertex.hlsl: settings stages vertex and fragment; one cbuffer both stages read, the visibility ranges
    // its vertex stage reads (render-effects declaration E0, M3).
    std::string why;
    const std::shared_ptr<const R::ShaderData> moved = G::TestShaderData("test_material_vertex", &why);
    REQUIRE_MESSAGE(moved.get() != nullptr, why);
    const R::ShaderVariantData* vertex = moved->VariantFor(R::VertexKey());
    REQUIRE_MESSAGE((vertex != nullptr && moved->VariantFor(kEncoded) && moved->VariantFor(kLinear)),
                    "[e0-gs-variants] its vertex variant besides the two fragment ones");
    REQUIRE_MESSAGE(moved->variants.size() == 6, "[e0-gs-variants] three variants and their dithered ones (F2), no more");
    CHECK_MESSAGE((moved->variants[0].key == R::VertexKey() && moved->variants[1].key == R::VertexKey(R::ShaderPass::Main, true) &&
                   moved->variants[2].key == kEncoded && moved->variants[3].key == R::FragmentKey(R::ColourSpace::Encoded, true) &&
                   moved->variants[4].key == kLinear && moved->variants[5].key == R::FragmentKey(R::ColourSpace::Linear, true)),
                  "[e0-gs-order] in key order: the vertex stage's first, each plain before dithered");
    CHECK_MESSAGE(HasCode(*vertex), "[e0-gs-code] the vertex variant's code in this build's formats");
    bool entries = !vertex->code.empty();
    for (const R::ShaderCode& code : vertex->code) entries = entries && code.entryPoint.find(Abi::kVertexEntryPoint) != std::string::npos;
    CHECK_MESSAGE(entries, "[e0-gs-entry] each format's entry point is the vertex stage's (" << Abi::kVertexEntryPoint << ")");
    const std::vector<R::ShaderParameter> parameters{{"offset", 0, R::ShaderParameterType::Float4}, {"weights", 16, R::ShaderParameterType::Float4}};
    CHECK_MESSAGE((moved->layout.parameters == parameters && moved->layout.parameterBytes == 32 &&
                   moved->layout.textures == std::vector<std::string>{"meshTexture"}),
                  "[e0-gs-layout] one layout: the cbuffer both stages read, the fragment stage's texture");
    const std::optional<R::ShaderResourceCounts> counts = moved->ResourcesFor(R::VertexKey());
    REQUIRE(counts.has_value());
    CHECK_MESSAGE((*counts == R::ShaderResourceCounts{0, 0, 1, 2}), "[e0-gs-counts] no sampler, the range table, the view's and the parameters' uniforms");
    CHECK_MESSAGE(Abi::MaterialVertexMisfit(*counts, moved->layout.parameterBytes) == nullptr, "[e0-gs-fits] what render's vertex ABI takes");
    CHECK_MESSAGE((moved->ResourcesFor(kEncoded) == R::ShaderResourceCounts{1, 0, 0, 1}), "[e0-gs-counts] its fragment stage as a material's");
}

TEST_CASE("sdl_gpu shader data: a shader that reads one of the view's textures has that slot's bit, slot by slot") {
    // test_view_slot_<s>.hlsl reads slot s alone, by its name (ViewTextures.h's list): the tool's names and slots are
    // render's.
    for (std::uint32_t slot = 0; slot < Abi::kViewTextures; ++slot) {
        std::string why;
        const std::shared_ptr<const R::ShaderData> shader = G::TestShaderData("test_view_slot_" + std::to_string(slot), &why);
        REQUIRE_MESSAGE(shader.get() != nullptr, why);
        CHECK_MESSAGE((shader->layout.textures.empty() && shader->layout.viewTextures == Abi::ViewTextureBit(slot) &&
                       shader->ResourcesFor(kEncoded) == R::ShaderResourceCounts{1, 0, 0, 0, Abi::ViewTextureBit(slot)}),
                      "[gs-view-slot] slot " << slot << " (" << Abi::kViewTextureNames[slot] << ") read alone: its bit, one sampler");
    }
}

TEST_CASE("sdl_gpu shader data: an author's shader with the fog and no GYO_VIEW_SHADOWS compiles and reads no view texture") {
    // test_fog_unshadowed.hlsl includes Fog.hlsli without the flag (render-pipeline D declaration 6.3 point 1, D1-2-4):
    // the view's buffer alone (the fog's camera and lights), no shadow to take its inscattering away.
    std::string why;
    const std::shared_ptr<const R::ShaderData> shader = G::TestShaderData("test_fog_unshadowed", &why);
    REQUIRE_MESSAGE(shader.get() != nullptr, why);
    CHECK_MESSAGE((shader->layout.viewTextures == 0 && shader->ResourcesFor(kEncoded) == R::ShaderResourceCounts{0, 0, 1, 0, 0}),
                  "[gs-fog-unshadowed] no view texture, the view's buffer alone");
}

TEST_CASE("sdl_gpu shader data: each parameter's offset and type are the cbuffer's, as HLSL packs it") {
    std::string why;
    const std::shared_ptr<const R::ShaderData> allTypes = G::TestShaderData("test_layout", &why);
    REQUIRE_MESSAGE(allTypes.get() != nullptr, why);
    REQUIRE(allTypes->VariantFor(kEncoded));
    const std::vector<R::ShaderParameter>& parameters = allTypes->layout.parameters;
    REQUIRE_MESSAGE(parameters.size() == 13, "[gs-layout] every member reflected");
    const std::vector<R::ShaderParameter> first{{"colour", 0, R::ShaderParameterType::Float4},
                                                {"time", 16, R::ShaderParameterType::Float},
                                                {"mode", 20, R::ShaderParameterType::Int},
                                                {"offset", 24, R::ShaderParameterType::Float2}};
    CHECK_MESSAGE(std::equal(first.begin(), first.end(), parameters.begin()), "[gs-layout] the first members at 0, 16, 20 and 24");
    // Every type's value as the file has it (the processor writes them, render's enum reads them).
    const std::vector<R::ShaderParameterType> types{R::ShaderParameterType::Float4, R::ShaderParameterType::Float,  R::ShaderParameterType::Int,
                                                    R::ShaderParameterType::Float2, R::ShaderParameterType::Float3, R::ShaderParameterType::Int2,
                                                    R::ShaderParameterType::Int3,   R::ShaderParameterType::Int4,   R::ShaderParameterType::Uint,
                                                    R::ShaderParameterType::Uint2,  R::ShaderParameterType::Uint3,  R::ShaderParameterType::Uint4,
                                                    R::ShaderParameterType::Float4x4};
    bool ordered = true;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        CHECK_MESSAGE(parameters[i].type == types[i], "[gs-layout-types] " << parameters[i].name);
        if (i > 0 && parameters[i].offset <= parameters[i - 1].offset) ordered = false;
    }
    CHECK_MESSAGE((ordered && parameters.back().offset + 64 <= allTypes->layout.parameterBytes), "[gs-layout] in order, all within the cbuffer");
}

TEST_CASE("sdl_gpu shader data: a full-screen shader comes with the variant its settings ask for alone") {
    std::string why;
    const std::shared_ptr<const R::ShaderData> shift = G::TestShaderData("test_shift", &why);
    REQUIRE_MESSAGE(shift.get() != nullptr, why);
    CHECK_MESSAGE((shift->use == R::ShaderUse::Fullscreen && shift->VariantFor(kEncoded) && !shift->VariantFor(kLinear)), "[gs-variants] the encoded variant only");
    CHECK_MESSAGE((shift->layout.parameters == std::vector<R::ShaderParameter>{{"offset", 0, R::ShaderParameterType::Float4}} &&
                   shift->layout.textures == std::vector<std::string>{"source"} && shift->ResourcesFor(kEncoded) == R::ShaderResourceCounts{1, 0, 0, 1}),
                  "[gs-parameters] its parameters, input and counts");
}

TEST_CASE("sdl_gpu shader data: a shader that breaks its use's ABI is written by the processor and refused by the loader") {
    const std::vector<std::byte> bytes = G::TestShaderFile("test_bad_abi");
    REQUIRE_MESSAGE(!bytes.empty(), "the processor wrote it");
    GYO::Engine::Asset::LoadContext context(GYO::Engine::Asset::AssetId("test.shader.bad"), "test_bad_abi.hlsl", R::ShaderLoader::kDefaultMaxBytes);
    const auto loaded = R::ShaderLoader{}.Load(bytes, R::ShaderLoaderSettings{}, context);
    REQUIRE_FALSE(loaded.has_value());
    CHECK_MESSAGE(loaded.error().code == R::ShaderLoaderCode::AbiMismatch, "[gs-abi-refused] " << loaded.error().message << ": " << loaded.error().detail);
}

} // namespace GYO::Plugins::SDLGPU
