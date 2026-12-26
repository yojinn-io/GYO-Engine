#include "editor/foundation/Values.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <numbers>
#include <string_view>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

std::string NumberText(const double value) {
    char text[32];
    const auto end = std::to_chars(std::begin(text), std::end(text), value);
    return {text, end.ptr};
}

// A bound as the author sees the field: an angle in degrees.
std::string BoundText(const Field& field, const double bound) {
    if (field.type != FieldType::Angle) return NumberText(bound);
    return NumberText(std::round(bound * 180 / std::numbers::pi * 100) / 100) + "°";
}

std::optional<Phrase> NumberProblem(const Field& field, const Json::Value& value) {
    const auto number = value.AsDouble();
    if (!number) return Phrase{"check.type", {}};
    // The game reads whole numbers as written: 150.0 is not one.
    if (field.type == FieldType::Integer && !value.IsIntegerLiteral()) return Phrase{"check.whole", {}};
    if (field.min && *number < *field.min) return Phrase{"check.min", {{"min", BoundText(field, *field.min)}}};
    if (field.max && *number > *field.max) return Phrase{"check.max", {{"max", BoundText(field, *field.max)}}};
    if (field.above && *number <= *field.above) return Phrase{"check.above", {{"above", BoundText(field, *field.above)}}};
    if (field.nonzero && *number == 0) return Phrase{"check.nonzero", {}};
    return std::nullopt;
}

std::optional<Phrase> TextProblem(const Field& field, const std::string_view text) {
    const bool id = field.type == FieldType::Id;
    if (text.size() < std::max<std::uint64_t>(field.minBytes.value_or(0), id ? 1 : 0)) return Phrase{"check.short", {}};
    if (field.maxBytes && text.size() > *field.maxBytes) return Phrase{"check.long", {}};
    if (id && text.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string_view::npos) {
        return Phrase{"check.id", {}};
    }
    return std::nullopt;
}

std::optional<Phrase> ThreeProblem(const Field& field, const Json::Value& value) {
    const auto three = detail::ThreeNumbers(value);
    if (!three) return Phrase{"check.type", {}};
    for (const double number : *three) {
        if (field.type == FieldType::Size && number <= 0) return Phrase{"check.above", {{"above", "0"}}};
        if (field.type == FieldType::Color && number < 0) return Phrase{"check.min", {{"min", "0"}}};
        if (field.type == FieldType::Color && number > 1) return Phrase{"check.max", {{"max", "1"}}};
    }
    return std::nullopt;
}

// What is wrong with one value; a group's are its fields'.
std::optional<Phrase> ValueProblem(const Field& field, const Json::Value& value, const ListIds& lists) {
    switch (field.type) {
    case FieldType::Number:
    case FieldType::Integer:
    case FieldType::Angle: return NumberProblem(field, value);
    case FieldType::Boolean: return value.AsBool() ? std::nullopt : std::optional(Phrase{"check.type", {}});
    case FieldType::Position:
    case FieldType::Size:
    case FieldType::Color: return ThreeProblem(field, value);
    case FieldType::Raw: return std::nullopt;
    case FieldType::Group: return value.AsObject() ? std::nullopt : std::optional(Phrase{"check.type", {}});
    case FieldType::Text:
    case FieldType::Id:
    case FieldType::Choice:
    case FieldType::Reference: break;
    }
    const auto text = value.AsString();
    if (!text) return Phrase{"check.type", {}};
    if (field.type == FieldType::Choice) {
        const bool known = std::ranges::find(field.choices, *text, &Choice::value) != field.choices.end();
        return known ? std::nullopt : std::optional(Phrase{"check.choice", {}});
    }
    if (field.type == FieldType::Reference) {
        const auto list = lists.find(field.list);
        const bool known = list == lists.end() || std::ranges::find(list->second, *text) != list->second.end();
        return known ? std::nullopt : std::optional(Phrase{"check.reference", {{"id", std::string(*text)}}});
    }
    return TextProblem(field, *text);
}

void Check(const std::vector<Field>& fields, const Json::ObjectView& data, const ListIds& lists, const std::string& where,
           Problems& problems);

void CheckOne(const Field& field, const Json::Value& value, const ListIds& lists, std::string member, Problems& problems) {
    if (auto wrong = ValueProblem(field, value, lists)) {
        problems.push_back({.member = std::move(member), .message = std::move(*wrong)});
    } else if (field.type == FieldType::Group) {
        Check(field.fields, *value.AsObject(), lists, member, problems);
    }
}

