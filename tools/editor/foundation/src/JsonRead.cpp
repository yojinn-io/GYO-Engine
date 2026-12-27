#include "editor/foundation/JsonRead.hpp"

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

template <class Read, class Into>
Result<void> ReadOptional(const Json::ObjectView& object, const std::string_view key, const std::string_view where,
                          const std::string_view kind, const Read as, Into& into) {
    const auto value = object.Find(key);
    if (!value) return {};
    const auto read = ((*value).*as)();
    if (!read) return Base::Err(Missing(kind, key, where));
    into = *read;
    return {};
}

std::string StringOr(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    const auto text = value ? value->AsString() : Json::JsonResult<std::string_view>(std::string_view());
    return std::string(text ? *text : std::string_view());
}

// Writes the object with the member at the path changed.
void WriteChanged(Json::Writer& writer, const std::optional<Json::ObjectView>& object, const std::string_view path,
                  const std::optional<Json::Value>& value) {
    const std::size_t dot = path.find('.');
    const std::string_view first = path.substr(0, dot);
    const auto change = [&](const std::optional<Json::Value>& old) {
        if (dot != std::string_view::npos) {
            std::optional<Json::ObjectView> inner;
            if (old && old->AsObject()) inner = *old->AsObject();
            writer.Key(first);
            if (!inner && !value) return Json::WriteValue(writer, *old); // nothing in it to take out
            WriteChanged(writer, inner, path.substr(dot + 1), value);
        } else if (value) {
            writer.Key(first);
            Json::WriteValue(writer, *value);
        }
    };
    writer.BeginObject();
    bool found = false;
    if (object) {
        for (const Json::Member member : *object) {
            if (member.key == first) {
                found = true;
                change(member.value);
            } else {
                writer.Key(member.key);
                Json::WriteValue(writer, member.value);
            }
        }
    }
    if (!found && value) change(std::nullopt);
    writer.EndObject();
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
    if (StringOr(*root, "schema") != schema) return Base::Err(Invalid("not " + std::string(schema), std::string(what)));
    const auto version = root->Find("version");
    if (!version || !version->AsInt64() || *version->AsInt64() != kVersion) {
        return Base::Err(Invalid("a version this editor does not read", std::string(what)));
    }
    return std::move(*document);
}

Result<std::string> RequireString(const Json::ObjectView& object, const std::string_view key, const std::string_view where) {
    std::string text = StringOr(object, key);
    if (text.empty()) return Base::Err(Missing("a text", key, where));
    return text;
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

Result<void> Optional(const Json::ObjectView& object, const std::string_view key, const std::string_view where, bool& into) {
    return ReadOptional(object, key, where, "true or false", &Json::Value::AsBool, into);
}

Result<void> Optional(const Json::ObjectView& object, const std::string_view key, const std::string_view where,
                      std::optional<double>& into) {
    return ReadOptional(object, key, where, "a number", &Json::Value::AsDouble, into);
}

Result<void> Optional(const Json::ObjectView& object, const std::string_view key, const std::string_view where,
                      std::optional<std::uint64_t>& into) {
    return ReadOptional(object, key, where, "a whole number", &Json::Value::AsUint64, into);
}

Result<void> Optional(const Json::ObjectView& object, const std::string_view key, const std::string_view where,
                      std::optional<std::string>& into) {
    return ReadOptional(object, key, where, "a text", &Json::Value::AsString, into);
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
    return {StringOr(*object, "ja"), StringOr(*object, "en")};
}

Result<std::string> WithMember(const std::string_view object, const std::string_view path, const std::optional<std::string_view> value) {
    const auto document = Json::Parse(object);
    if (!document || !document->Root().AsObject()) return Base::Err(Invalid("not a JSON object", std::string(path)));
    std::optional<Json::Document> given;
    if (value) {
        auto parsed = Json::Parse(*value);
        if (!parsed) return Base::Err(Invalid("not a JSON value", Base::CauseDetail(parsed.error(), path)));
        given = std::move(*parsed);
    }
    std::string text;
    Json::Writer writer(text);
    WriteChanged(writer, *document->Root().AsObject(), path, given ? std::optional(given->Root()) : std::nullopt);
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Invalid("cannot be written", Base::CauseDetail(finished.error(), path)));
    }
    return text;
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
