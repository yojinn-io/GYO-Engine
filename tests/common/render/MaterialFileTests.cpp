// Named parameters and material files (render-pipeline declaration 18.3 points 6 and 7, Design Invariant RD-16): the
// parameters laid out by a game shader's reflection (PackParameters, as Godot's ShaderMaterial does) and the material
// file loader (MaterialLoader). Data only. Tags "[mf-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <variant>
#include <vector>

#include "engine/asset/LoadContext.hpp"
#include "engine/render/MaterialLoader.hpp"
#include "engine/render/Pipeline3d.hpp"

namespace R = GYO::Engine::Render;
namespace A = GYO::Engine::Asset;

namespace {

// A shader's parameters: tint (float4 at 0), time (float at 16), mode (int at 20), count (uint at 24), extra (float4x4
// at 32): 96 bytes, as HLSL packs such a cbuffer.
R::ShaderLayout Layout() {
    R::ShaderLayout layout;
    layout.parameterBytes = 96;
    layout.parameters = {{"tint", 0, R::ShaderParameterType::Float4},
                         {"time", 16, R::ShaderParameterType::Float},
                         {"mode", 20, R::ShaderParameterType::Int},
                         {"count", 24, R::ShaderParameterType::Uint},
                         {"extra", 32, R::ShaderParameterType::Float4x4}};
    return layout;
}

float FloatAt(const std::vector<std::uint8_t>& bytes, const std::size_t offset) {
    float value = 0.0F;
    std::memcpy(&value, bytes.data() + offset, sizeof value);
    return value;
}

std::int32_t IntAt(const std::vector<std::uint8_t>& bytes, const std::size_t offset) {
    std::int32_t value = 0;
    std::memcpy(&value, bytes.data() + offset, sizeof value);
    return value;
}

std::vector<std::byte> Bytes(const std::string& text) {
    std::vector<std::byte> bytes(text.size());
    std::memcpy(bytes.data(), text.data(), text.size());
    return bytes;
}

} // namespace

TEST_CASE("render material: named parameters go at their offsets as their types' elements; the rest is zero") {
    R::MaterialReport report;
    const std::vector<std::uint8_t> bytes =
        R::PackParameters({{"tint", {0.5, 0.25, 1.0, 1.0}}, {"mode", {-3}}, {"count", {7}}, {"extra", std::vector<double>(16, 2.0)}}, Layout(), report);
    REQUIRE_MESSAGE(bytes.size() == 96, "[mf-size] the shader's parameters' size");
    CHECK_MESSAGE((FloatAt(bytes, 0) == 0.5F && FloatAt(bytes, 4) == 0.25F && FloatAt(bytes, 8) == 1.0F && FloatAt(bytes, 12) == 1.0F),
                  "[mf-float-offset] tint's four floats at 0");
    CHECK_MESSAGE((IntAt(bytes, 20) == -3 && IntAt(bytes, 24) == 7), "[mf-int-elements] mode and count as 32-bit integers at 20 and 24");
    CHECK_MESSAGE((FloatAt(bytes, 32) == 2.0F && FloatAt(bytes, 92) == 2.0F), "[mf-matrix] extra's sixteen floats from 32");
    CHECK_MESSAGE(FloatAt(bytes, 16) == 0.0F, "[mf-missing-zero] time, not given, is zero");
    CHECK_MESSAGE(report.parametersNotUsed == 0, "[mf-all-used] every one given used");
    R::ShaderLayout odd;
    odd.parameterBytes = 20;
    odd.parameters = {{"a", 0, R::ShaderParameterType::Float4}, {"b", 16, R::ShaderParameterType::Float}};
    CHECK_MESSAGE(R::PackParameters({}, odd, report).size() == 32, "[mf-size-lanes] rounded up to float4 lanes");
    R::ShaderLayout made;  // a ShaderData the author made (no loader checked it): a member past its size
    made.parameterBytes = 16;
    made.parameters = {{"far", 32, R::ShaderParameterType::Float4}};
    R::MaterialReport past;
    const std::vector<std::uint8_t> kept = R::PackParameters({{"far", {1, 1, 1, 1}}}, made, past);
    CHECK_MESSAGE((kept.size() == 16 && past.parametersNotUsed == 1), "[mf-past-buffer] a member past the buffer is not written, counted");
}

