// A game's shaders on the data side (render-pipeline declaration 18.3 points 3 and 4, 18.13; Design Invariant RD-19): render's
// ShaderLoader on files built here byte by byte (what sdl_gpu's processor writes is sdl_gpu.shader_data's), and
// RenderShaders' ids of loaded shaders. Tags "[rd-loaded-...]" and "[sd-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/asset/LoadContext.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/ShaderLoader.hpp"

#include "ShaderFileBytes.hpp"

namespace R = GYO::Engine::Render;
namespace A = GYO::Engine::Asset;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

using RenderTest::File;
using RenderTest::LayoutBytes;
using RenderTest::VariantBytes;

VariantBytes LinearOf(VariantBytes v) {
    v.uniformBuffers += 1;
    return v;
}

R::ShaderLoaderCode CodeOf(const std::vector<std::byte>& bytes) {
    A::LoadContext context(A::AssetId("test.shader"), "shaders/test.hlsl", R::ShaderLoader::kDefaultMaxBytes);
    const auto loaded = R::ShaderLoader{}.Load(bytes, R::ShaderLoaderSettings{}, context);
    REQUIRE_FALSE(loaded.has_value());
    return loaded.error().code;
}

constexpr std::uint8_t kMaterial = 1;
constexpr std::uint8_t kFullscreen = 2;

} // namespace

TEST_CASE("render shader data: a material's file loads with its parameters and textures, and both variants' counts and code") {
    const LayoutBytes layout;
    const VariantBytes encoded;
    const VariantBytes linear = LinearOf(encoded);
    A::LoadContext context(A::AssetId("test.shader"), "shaders/test.hlsl", R::ShaderLoader::kDefaultMaxBytes);
    const auto loaded = R::ShaderLoader{}.Load(File(kMaterial, layout, &encoded, &linear), R::ShaderLoaderSettings{}, context);
    REQUIRE_MESSAGE(loaded.has_value(), (loaded ? std::string() : loaded.error().message + ": " + loaded.error().detail));
    CHECK_MESSAGE((loaded->use == R::ShaderUse::Material && loaded->encoded && loaded->linear), "[sd-read-variants] the use and both variants");
    CHECK_MESSAGE((loaded->ResourcesFor(R::ColourSpace::Encoded) == R::ShaderResourceCounts{1, 0, 0, 1} &&
                   loaded->ResourcesFor(R::ColourSpace::Linear) == R::ShaderResourceCounts{1, 0, 0, 2}),
                  "[sd-read-counts] each variant's counts, its samplers one for each texture");
    CHECK_MESSAGE((loaded->layout.parameterBytes == 16 && loaded->layout.parameters == layout.parameters && loaded->layout.textures == layout.textures),
                  "[sd-read-parameters] the parameters' size, members and the textures' names, once for both variants");
    CHECK_MESSAGE((loaded->encoded->code.size() == 1 && loaded->encoded->code[0].format == R::ShaderCodeFormat::Spirv &&
                   loaded->encoded->code[0].entryPoint == "main" && loaded->encoded->code[0].bytes == std::vector<std::uint8_t>{3, 2, 35, 7}),
                  "[sd-read-code] the code's format, entry point and bytes");
    CHECK_MESSAGE((loaded->VariantFor(R::ColourSpace::Encoded) == &*loaded->encoded && loaded->VariantFor(R::ColourSpace::Linear) == &*loaded->linear),
                  "[sd-variant-for] the variant of each colour space");
    LayoutBytes three = layout;
    three.textures = {"a", "b", "c"};
    const auto threeLoaded = R::ShaderLoader{}.Load(File(kMaterial, three, &encoded, nullptr), R::ShaderLoaderSettings{}, context);
    REQUIRE(threeLoaded.has_value());
    CHECK_MESSAGE(threeLoaded->ResourcesFor(R::ColourSpace::Encoded)->samplers == 3, "[sd-read-counts] three textures read: three samplers");
    LayoutBytes lit = layout;
    lit.viewTextures = Abi::ViewTextureBit(Abi::kViewShadowsTexture) | Abi::ViewTextureBit(Abi::kViewAmbientOcclusionTexture);
    VariantBytes withLights = encoded;
    withLights.storageBuffers = 2;
    const auto litLoaded = R::ShaderLoader{}.Load(File(kMaterial, lit, &withLights, nullptr), R::ShaderLoaderSettings{}, context);
    REQUIRE_MESSAGE(litLoaded.has_value(), (litLoaded ? std::string() : litLoaded.error().message + ": " + litLoaded.error().detail));
    CHECK_MESSAGE((litLoaded->layout.viewTextures == lit.viewTextures && litLoaded->layout.textures == layout.textures &&
                   litLoaded->ResourcesFor(R::ColourSpace::Encoded) == R::ShaderResourceCounts{3, 0, 2, 1, lit.viewTextures}),
                  "[sd-read-view-textures] the view's textures it reads: their set, a sampler each after its own textures'");
}

