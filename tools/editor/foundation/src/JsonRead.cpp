#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <span>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace editor::detail {
namespace {

namespace Base = GYO::Engine::Base;

constexpr std::int64_t kVersion = 1;

// What fits in here is one line of a file, so that a row of a table is one, and a change of it shows as one.
constexpr std::size_t kWidth = 120;
constexpr std::size_t kIndent = 2;

std::string OneLine(const Json::Value& value) {
    std::string text;
    Json::Writer writer(text, {.indent = kIndent, .lines = 0});
    Json::WriteValue(writer, value);
    // A parsed value is representable; only memory can fail.
    const auto finished = writer.Finish();
    GYO_ASSERT(finished.has_value());
    return text;
}

// before: how much of its first line is taken. The whole file is never one line.
void Print(std::string& text, const Json::Value& value, const std::size_t depth, const std::size_t before) {
    const auto object = value.AsObject();
    const auto list = value.AsArray();
    const std::string line = OneLine(value);
    const bool hasParts = (object && object->Size() > 0) || (list && list->Size() > 0);
    if (!hasParts || (depth > 0 && before + line.size() <= kWidth)) {
        text += line;
        return;
    }
    const std::string indent((depth + 1) * kIndent, ' ');
    const char* between = "\n";
    const auto print = [&](const std::string& key, const Json::Value& one) {
        text += std::exchange(between, ",\n") + indent + key;
        Print(text, one, depth + 1, indent.size() + key.size());
    };
    text += object ? '{' : '[';
    if (object) {
        for (const Json::Member member : *object) print(Quoted(member.key) + ": ", member.value);
    } else {
        for (const Json::Value one : *list) print("", one);
    }
    text += "\n" + std::string(depth * kIndent, ' ') + (object ? '}' : ']');
}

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

template <class T>
std::optional<T> OrNone(const Json::JsonResult<T>& read) {
    return read ? std::optional(*read) : std::nullopt;
}

// Whether the steps go into a list only by a place it has; adds: one after its last is one too.
bool IsPlace(std::optional<Json::Value> at, const std::span<const PathStep> steps, const bool adds) {
    for (std::size_t index = 0; index < steps.size(); ++index) {
        if (const auto* place = std::get_if<std::size_t>(&steps[index])) {
            const auto list = at ? OrNone(at->AsArray()) : std::nullopt;
            if (!list || *place > list->Size()) return false;
            if (*place == list->Size()) return adds && index + 1 == steps.size();
            auto one = list->begin();
            for (std::size_t left = *place; left > 0; --left) ++one;
            at = *one;
        } else {
            if (at && at->AsArray()) return false; // a list would be gone for one member
            const auto object = at ? OrNone(at->AsObject()) : std::nullopt;
            at = object ? object->Find(std::get<std::string_view>(steps[index])) : std::nullopt;
        }
    }
    return true;
}

// Writes old with what is at the steps, which IsPlace, changed.
void WriteChanged(Json::Writer& writer, const std::optional<Json::Value>& old, const std::span<const PathStep> steps,
                  const std::optional<Json::Value>& value) {
    const auto writeAt = [&](const std::optional<Json::Value>& was) {
        if (steps.size() > 1) WriteChanged(writer, was, steps.subspan(1), value);
        else Json::WriteValue(writer, *value);
    };
    const bool takesOut = steps.size() == 1 && !value;
    if (const auto* place = std::get_if<std::size_t>(&steps.front())) {
        const Json::ArrayView list = *old->AsArray();
        writer.BeginArray();
        std::size_t at = 0;
        for (const Json::Value one : list) {
            if (at++ != *place) Json::WriteValue(writer, one);
            else if (!takesOut) writeAt(one);
        }
        if (*place == at) writeAt(std::nullopt);
        writer.EndArray();
        return;
    }
    const std::string_view name = std::get<std::string_view>(steps.front());
    const auto object = old ? OrNone(old->AsObject()) : std::nullopt;
    if (old && !object && !value) return Json::WriteValue(writer, *old); // nothing in it to take out
    writer.BeginObject();
    bool found = false;
    if (object) {
        for (const Json::Member member : *object) {
            found |= member.key == name;
            if (member.key == name && takesOut) continue;
            writer.Key(member.key);
            if (member.key == name) writeAt(member.value);
            else Json::WriteValue(writer, member.value);
        }
    }
    if (!found && value) {
        writer.Key(name);
        writeAt(std::nullopt);
    }
    writer.EndObject();
}

} // namespace

std::optional<std::vector<PathStep>> StepsOf(std::string_view path) {
    std::vector<PathStep> steps;
    for (bool isMember = true; isMember || !path.empty();) {
        if (isMember) {
            const std::size_t end = std::min(path.find_first_of(".["), path.size());
            if (end == 0) return std::nullopt;
            steps.emplace_back(path.substr(0, end));
            path.remove_prefix(end);
            isMember = false;
        } else if (path.front() == '.') {
            path.remove_prefix(1);
            isMember = true;
        } else {
            std::size_t place = 0;
            const char* const end = path.data() + path.size();
            const auto [stop, wrong] = std::from_chars(path.data() + 1, end, place);
            if (path.front() != '[' || wrong != std::errc{} || stop == end || *stop != ']') return std::nullopt;
            steps.emplace_back(place);
            path.remove_prefix(static_cast<std::size_t>(stop - path.data()) + 1);
        }
    }
    return steps;
}

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidFormat, std::move(message), std::move(where));
}

std::string Join(const std::string_view where, const std::string_view member) {
    std::string joined(where);
    if (!joined.empty() && !member.empty()) joined += '.';
    return joined += member;
}

std::string JoinPlace(const std::string_view list, const std::size_t index) {
    return std::string(list) + "[" + std::to_string(index) + "]";
}

std::string StringOr(const Json::ObjectView& object, const std::string_view key) {
    const auto value = object.Find(key);
    const auto text = value ? value->AsString() : Json::JsonResult<std::string_view>(std::string_view());
    return std::string(text ? *text : std::string_view());
}

std::string Quoted(const std::string_view text) {
    std::string quoted;
    Json::Writer writer(quoted);
    writer.String(text);
    (void)writer.Finish();
    return quoted;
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
                      std::optional<bool>& into) {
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
    const auto steps = StepsOf(path);
    if (!steps || !IsPlace(document->Root(), *steps, value.has_value())) return Base::Err(Invalid("no such place", std::string(path)));
    std::string text;
    Json::Writer writer(text);
    WriteChanged(writer, document->Root(), *steps, given ? std::optional(given->Root()) : std::nullopt);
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

std::string FileText(const Json::Value& value) {
    std::string text;
    Print(text, value, 0, 0);
    return text += '\n';
}

} // namespace editor::detail
