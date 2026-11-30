// A game's shaders on the data side (render-pipeline declaration 18.3 points 3 and 4, Design Invariant RD-17): render's
// ShaderLoader on files built here byte by byte (what sdl_gpu's processor writes is sdl_gpu.shader_data's), and
// RenderShaders' ids of loaded shaders. Tags "[rd-loaded-...]" and "[sd-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/asset/LoadContext.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderLoader.hpp"

namespace R = GYO::Engine::Render;
namespace A = GYO::Engine::Asset;

namespace {

// A variant as the file lays it out (ShaderTool.cpp, ShaderFile).
struct VariantBytes {
    std::uint32_t samplers = 1;
    std::uint32_t storageTextures = 0;
    std::uint32_t storageBuffers = 0;
    std::uint32_t uniformBuffers = 1;
    std::uint32_t parameterBytes = 16;
    std::vector<R::ShaderParameter> parameters{{"tint", 0, R::ShaderParameterType::Float4}};
    std::vector<std::string> textures{"meshTexture"};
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
    void Variant(const VariantBytes& v) {
        U32(v.samplers);
        U32(v.storageTextures);
        U32(v.storageBuffers);
        U32(v.uniformBuffers);
        U32(v.parameterBytes);
        U32(static_cast<std::uint32_t>(v.parameters.size()));
        for (const R::ShaderParameter& p : v.parameters) {
            String(p.name);
            U32(p.offset);
            U8(static_cast<std::uint8_t>(p.type));
        }
        U32(static_cast<std::uint32_t>(v.textures.size()));
        for (const std::string& t : v.textures) String(t);
        U32(static_cast<std::uint32_t>(v.formats.size()));
        for (const std::uint8_t f : v.formats) {
            U8(f);
            String("main");
            U32(4);
            for (const std::uint8_t b : {3, 2, 35, 7}) U8(b);
        }
    }
    std::vector<std::byte> bytes;
};

// A file: magic, version, use, the variants present, then each.
std::vector<std::byte> File(const std::uint8_t use, const VariantBytes* encoded, const VariantBytes* linear, const std::uint32_t version = 1) {
    FileBytes f;
    for (const char c : std::string("GYOSHADR")) f.U8(static_cast<std::uint8_t>(c));
    f.U32(version);
    f.U8(use);
    f.U8(static_cast<std::uint8_t>((encoded != nullptr ? 1 : 0) | (linear != nullptr ? 2 : 0)));
    f.U16(0);
    if (encoded != nullptr) f.Variant(*encoded);
    if (linear != nullptr) f.Variant(*linear);
    return f.bytes;
}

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

TEST_CASE("render shader data: a material's file loads with both variants, their counts, parameters, textures and code") {
    const VariantBytes encoded;
    const VariantBytes linear = LinearOf(encoded);
    A::LoadContext context(A::AssetId("test.shader"), "shaders/test.hlsl", R::ShaderLoader::kDefaultMaxBytes);
    const auto loaded = R::ShaderLoader{}.Load(File(kMaterial, &encoded, &linear), R::ShaderLoaderSettings{}, context);
    REQUIRE_MESSAGE(loaded.has_value(), (loaded ? std::string() : loaded.error().message + ": " + loaded.error().detail));
    CHECK_MESSAGE((loaded->use == R::ShaderUse::Material && loaded->encoded && loaded->linear), "[sd-read-variants] the use and both variants");
    CHECK_MESSAGE((loaded->encoded->resources == R::ShaderResourceCounts{1, 0, 0, 1} && loaded->linear->resources == R::ShaderResourceCounts{1, 0, 0, 2}),
                  "[sd-read-counts] each variant's counts");
    CHECK_MESSAGE((loaded->encoded->parameterBytes == 16 && loaded->encoded->parameters == encoded.parameters &&
                   loaded->encoded->textures == encoded.textures),
                  "[sd-read-parameters] the parameters' size, members and the textures' names");
    CHECK_MESSAGE((loaded->encoded->code.size() == 1 && loaded->encoded->code[0].format == R::ShaderCodeFormat::Spirv &&
                   loaded->encoded->code[0].entryPoint == "main" && loaded->encoded->code[0].bytes == std::vector<std::uint8_t>{3, 2, 35, 7}),
                  "[sd-read-code] the code's format, entry point and bytes");
    CHECK_MESSAGE((loaded->VariantFor(R::ColourSpace::Encoded) == &*loaded->encoded && loaded->VariantFor(R::ColourSpace::Linear) == &*loaded->linear),
                  "[sd-variant-for] the variant of each colour space");
}

TEST_CASE("render shader data: a file that is not one, of another version, or cut short is refused with its code") {
    const VariantBytes v;
    std::vector<std::byte> notShader = File(kMaterial, &v, nullptr);
    notShader[0] = std::byte{'X'};
    CHECK_MESSAGE(CodeOf(notShader) == R::ShaderLoaderCode::NotShader, "[sd-not-shader] no magic");
    CHECK_MESSAGE(CodeOf(File(kMaterial, &v, nullptr, 2)) == R::ShaderLoaderCode::UnknownVersion, "[sd-unknown-version] version 2");
    const std::vector<std::byte> whole = File(kMaterial, &v, nullptr);
    for (const std::size_t cut : {std::size_t{10}, std::size_t{14}, std::size_t{20}, whole.size() - 1}) {
        const std::vector<std::byte> part(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(cut));
        CHECK_MESSAGE(CodeOf(part) == R::ShaderLoaderCode::Truncated, "[sd-truncated] cut at " << cut);
    }
}

TEST_CASE("render shader data: a value out of its range, or bytes after the end, are refused") {
    const VariantBytes v;
    CHECK_MESSAGE(CodeOf(File(3, &v, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-use] use 3");
    CHECK_MESSAGE(CodeOf(File(kMaterial, nullptr, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-variants] no variant");
    VariantBytes badType = v;
    badType.parameters[0].type = static_cast<R::ShaderParameterType>(99);
    CHECK_MESSAGE(CodeOf(File(kMaterial, &badType, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-type] a parameter's type 99");
    VariantBytes past = v;
    past.parameters[0].offset = 4;  // a float4 at 4 ends at 20, past 16
    CHECK_MESSAGE(CodeOf(File(kMaterial, &past, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-past-size] a parameter past the parameters' size");
    VariantBytes textures = v;
    textures.textures.clear();
    CHECK_MESSAGE(CodeOf(File(kMaterial, &textures, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-textures-count] names and samplers disagree");
    VariantBytes noCode = v;
    noCode.formats.clear();
    CHECK_MESSAGE(CodeOf(File(kMaterial, &noCode, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-no-code] a variant without code");
    VariantBytes format = v;
    format.formats = {9};
    CHECK_MESSAGE(CodeOf(File(kMaterial, &format, nullptr)) == R::ShaderLoaderCode::BadValue, "[sd-bad-format] format 9");
    std::vector<std::byte> trailing = File(kMaterial, &v, nullptr);
    trailing.push_back(std::byte{0});
    CHECK_MESSAGE(CodeOf(trailing) == R::ShaderLoaderCode::BadValue, "[sd-trailing] a byte after the end");
}

TEST_CASE("render shader data: a variant that declares what its use's ABI does not take is not loaded") {
    VariantBytes twoUniforms;  // a material's encoded variant with parameters takes one uniform
    twoUniforms.uniformBuffers = 2;
    CHECK_MESSAGE(CodeOf(File(kMaterial, &twoUniforms, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-material-uniforms] two uniforms, encoded");
    VariantBytes fiveTextures;
    fiveTextures.samplers = 5;
    fiveTextures.textures = {"a", "b", "c", "d", "e"};
    const VariantBytes fiveLinear = LinearOf(fiveTextures);
    CHECK_MESSAGE(CodeOf(File(kMaterial, &fiveTextures, &fiveLinear)) == R::ShaderLoaderCode::AbiMismatch,
                  "[sd-abi-linear-textures] five textures on a linear target");
    VariantBytes storageTexture;
    storageTexture.storageTextures = 1;
    CHECK_MESSAGE(CodeOf(File(kMaterial, &storageTexture, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-storage-textures] a storage texture");
    VariantBytes storageBuffer;
    storageBuffer.storageBuffers = 1;
    CHECK_MESSAGE(CodeOf(File(kMaterial, &storageBuffer, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-storage-buffers] a storage buffer");
    VariantBytes fullscreen;
    fullscreen.uniformBuffers = 2;
    CHECK_MESSAGE(CodeOf(File(kFullscreen, &fullscreen, nullptr)) == R::ShaderLoaderCode::AbiMismatch, "[sd-abi-fullscreen] a full-screen shader's second uniform");
    VariantBytes noParameters;
    noParameters.parameterBytes = 0;
    noParameters.parameters.clear();
    noParameters.uniformBuffers = 0;
    const VariantBytes noParametersLinear = LinearOf(noParameters);
    A::LoadContext context(A::AssetId("test.shader"), "shaders/test.hlsl", R::ShaderLoader::kDefaultMaxBytes);
    CHECK_MESSAGE(R::ShaderLoader{}.Load(File(kMaterial, &noParameters, &noParametersLinear), R::ShaderLoaderSettings{}, context).has_value(),
                  "[sd-abi-no-parameters] no parameters: none, and the linear colour's alone on the linear variant");
}

TEST_CASE("render shader data: a shader file has no settings") {
    CHECK(R::ShaderLoader{}.ParseSettings(std::nullopt).has_value());
    CHECK(R::ShaderLoader{}.ParseSettings(std::string_view("{}")).has_value());
    const auto settings = R::ShaderLoader{}.ParseSettings(std::string_view(R"({"use":"material"})"));
    REQUIRE_FALSE(settings.has_value());
    CHECK_MESSAGE(settings.error().code == R::ShaderLoaderCode::BadSettings, "[sd-no-settings] the processing settings do not come through");
}

TEST_CASE("render: RenderShaders gives a game shader's variant one id while it is asked for, and lets it go at a frame it was not") {
    auto data = std::make_shared<R::ShaderData>();
    data->encoded = R::ShaderVariantData{};
    data->linear = R::ShaderVariantData{};
    data->linear->parameterBytes = 16;
    auto encodedOnly = std::make_shared<R::ShaderData>();
    encodedOnly->encoded = R::ShaderVariantData{};
    R::RenderShaders shaders;
    const R::ShaderId named = shaders.Named("a.frag");
    const R::ShaderId encoded = shaders.Loaded(data, R::ColourSpace::Encoded);
    const R::ShaderId linear = shaders.Loaded(data, R::ColourSpace::Linear);
    CHECK_MESSAGE((named == R::ShaderId{1} && encoded == R::ShaderId{2} && linear == R::ShaderId{3}), "[rd-loaded-one-space] one numbering with the names");
    CHECK_MESSAGE(shaders.Loaded(data, R::ColourSpace::Encoded) == encoded, "[rd-loaded-same] the same data and variant, the same id");
    CHECK_MESSAGE((shaders.DataOf(encoded) == &*data->encoded && shaders.DataOf(linear) == &*data->linear), "[rd-loaded-data-of] each id's variant");
    CHECK_MESSAGE((shaders.NameOf(encoded) == nullptr && shaders.DataOf(named) == nullptr), "[rd-loaded-kinds] a loaded id has no name, a named one no data");
    CHECK_MESSAGE((shaders.Loaded(encodedOnly, R::ColourSpace::Linear) == R::ShaderId{} && shaders.Loaded(nullptr, R::ColourSpace::Encoded) == R::ShaderId{}),
                  "[rd-loaded-none] no such variant, no data: ShaderId{}, no id given");
    CHECK(shaders.Count() == 3);
    shaders.EndFrame();
    CHECK_MESSAGE((shaders.Released().empty() && shaders.DataOf(encoded) != nullptr), "[rd-loaded-asked-kept] asked this frame: kept");
    static_cast<void>(shaders.Loaded(data, R::ColourSpace::Linear));
    shaders.EndFrame();
    CHECK_MESSAGE((shaders.Released().size() == 1 && shaders.Released().front() == encoded && shaders.DataOf(encoded) == nullptr &&
                   shaders.DataOf(linear) != nullptr && shaders.NameOf(named) != nullptr),
                  "[rd-loaded-released] not asked since: let go, on the released list; the asked one and the names stay");
    shaders.EndFrame();
    CHECK_MESSAGE((shaders.Released().size() == 1 && shaders.Released().front() == linear), "[rd-loaded-list-per-frame] each frame's list is its own");
    CHECK_MESSAGE(shaders.Loaded(data, R::ColourSpace::Encoded) == R::ShaderId{4}, "[rd-loaded-not-reused] asked again: a new id, never an old one");
}