TEST_CASE("render shader data: a file that is not one, of another version, or cut short is refused with its code") {
    const LayoutBytes l;
    const VariantBytes v;
    std::vector<std::byte> notShader = File(kMaterial, l, &v, nullptr);
    notShader[0] = std::byte{'X'};
    CHECK_MESSAGE(CodeOf(notShader) == R::ShaderLoaderCode::NotShader, "[sd-not-shader] no magic");
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, &v, nullptr, R::ShaderLoader::kVersion + 1)) == R::ShaderLoaderCode::UnknownVersion,
                  "[sd-unknown-version] the next version");
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, &v, nullptr, R::ShaderLoader::kVersion - 1)) == R::ShaderLoaderCode::UnknownVersion,
                  "[sd-version-2-refused] version 2 (no view textures) is not read");
    // Every cut a file can have: inside the magic it is not one; past it, a part is cut short.
    const std::vector<std::byte> whole = File(kMaterial, l, &v, nullptr);
    for (std::size_t cut = 0; cut < whole.size(); ++cut) {
        const std::vector<std::byte> part(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(cut));
        const R::ShaderLoaderCode expected = cut < 8 ? R::ShaderLoaderCode::NotShader : R::ShaderLoaderCode::Truncated;
        CHECK_MESSAGE(CodeOf(part) == expected, "[sd-truncated] cut at " << cut);
    }
}

