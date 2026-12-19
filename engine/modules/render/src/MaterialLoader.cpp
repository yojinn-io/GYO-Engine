// The material file loader (render-pipeline declaration 18.3 point 7): a material file's JSON to a Material3d whose
// shader and textures are references the store loads with it.
#include "engine/render/MaterialLoader.hpp"

#include <string>
#include <utility>
#include <vector>

#include "engine/json/Document.hpp"

namespace GYO::Engine::Render {
namespace {

using Failure = Asset::LoaderFailure<MaterialLoaderCode>;

Base::Err<Failure> Fail(const MaterialLoaderCode code, const char* message, const Asset::LoadContext& context, const std::string& detail) {
    return Base::Err(Failure::Make(code, message, context.Id().Text() + " (" + context.Path() + "): " + detail));
}

Base::Err<Failure> BadMember(const Asset::LoadContext& context, const std::string& detail) {
    return Fail(MaterialLoaderCode::BadMember, "a material file's member is not as version 1 has it", context, detail);
}

std::optional<std::string> StringOf(const Json::Value& value) {
    const auto text = value.AsString();
    return text ? std::optional<std::string>(std::string(*text)) : std::nullopt;
}

// A parameter's values: one number, or an array of numbers.
std::optional<std::vector<double>> NumbersOf(const Json::Value& value) {
    if (const auto number = value.AsDouble()) return std::vector<double>{*number};
    const auto array = value.AsArray();
    if (!array || array->Size() == 0) return std::nullopt;
    std::vector<double> numbers;
    for (const Json::Value element : *array) {
        const auto number = element.AsDouble();
        if (!number) return std::nullopt;
        numbers.push_back(*number);
    }
    return numbers;
}

} // namespace

Base::Result<MaterialLoaderSettings, Asset::LoaderFailure<MaterialLoaderCode>> MaterialLoader::ParseSettings(
    const std::optional<std::string_view> settingsJson) const {
    if (settingsJson && *settingsJson != "{}") {
        return Base::Err(Failure::Make(MaterialLoaderCode::BadSettings, "a material file has no settings", std::string(*settingsJson)));
    }
    return MaterialLoaderSettings{};
}

Base::Result<Material3d, Asset::LoaderFailure<MaterialLoaderCode>> MaterialLoader::Load(const std::span<const std::byte> bytes,
                                                                                      const MaterialLoaderSettings& /*settings*/,
                                                                                      Asset::LoadContext& context) const {
    const auto document = Json::Parse(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    if (!document) return Fail(MaterialLoaderCode::NotJson, "a material file is JSON", context, document.error().message);
    const auto root = document->Root().AsObject();
    if (!root) return Fail(MaterialLoaderCode::NotJson, "a material file is a JSON object", context, "the root");
    const std::optional<Json::Value> version = root->Find("version");
    const bool versionOne = version && version->AsInt64() && *version->AsInt64() == kVersion;
    if (!versionOne) return Fail(MaterialLoaderCode::UnknownVersion, "a material file of version 1", context, "version");
    Material3d material;
    bool hasShader = false;
    for (const Json::Member member : *root) {
        const std::string key(member.key);
        if (key == "version") continue;
        if (key == "shader") {
            if (const std::optional<std::string> id = StringOf(member.value)) {
                if (id->empty()) return BadMember(context, "shader: an empty id");
                material.shader = context.Reference<ShaderData>(Asset::AssetId(*id));
            } else {
                const auto object = member.value.AsObject();
                const std::optional<Json::Value> builtin = object && object->Size() == 1 ? object->Find("builtin") : std::nullopt;
                if (!builtin || !builtin->AsObject()) return BadMember(context, "shader: an asset id, or {\"builtin\": {\"encoded\", \"linear\"}}");
                const auto names = builtin->AsObject();
                std::string encoded;
                std::string linear;
                for (const Json::Member name : *names) {
                    const std::optional<std::string> text = StringOf(name.value);
                    if (!text || (name.key != "encoded" && name.key != "linear")) return BadMember(context, "shader.builtin: encoded and linear names");
                    (name.key == "encoded" ? encoded : linear) = *text;
                }
                material.shader = MaterialShaderOf(encoded, linear);
            }
            hasShader = true;
        } else if (key == "parameters") {
            const auto object = member.value.AsObject();
            if (!object) return BadMember(context, "parameters: an object of names");
            std::vector<NamedParameter> named;
            for (const Json::Member parameter : *object) {
                const std::optional<std::vector<double>> values = NumbersOf(parameter.value);
                if (!values) return BadMember(context, "parameters." + std::string(parameter.key) + ": a number or an array of numbers");
                named.push_back(NamedParameter{std::string(parameter.key), *values});
            }
            material.parameters = std::move(named);
        } else if (key == "textures") {
            const auto array = member.value.AsArray();
            if (!array) return BadMember(context, "textures: an array");
            for (const Json::Value element : *array) {
                const auto object = element.AsObject();
                if (!object) return BadMember(context, "textures: objects");
                MaterialTexture texture;
                bool hasImage = false;
                for (const Json::Member field : *object) {
                    const std::optional<std::string> text = StringOf(field.value);
                    if (field.key == "image" && text && !text->empty()) {
                        texture.image = context.Reference<Image::ImageData>(Asset::AssetId(*text));
                        hasImage = true;
                    } else if (field.key == "filter" && text && (*text == "linear" || *text == "nearest")) {
                        texture.filter = *text == "linear" ? TextureFilter::Linear : TextureFilter::Nearest;
                    } else if (field.key == "format" && text && (*text == "rgba8_unorm" || *text == "rgba8_unorm_srgb")) {
                        texture.format = *text == "rgba8_unorm_srgb" ? TextureFormat::Rgba8UnormSrgb : TextureFormat::Rgba8Unorm;
                    } else {
                        return BadMember(context, "textures: {\"image\": <id>, \"filter\": \"linear\" | \"nearest\", \"format\": \"rgba8_unorm\" | \"rgba8_unorm_srgb\"}");
                    }
                }
                if (!hasImage) return BadMember(context, "textures: each names its image");
                material.textures.push_back(std::move(texture));
            }
        } else if (key == "blend") {
            const std::optional<std::string> text = StringOf(member.value);
            if (!text || (*text != "opaque" && *text != "alpha" && *text != "add")) {
                return BadMember(context, "blend: \"opaque\", \"alpha\" or \"add\"");
            }
            material.blend = *text == "alpha" ? BlendMode::Alpha : (*text == "add" ? BlendMode::Add : BlendMode::Opaque);
        } else if (key == "depth_test" || key == "depth_write") {
            const auto flag = member.value.AsBool();
            if (!flag) return BadMember(context, key + ": true or false");
            if (key == "depth_test") {
                material.depthTest = *flag;
            } else {
                material.depthWrite = *flag;
            }
        } else if (key == "cull") {
            const std::optional<std::string> text = StringOf(member.value);
            if (!text || (*text != "none" && *text != "back")) return BadMember(context, "cull: \"none\" or \"back\"");
            material.cull = *text == "back" ? CullMode::Back : CullMode::None;
        } else {
            return BadMember(context, "unknown member \"" + key + "\"");
        }
    }
    if (!hasShader) return BadMember(context, "shader is required");
    // A built-in shader has no reflection to lay named parameters out by: refused here, not at every frame.
    if (const auto* named = std::get_if<std::vector<NamedParameter>>(&material.parameters);
        named != nullptr && std::holds_alternative<MaterialShader>(material.shader)) {
        return BadMember(context, "parameters: a built-in shader takes none by name");
    }
    return material;
}

} // namespace GYO::Engine::Render