TEST_CASE("render material: a named parameter the shader has no fitting member for is not used, counted, and named") {
    R::MaterialReport report;
    const std::vector<std::uint8_t> bytes = R::PackParameters(
        {{"tint", {1.0, 1.0, 1.0, 1.0}}, {"glow", {1.0}}, {"time", {1.0, 2.0}}, {"mode", {1.5}}, {"count", {-1}}}, Layout(), report);
    CHECK_MESSAGE((report.parametersNotUsed == 4 && report.lastParameterNotUsed == "count"),
                  "[mf-not-used-counted] glow (no member), time (two values), mode (not whole), count (negative): four, the last named");
    CHECK_MESSAGE((FloatAt(bytes, 0) == 1.0F && FloatAt(bytes, 16) == 0.0F && IntAt(bytes, 20) == 0 && IntAt(bytes, 24) == 0),
                  "[mf-not-used-zero] the fitting one written; the others' members left zero");
}

TEST_CASE("render material: a material file's members become the material, its shader and images references") {
    A::LoadContext context(A::AssetId("material.panel"), "materials/panel.json", R::MaterialLoader::kDefaultMaxBytes);
    const auto loaded = R::MaterialLoader{}.Load(
        Bytes(R"({"version": 1, "shader": "shader.panel", "parameters": {"tint": [1, 0.5, 0, 1], "time": 2},
                 "textures": [{"image": "ui.panel", "filter": "nearest", "format": "rgba8_unorm_srgb"}, {"image": "ui.mask"}],
                 "blend": "alpha", "depth_test": false, "depth_write": true, "cull": "back"})"),
        R::MaterialLoaderSettings{}, context);
    REQUIRE_MESSAGE(loaded.has_value(), (loaded ? std::string() : loaded.error().message + ": " + loaded.error().detail));
    const auto* shader = std::get_if<A::AssetRef<R::ShaderData>>(&loaded->shader);
    CHECK_MESSAGE((shader != nullptr && shader->Id() == A::AssetId("shader.panel")), "[mf-file-shader] the shader a reference by its id");
    const auto* named = std::get_if<std::vector<R::NamedParameter>>(&loaded->parameters);
    CHECK_MESSAGE((named != nullptr && *named == std::vector<R::NamedParameter>{{"tint", {1, 0.5, 0, 1}}, {"time", {2}}}),
                  "[mf-file-parameters] the parameters by name, a lone number as one value");
    REQUIRE(loaded->textures.size() == 2);
    const auto* image = std::get_if<A::AssetRef<GYO::Engine::Image::ImageData>>(&loaded->textures[0].image);
    CHECK_MESSAGE((image != nullptr && image->Id() == A::AssetId("ui.panel") && loaded->textures[0].filter == R::TextureFilter::Nearest &&
                   loaded->textures[1].filter == R::TextureFilter::Linear),
                  "[mf-file-textures] the textures in order, references by id, linear unless said");
    CHECK_MESSAGE((loaded->textures[0].format == R::TextureFormat::Rgba8UnormSrgb && loaded->textures[1].format == R::TextureFormat::Rgba8Unorm),
                  "[mf-file-format] a texture's format as given, Rgba8Unorm unless said (B4's MaterialTexture::format)");
    CHECK_MESSAGE((loaded->blend == R::BlendMode::Alpha && !loaded->depthTest && loaded->depthWrite == std::optional<bool>{true} &&
                   loaded->cull == R::CullMode::Back),
                  "[mf-file-state] the blend, depth and cull");
    CHECK_MESSAGE(context.References().size() == 3, "[mf-file-references] the shader and the two images declared to the store");
}