TEST_CASE("render shader data: a value out of its range, or bytes after the end, are refused") {
    const LayoutBytes l;
    const VariantBytes v;
    CHECK_MESSAGE(CodeOf(File(3, l, &v, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-use] use 3");
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, nullptr, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-variants] no variant");
    LayoutBytes badType = l;
    badType.parameters[0].type = static_cast<R::ShaderParameterType>(99);
    CHECK_MESSAGE(CodeOf(File(kMaterial, badType, &v, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-type] a parameter's type 99");
    LayoutBytes past = l;
    past.parameters[0].offset = 4;  // a float4 at 4 ends at 20, past 16
    CHECK_MESSAGE(CodeOf(File(kMaterial, past, &v, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-past-size] a parameter past the parameters' size");
    VariantBytes noCode = v;
    noCode.formats.clear();
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, &noCode, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-no-code] a variant without code");
    VariantBytes format = v;
    format.formats = {9};
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, &format, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-format] format 9");
    std::vector<std::byte> trailing = File(kMaterial, l, &v, nullptr);
    trailing.push_back(std::byte{0});
    CHECK_MESSAGE(CodeOf(trailing) == R::ShaderLoaderCode::BadValue, "[sd-trailing] a byte after the end");
}

TEST_CASE("render shader data: a variant that declares what its use's ABI does not take is not loaded") {
    const LayoutBytes l;
    VariantBytes twoUniforms;  // a material's encoded variant with parameters takes one uniform
    twoUniforms.uniformBuffers = 2;
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, &twoUniforms, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-material-uniforms] two uniforms, encoded");
    LayoutBytes fiveTextures = l;
    fiveTextures.textures = {"a", "b", "c", "d", "e"};
    const VariantBytes encoded;
    const VariantBytes linear = LinearOf(encoded);
    CHECK_MESSAGE(CodeOf(File(kMaterial, fiveTextures, &encoded, &linear)) == R::ShaderLoaderCode::AbiMismatch,
                  "[sd-abi-linear-textures] five textures on a linear target");
    VariantBytes storageTexture;
    storageTexture.storageTextures = 1;
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, &storageTexture, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-storage-textures] a storage texture");
    VariantBytes storageBuffer;  // the lights are two at most (B4's LightingStorageBuffersAccepted)
    storageBuffer.storageBuffers = 3;
    CHECK_MESSAGE(CodeOf(File(kMaterial, l, &storageBuffer, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-storage-buffers] storage buffers past the lights'");
    VariantBytes fullscreen;
    fullscreen.uniformBuffers = 2;
    CHECK_MESSAGE(CodeOf(File(kFullscreen, l, &fullscreen, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-fullscreen] a full-screen shader's second uniform");
    LayoutBytes unknownView = l;
    unknownView.viewTextures = Abi::ViewTextureBit(Abi::kViewTextures);
    CHECK_MESSAGE(CodeOf(File(kMaterial, unknownView, &encoded, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-view-unknown] a view texture past the ABI's");
    LayoutBytes noParameters = l;
    noParameters.parameterBytes = 0;
    noParameters.parameters.clear();
    VariantBytes none;
    none.uniformBuffers = 0;
    const VariantBytes noneLinear = LinearOf(none);
    A::LoadContext context(A::AssetId("test.shader"), "shaders/test.hlsl", R::ShaderLoader::kDefaultMaxBytes);
    CHECK_MESSAGE(R::ShaderLoader{}.Load(File(kMaterial, noParameters, &none, &noneLinear), R::ShaderLoaderSettings{}, context).has_value(),
                  "[sd-abi-no-parameters] no parameters: none, and the linear colour's alone on the linear variant");
}

TEST_CASE("render shader data: a shader file has no settings") {
    CHECK(R::ShaderLoader{}.ParseSettings(std::nullopt).has_value());
    CHECK(R::ShaderLoader{}.ParseSettings(std::string_view("{}")).has_value());
    const auto settings = R::ShaderLoader{}.ParseSettings(std::string_view(R"({"use":"material"})"));
    REQUIRE_FALSE(settings.has_value());
    CHECK_MESSAGE(settings.error().code == R::ShaderLoaderCode::BadSettings, "[sd-no-settings] the processing settings do not come through");
}

TEST_CASE("render shader data: a variant declares a sampler for each of its shader's textures, and its other counts as it has them") {
    R::ShaderData shader;  // as an author builds one in C++
    shader.layout.textures = {"a", "b"};
    shader.encoded = R::ShaderVariantData{};
    shader.encoded->storageBuffers = 2;
    shader.encoded->uniformBuffers = 1;
    CHECK_MESSAGE((shader.ResourcesFor(R::ColourSpace::Encoded) == R::ShaderResourceCounts{2, 0, 2, 1}),
                  "[sd-resources-for] two textures: two samplers; the storage buffers and the uniform as the variant has them");
    CHECK_MESSAGE(!shader.ResourcesFor(R::ColourSpace::Linear).has_value(), "[sd-resources-for] no linear variant: none");
    shader.layout.textures.clear();
    CHECK_MESSAGE(shader.ResourcesFor(R::ColourSpace::Encoded)->samplers == 0, "[sd-resources-for] no texture: no sampler");
}

TEST_CASE("render: RenderShaders gives a game shader's variant one id while it is asked for, and lets it go at a frame it was not") {
    auto data = std::make_shared<R::ShaderData>();
    data->encoded = R::ShaderVariantData{};
    data->linear = R::ShaderVariantData{};
    data->linear->uniformBuffers = 2;
    auto encodedOnly = std::make_shared<R::ShaderData>();
    encodedOnly->encoded = R::ShaderVariantData{};
    R::RenderShaders shaders;
    const R::ShaderId named = shaders.Named("a.frag");
    const R::ShaderId encoded = shaders.Loaded(data, R::ColourSpace::Encoded);
    const R::ShaderId linear = shaders.Loaded(data, R::ColourSpace::Linear);
    CHECK_MESSAGE((named == R::ShaderId{1} && encoded == R::ShaderId{2} && linear == R::ShaderId{3}), "[rd-loaded-one-space] one numbering with the names");
    CHECK_MESSAGE(shaders.Loaded(data, R::ColourSpace::Encoded) == encoded, "[rd-loaded-same] the same data and variant, the same id");
    CHECK_MESSAGE((&shaders.DataOf(encoded)->Variant() == &*data->encoded && &shaders.DataOf(linear)->Variant() == &*data->linear &&
                   &shaders.DataOf(encoded)->Shader() == data.get() && &shaders.DataOf(linear)->Shader() == data.get()),
                  "[rd-loaded-data-of] each id's variant, and the shader whose layout it has");
    CHECK_MESSAGE((shaders.NameOf(encoded) == nullptr && !shaders.DataOf(named)), "[rd-loaded-kinds] a loaded id has no name, a named one no data");
    CHECK_MESSAGE((shaders.Loaded(encodedOnly, R::ColourSpace::Linear) == R::ShaderId{} && shaders.Loaded(nullptr, R::ColourSpace::Encoded) == R::ShaderId{}),
                  "[rd-loaded-none] no such variant, no data: ShaderId{}, no id given");
    CHECK(shaders.Count() == 3);
    shaders.EndFrame();
    CHECK_MESSAGE(shaders.DataOf(encoded).has_value(), "[rd-loaded-asked-kept] asked this frame: kept");
    static_cast<void>(shaders.Loaded(data, R::ColourSpace::Linear));
    shaders.EndFrame();
    CHECK_MESSAGE((!shaders.DataOf(encoded) && shaders.DataOf(linear) && shaders.NameOf(named) != nullptr),
                  "[rd-loaded-released] not asked since: let go (its id stands for nothing); the asked one and the names stay");
    shaders.EndFrame();
    CHECK_MESSAGE(!shaders.DataOf(linear), "[rd-loaded-released] the other let go a frame later");
    CHECK_MESSAGE(shaders.Loaded(data, R::ColourSpace::Encoded) == R::ShaderId{4}, "[rd-loaded-not-reused] asked again: a new id, never an old one");
}

TEST_CASE("render: ShaderIdOf gives a built-in shader its name's id, a game shader its variant's, and waits for one not loaded") {
    auto held = std::make_shared<R::ShaderData>();
    held->encoded = R::ShaderVariantData{};
    R::RenderShaders shaders;
    const std::optional<R::ShaderId> named = R::ShaderIdOf(R::MaterialShader{"a.frag", "a_linear.frag"}, nullptr, shaders, R::ColourSpace::Linear);
    CHECK_MESSAGE((named && shaders.NameOf(*named) != nullptr && *shaders.NameOf(*named) == "a_linear.frag"), "[rd-shader-id-of] a built-in one: the name of the colour space");
    const std::optional<R::ShaderId> loaded = R::ShaderIdOf(std::shared_ptr<const R::ShaderData>(held), nullptr, shaders, R::ColourSpace::Encoded);
    CHECK_MESSAGE((loaded && &shaders.DataOf(*loaded)->Variant() == &*held->encoded), "[rd-shader-id-of] a held one: its variant");
    const std::optional<R::ShaderId> none = R::ShaderIdOf(std::shared_ptr<const R::ShaderData>(held), nullptr, shaders, R::ColourSpace::Linear);
    CHECK_MESSAGE((none && *none == R::ShaderId{}), "[rd-shader-id-of] no such variant: ShaderId{}");
    const R::ShaderRef asset = GYO::Engine::Asset::AssetRef<R::ShaderData>(GYO::Engine::Asset::AssetId("shader.panel"));
    CHECK_MESSAGE(!R::ShaderIdOf(asset, nullptr, shaders, R::ColourSpace::Encoded).has_value(), "[rd-shader-id-of-waits] an asset not loaded in view: nullopt, not drawn");
}

TEST_CASE("render: RenderShaders keys an asset's shader by its id and life, and copies its value once") {
    R::ShaderData asset;  // as the store holds it: the table may not keep its address
    asset.encoded = R::ShaderVariantData{};
    asset.linear = R::ShaderVariantData{};
    R::RenderShaders shaders;
    const R::ShaderId encoded = shaders.Loaded(R::ShaderKey{.asset = "shader.panel", .life = 1}, &asset, nullptr, R::ColourSpace::Encoded);
    const R::ShaderId linear = shaders.Loaded(R::ShaderKey{.asset = "shader.panel", .life = 1}, &asset, nullptr, R::ColourSpace::Linear);
    CHECK_MESSAGE((shaders.DataOf(encoded) && &shaders.DataOf(encoded)->Shader() != &asset), "[rd-loaded-asset-copied] the table holds its own copy");
    CHECK_MESSAGE(&shaders.DataOf(encoded)->Shader() == &shaders.DataOf(linear)->Shader(), "[rd-loaded-one-copy] both variants from one copy (one per key)");
    CHECK_MESSAGE(shaders.Loaded(R::ShaderKey{.asset = "shader.panel", .life = 1}, &asset, nullptr, R::ColourSpace::Encoded) == encoded,
                  "[rd-loaded-asset-same] the same id and life: the same id");
    CHECK_MESSAGE(shaders.Loaded(R::ShaderKey{.asset = "shader.panel", .life = 2}, &asset, nullptr, R::ColourSpace::Encoded) != encoded,
                  "[rd-loaded-asset-life] a new life (requested again): a new id, at the same address all the same");
    const R::ShaderId reloaded = shaders.Loaded(R::ShaderKey{.asset = "shader.panel", .life = 1, .revision = 2}, &asset, nullptr,
                                                R::ColourSpace::Encoded);
    CHECK_MESSAGE((reloaded != encoded && shaders.DataOf(reloaded).has_value()),
                  "[rd-loaded-asset-revision] a reload (same life, a new revision): a new id (render-pipeline declaration 20)");
    shaders.EndFrame();
    shaders.Loaded(R::ShaderKey{.asset = "shader.panel", .life = 1, .revision = 2}, &asset, nullptr, R::ColourSpace::Encoded);
    shaders.EndFrame();
    CHECK_MESSAGE((!shaders.DataOf(encoded).has_value() && shaders.DataOf(reloaded).has_value()),
                  "[rd-loaded-asset-revision-released] the old value's id stands for nothing once a frame did not ask for it");
}
