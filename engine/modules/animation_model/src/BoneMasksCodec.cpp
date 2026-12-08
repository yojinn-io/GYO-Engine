#include "engine/animation_model/BoneMasks.hpp"

#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

#include "engine/json/Document.hpp"

namespace GYO::Engine::AnimationModel {
namespace {

using Failure = BoneMasksFileFailure;
template <class T>
using Read = Base::Result<T, Failure>;

Base::Err<Failure> Broken(std::string message, std::string pointer) {
    return Base::Err(Failure::Make(BoneMasksFileCode::BadField, std::move(message), std::move(pointer)));
}

std::string Field(const std::string& path, const std::string_view key) { return path + "/" + std::string(key); }
std::string Index(const std::string& path, const std::size_t i) { return path + "/" + std::to_string(i); }

// An object whose keys are all among required and optional, with every required one present.
Read<Json::ObjectView> Object(const Json::Value& value, const std::string& path,
                              const std::initializer_list<std::string_view> required,
                              const std::initializer_list<std::string_view> optional) {
    const auto object = value.AsObject();
    if (!object) return Broken("not an object", path);
    for (const Json::Member member : *object) {
        bool known = false;
        for (const std::string_view key : required) known = known || key == member.key;
        for (const std::string_view key : optional) known = known || key == member.key;
        if (!known) return Broken("a field the contract does not have", Field(path, member.key));
    }
    for (const std::string_view key : required) {
        if (!object->Find(key)) return Broken("a required field is missing", Field(path, key));
    }
    return *object;
}

Read<std::string> Name(const Json::Value& value, const std::string& path) {
    const auto text = value.AsString();
    if (!text) return Broken("not a string", path);
    if (text->empty()) return Broken("an empty name", path);
    return std::string(*text);
}

Read<Json::ArrayView> Array(const Json::Value& value, const std::string& path) {
    const auto array = value.AsArray();
    if (!array) return Broken("not an array", path);
    return *array;
}

Read<std::vector<std::string>> Names(const Json::Value& value, const std::string& path) {
    auto array = Array(value, path);
    if (!array) return Base::Err(std::move(array).error());
    std::vector<std::string> out;
    std::size_t i = 0;
    for (const Json::Value item : *array) {
        auto name = Name(item, Index(path, i++));
        if (!name) return Base::Err(std::move(name).error());
        out.push_back(std::move(name).value());
    }
    return out;
}

Read<NamedMask> ReadMask(const Json::Value& value, const std::string& path) {
    auto object = Object(value, path, {"name"}, {"include", "exclude", "weights"});
    if (!object) return Base::Err(std::move(object).error());
    NamedMask mask;
    auto name = Name(*object->Find("name"), Field(path, "name"));
    if (!name) return Base::Err(std::move(name).error());
    mask.name = std::move(name).value();
    const std::pair<std::string_view, std::vector<std::string>*> lists[] = {{"include", &mask.spec.include},
                                                                            {"exclude", &mask.spec.exclude}};
    for (const auto& [key, list] : lists) {
        if (const auto item = object->Find(key)) {
            auto names = Names(*item, Field(path, key));
            if (!names) return Base::Err(std::move(names).error());
            *list = std::move(names).value();
        }
    }
    if (const auto weights = object->Find("weights")) {
        const std::string at = Field(path, "weights");
        auto array = Array(*weights, at);
        if (!array) return Base::Err(std::move(array).error());
        std::size_t i = 0;
        for (const Json::Value item : *array) {
            const std::string itemPath = Index(at, i++);
            auto entry = Object(item, itemPath, {"node", "weight"}, {});
            if (!entry) return Base::Err(std::move(entry).error());
            auto node = Name(*entry->Find("node"), Field(itemPath, "node"));
            if (!node) return Base::Err(std::move(node).error());
            const auto weight = entry->Find("weight")->AsDouble();
            if (!weight) return Broken("not a number", Field(itemPath, "weight"));
            if (!(std::abs(*weight) <= std::numeric_limits<float>::max())) {
                return Broken("a number past the range of a float", Field(itemPath, "weight"));
            }
            mask.spec.weights.emplace_back(std::move(node).value(), static_cast<float>(*weight));
        }
    }
    return mask;
}

} // namespace

Base::Result<BoneMasks, BoneMasksFileFailure> ParseBoneMasks(const std::string_view utf8Json) {
    auto parsed = Json::Parse(utf8Json);
    if (!parsed) return Base::Err(Failure::Make(BoneMasksFileCode::BadJson, "the text is not JSON", parsed.error().message));
    const Json::Document document = std::move(parsed).value();
    auto object = Object(document.Root(), "", {"schema", "version", "masks"}, {});
    if (!object) return Base::Err(std::move(object).error());
    const auto schema = object->Find("schema")->AsString();
    const Json::Value versionValue = *object->Find("version");
    const auto version = versionValue.AsInt64();
    const bool schemaMismatch = !schema || *schema != kBoneMasksSchema;
    if (schemaMismatch || !versionValue.IsIntegerLiteral() || !version || *version != kBoneMasksVersion) {
        return Base::Err(Failure::Make(BoneMasksFileCode::BadVersion,
                                       "not a " + std::string(kBoneMasksSchema) + " document of version " +
                                           std::to_string(kBoneMasksVersion),
                                       schemaMismatch ? "/schema" : "/version"));
    }
    auto masks = Array(*object->Find("masks"), "/masks");
    if (!masks) return Base::Err(std::move(masks).error());
    BoneMasks out;
    std::size_t i = 0;
    for (const Json::Value item : *masks) {
        auto mask = ReadMask(item, Index("/masks", i++));
        if (!mask) return Base::Err(std::move(mask).error());
        out.masks.push_back(std::move(mask).value());
    }
    return out;
}

} // namespace GYO::Engine::AnimationModel