void Check(const std::vector<Field>& fields, const Json::ObjectView& data, const ListIds& lists, const std::string& where,
           Problems& problems) {
    for (const Field& field : fields) {
        std::string member = detail::Join(where, field.name);
        if (const auto value = data.Find(field.name)) {
            CheckOne(field, *value, lists, std::move(member), problems);
        } else if (!field.optional) {
            problems.push_back({.member = std::move(member), .message = Phrase{"check.missing", {}}});
        }
    }
}

// Writes the members a new one has, or says which has nothing to start with.
std::optional<Problem> WriteNew(Json::Writer& writer, const Kind& kind, const std::vector<Field>& fields,
                                const Placement& place, const ListIds& lists, const std::string& where) {
    for (const Field& field : fields) {
        const std::string member = detail::Join(where, field.name);
        const bool at = where.empty() && field.name == kind.at;
        const bool yaw = where.empty() && field.name == kind.yaw && place.yaw;
        if (field.optional && !at && !yaw) continue;
        writer.Key(field.name);
        if (at) {
            writer.BeginArray();
            for (const double number : place.at) writer.Double(number);
            writer.EndArray();
        } else if (yaw) {
            writer.Double(*place.yaw);
        } else if (field.initial) {
            // Checked when the description was read.
            Json::WriteValue(writer, Json::Parse(*field.initial)->Root());
        } else if (field.type == FieldType::Reference) {
            const auto list = lists.find(field.list);
            if (list == lists.end() || list->second.empty()) {
                return Problem{.member = member, .message = Phrase{"place.list", {{"list", field.list}}}};
            }
            writer.String(list->second.front());
        } else if (field.type == FieldType::Group) {
            writer.BeginObject();
            if (auto missing = WriteNew(writer, kind, field.fields, place, lists, member)) return missing;
            writer.EndObject();
        } else {
            return Problem{.member = member, .message = Phrase{"place.copy", {}}};
        }
    }
    return std::nullopt;
}

} // namespace

Problems CheckValues(const std::vector<Field>& fields, const Json::ObjectView& data, const ListIds& lists) {
    Problems problems;
    Check(fields, data, lists, "", problems);
    return problems;
}

Problems CheckValue(const Field& field, const Json::Value& value, const ListIds& lists) {
    Problems problems;
    CheckOne(field, value, lists, field.name, problems);
    return problems;
}

std::optional<Problem> WhyNoNew(const Kind& kind, const ListIds& lists) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    return WriteNew(writer, kind, kind.fields, {}, lists, "");
}

std::optional<std::string> StartValue(const Field& field, const ListIds& lists) {
    if (field.initial) return field.initial;
    switch (field.type) {
    case FieldType::Number:
    case FieldType::Integer:
    case FieldType::Angle: {
        const double least = field.min.value_or(field.above ? *field.above + 1 : 0);
        const double start = field.nonzero && least == 0 ? 1 : least;
        return NumberText(field.max ? std::min(start, *field.max) : start);
    }
    case FieldType::Boolean: return "false";
    case FieldType::Text:
    case FieldType::Id: return "\"\"";
    case FieldType::Position: return "[0, 0, 0]";
    case FieldType::Size: return "[1, 1, 1]";
    case FieldType::Color: return "[0.5, 0.5, 0.5]";
    case FieldType::Choice:
    case FieldType::Reference:
    case FieldType::Group: break;
    case FieldType::Raw: return std::nullopt;
    }
    std::string text;
    Json::Writer writer(text);
    if (field.type == FieldType::Choice) {
        writer.String(field.choices.front().value);
    } else if (field.type == FieldType::Reference) {
        const auto list = lists.find(field.list);
        if (list == lists.end() || list->second.empty()) return std::nullopt;
        writer.String(list->second.front());
    } else {
        writer.BeginObject();
        for (const Field& one : field.fields) {
            const auto start = one.optional ? std::nullopt : StartValue(one, lists);
            if (!start) continue;
            writer.Key(one.name);
            Json::WriteValue(writer, Json::Parse(*start)->Root());
        }
        writer.EndObject();
    }
    return writer.Finish() ? std::optional(std::move(text)) : std::nullopt;
}

Result<std::string> NewValues(const Kind& kind, const Placement& where, const ListIds& lists) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    if (const auto missing = WriteNew(writer, kind, kind.fields, where, lists, "")) {
        return Base::Err(Error::Make(ErrorCode::CannotPlace, "a new one needs a value that is not in the description",
                                     detail::Join(kind.kind, missing->member)));
    }
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Error::Make(ErrorCode::CannotPlace, "cannot write the new one's values",
                                     Base::CauseDetail(finished.error(), kind.kind)));
    }
    return text;
}

} // namespace editor
