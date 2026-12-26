#include "JsonRead.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <cstddef>
#include <utility>

namespace editor::detail {
namespace {

namespace Base = GYO::Engine::Base;

constexpr std::int64_t kVersion = 1;

Error Missing(const std::string_view kind, const std::string_view key, const std::string_view where) {
    return Invalid("a member is missing or is not " + std::string(kind), Join(where, key));
}

} // namespace

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidFormat, std::move(message), std::move(where));
}

std::string Join(const std::string_view where, const std::string_view member) {
    std::string joined(where);
    if (!joined.empty() && !member.empty()) joined += '.';
    return joined += member;
}

Result<Json::Document> ReadFormat(const std::string_view text, const std::string_view schema, const std::string_view what) {
    auto document = Json::Parse(text);
    if (!document) return Base::Err(Invalid("not JSON", Base::CauseDetail(document.error(), what)));
    const auto root = document->Root().AsObject();
    if (!root) return Base::Err(Invalid("not a JSON object", std::string(what)));
    if (StringOf(*root, "schema") != schema) return Base::Err(Invalid("not " + std::string(schema), std::string(what)));
    const auto version = root->Find("version");
    if (!version || !version->AsInt64() || *version->AsInt64() != kVersion) {
        return Base::Err(Invalid("a version this editor does not read", std::string(what)));
    }
    return std::move(*document);
}

Result<std::string> RequireString(const Json::ObjectView& object, const std::string_view key, const std::string_view where) {
    auto text = StringOf(object, key);
    if (!text || text->empty()) return Base::Err(Missing("a text", key, where));
    return std::move(*text);
}

Result<Json::ArrayView> RequireArray(const Json::ObjectView& object, const std::string_view key, const std::string_view where) {
    const auto value = object.Find(key);
    if (!value || !value->AsArray()) return Base::Err(Missing("an array", key, where));
    return *value->AsArray();
}

Result<Json::ObjectView> RequireObject(const Json::ObjectView& object, const std::string_view key, const std::string_view where) {
    const auto value = object.Find(key);
    if (!value || !value->AsObject()) return Base::Err(Missing("an object", key, where));
    return *value->AsObject();
}

Result<std::uint64_t> RequireUint(const Json::ObjectView& object, const std::string_view key, const std::string_view where) {
    const auto value = object.Find(key);
    if (!value || !value->AsUint64()) return Base::Err(Missing("a whole number", key, where));
    return *value->AsUint64();
}

std::optional<std::string> StringOf(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    if (!value) return std::nullopt;
    const auto text = value->AsString();
    if (!text) return std::nullopt;
    return std::string(*text);
}

std::optional<double> NumberOf(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    if (!value) return std::nullopt;
    const auto number = value->AsDouble();
    if (!number) return std::nullopt;
    return *number;
}

bool TrueOf(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    if (!value) return false;
    const auto flag = value->AsBool();
    return flag && *flag;
}

std::optional<std::array<double, 3>> ThreeNumbers(const Json::Value& value) {
    const auto array = value.AsArray();
    if (!array || array->Size() != 3) return std::nullopt;
    std::array<double, 3> numbers{};
    std::size_t index = 0;
    for (const Json::Value element : *array) {
        const auto number = element.AsDouble();
        if (!number) return std::nullopt;
        numbers[index++] = *number;
    }
    return numbers;
}

LocalText LocalTextOf(const Json::Value& value) {
    const auto object = value.AsObject();
    if (!object) return {};
    return {StringOf(*object, "ja").value_or(""), StringOf(*object, "en").value_or("")};
}

std::string TextOf(const Json::Value& value) {
    std::string text;
    Json::Writer writer(text);
    Json::WriteValue(writer, value);
    // A parsed value is representable; only memory can fail.
    const auto finished = writer.Finish();
    GYO_ASSERT(finished.has_value());
    return text;
}

} // namespace editor::detail