TEST_CASE("render material: a material file's defaults, and a built-in shader by its names") {
    A::LoadContext context(A::AssetId("material.plain"), "materials/plain.json", R::MaterialLoader::kDefaultMaxBytes);
    const auto loaded = R::MaterialLoader{}.Load(Bytes(R"({"version": 1, "shader": {"builtin": {"encoded": "mesh3d.frag", "linear": "mesh3d_linear.frag"}}})"),
                                                 R::MaterialLoaderSettings{}, context);
    REQUIRE(loaded.has_value());
    const auto* names = std::get_if<R::MaterialShader>(&loaded->shader);
    CHECK_MESSAGE((names != nullptr && names->variants == std::vector<R::NamedShaderVariant>{{R::FragmentKey(R::ColourSpace::Encoded), "mesh3d.frag"}, {R::FragmentKey(R::ColourSpace::Encoded, true), "mesh3d_dither.frag"}, {R::FragmentKey(R::ColourSpace::Linear), "mesh3d_linear.frag"}, {R::FragmentKey(R::ColourSpace::Linear, true), "mesh3d_linear_dither.frag"}}), "[mf-file-builtin] the built-in names, each with its dithered variant (as a material the C++ side makes)");
    const auto* bytes = std::get_if<std::vector<std::uint8_t>>(&loaded->parameters);
    CHECK_MESSAGE((bytes != nullptr && bytes->empty() && loaded->textures.empty() && loaded->blend == R::BlendMode::Opaque && loaded->depthTest &&
                   !loaded->depthWrite.has_value() && loaded->cull == R::CullMode::None),
                  "[mf-file-defaults] as Material3d's: no parameters, no textures, opaque, depth tested, written by its blend, no cull");
    CHECK(context.References().empty());
}

TEST_CASE("render material: a material file's blend \"add\" is BlendMode::Add, in version 1") {
    A::LoadContext context(A::AssetId("material.spark"), "materials/spark.json", R::MaterialLoader::kDefaultMaxBytes);
    const auto loaded = R::MaterialLoader{}.Load(Bytes(R"({"version": 1, "shader": {"builtin": {"encoded": "mesh3d.frag"}}, "blend": "add"})"),
                                                 R::MaterialLoaderSettings{}, context);
    REQUIRE_MESSAGE(loaded.has_value(), (loaded ? std::string() : loaded.error().message + ": " + loaded.error().detail));
    CHECK_MESSAGE(loaded->blend == R::BlendMode::Add, "[mf-add] \"add\" read as Add");
    CHECK_MESSAGE(!loaded->depthWrite.has_value(), "[mf-add] its depth written by its blend (not, for a blended one)");
}

TEST_CASE("render material: a material file that is not one, of another version, or with a member version 1 does not have is refused") {
    struct Case {
        const char* text;
        R::MaterialLoaderCode code;
        const char* tag;
    };
    for (const Case& c : {Case{"not json", R::MaterialLoaderCode::NotJson, "[mf-not-json]"},
                          Case{"[1]", R::MaterialLoaderCode::NotJson, "[mf-not-object]"},
                          Case{R"({"shader": "s"})", R::MaterialLoaderCode::UnknownVersion, "[mf-no-version]"},
                          Case{R"({"version": 2, "shader": "s"})", R::MaterialLoaderCode::UnknownVersion, "[mf-version-2]"},
                          Case{R"({"version": 1})", R::MaterialLoaderCode::BadMember, "[mf-no-shader]"},
                          Case{R"({"version": 1, "shader": "s", "colour": [1]})", R::MaterialLoaderCode::BadMember, "[mf-unknown-member]"},
                          Case{R"({"version": 1, "shader": "s", "blend": "multiply"})", R::MaterialLoaderCode::BadMember, "[mf-bad-blend]"},
                          Case{R"({"version": 1, "shader": "s", "textures": [{"filter": "linear"}]})", R::MaterialLoaderCode::BadMember, "[mf-texture-no-image]"},
                          Case{R"({"version": 1, "shader": "s", "parameters": {"tint": "red"}})", R::MaterialLoaderCode::BadMember, "[mf-bad-parameter]"},
                          Case{R"({"version": 1, "shader": {"builtin": {"encoded": "mesh3d.frag"}}, "parameters": {"tint": [1]}})",
                               R::MaterialLoaderCode::BadMember, "[mf-builtin-named]"}}) {
        A::LoadContext context(A::AssetId("material.bad"), "materials/bad.json", R::MaterialLoader::kDefaultMaxBytes);
        const auto loaded = R::MaterialLoader{}.Load(Bytes(c.text), R::MaterialLoaderSettings{}, context);
        CHECK_MESSAGE((!loaded.has_value() && loaded.error().code == c.code), c.tag << " " << c.text);
    }
    CHECK_FALSE(R::MaterialLoader{}.ParseSettings(std::string_view(R"({"x": 1})")).has_value());
}
