#include "editor/foundation/Values.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <numbers>
#include <set>
#include <string_view>
#include <utility>
#include <variant>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

std::string NumberText(const double value) {
    char text[400]; // the longest a double has without an exponent, which no author and no whole number has
    const auto end = std::to_chars(std::begin(text), std::end(text), value, std::chars_format::fixed);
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
    if ((field.type == FieldType::Integer || field.type == FieldType::Span) && !value.IsIntegerLiteral()) return Phrase{"check.whole", {}};
    if (field.min && *number < *field.min) return Phrase{"check.min", {{"min", BoundText(field, *field.min)}}};
    if (field.max && *number > *field.max) return Phrase{"check.max", {{"max", BoundText(field, *field.max)}}};
    if (field.above && *number <= *field.above) return Phrase{"check.above", {{"above", BoundText(field, *field.above)}}};
    if (field.nonzero && *number == 0) return Phrase{"check.nonzero", {}};
    if (field.decimals) {
        // Of the value, not of its text: the game sees only that.
        double places = 1; // every library's pow need not be exact
        for (std::uint64_t left = *field.decimals; left > 0; --left) places *= 10;
        if (std::round(*number * places) / places != *number) return Phrase{"check.decimals", {{"places", std::to_string(*field.decimals)}}};
    }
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

std::optional<Phrase> SpanProblem(const Field& field, const Json::Value& value) {
    const auto both = value.AsArray();
    if (!both || both->Size() != 2) return Phrase{"check.type", {}};
    std::vector<std::int64_t> numbers;
    for (const Json::Value one : *both) {
        if (auto wrong = NumberProblem(field, one)) return wrong;
        const auto number = one.AsInt64();
        if (!number) return Phrase{"check.type", {}};
        numbers.push_back(*number);
    }
    return numbers[0] <= numbers[1] ? std::nullopt : std::optional(Phrase{"check.span", {}});
}

// Whether a field belongs in the object it is in, by where its when leads from there.
enum class Belongs : std::uint8_t { Yes = 1, No, Unknown };

// Where a way leads: to nothing, or nobody knows, and else what is there.
std::variant<Belongs, Json::Value> Lead(const std::vector<Step>& way, Json::ObjectView from, const RecordAt& recordAt) {
    for (std::size_t index = 0;; ++index) {
        const Step& step = way[index];
        const auto value = from.Find(step.member);
        if (!value) return Belongs::No;
        if (index + 1 == way.size()) return *value;
        std::optional<Json::ObjectView> next;
        if (step.list.empty()) {
            if (const auto object = value->AsObject()) next = *object;
        } else if (const auto named = value->AsString(); named && recordAt) {
            next = recordAt(step.list, step.byFile, *named);
        }
        if (!next) return Belongs::Unknown;
        from = *next;
    }
}

Belongs WhetherBelongs(const std::vector<Step>& when, const Json::ObjectView& from, const RecordAt& recordAt) {
    if (when.empty()) return Belongs::Yes;
    const auto end = Lead(when, from, recordAt);
    const auto* const nowhere = std::get_if<Belongs>(&end);
    return nowhere != nullptr ? *nowhere : Belongs::Yes;
}

class Checker final {
public:
    Checker(const ListIds& lists, const RecordAt& recordAt) : lists_(lists), recordAt_(recordAt) {}

    void Fields(const std::vector<Field>& fields, const Json::ObjectView& data, const std::string& where) {
        for (const Field& field : fields) {
            std::string member = detail::Join(where, field.name);
            const auto value = data.Find(field.name);
            const Belongs belongs = WhetherBelongs(field.when, data, recordAt_);
            if (belongs == Belongs::No && value) {
                Say(std::move(member), {"check.not_here", {}});
            } else if (value) {
                Value(field, *value, member);
            } else if (belongs == Belongs::Yes && !field.optional) {
                Say(std::move(member), {"check.missing", {}});
            }
        }
    }

    void Value(const Field& field, const Json::Value& value, const std::string& member) {
        if (auto wrong = ValueProblem(field, value)) {
            Say(member, std::move(*wrong));
        } else if (field.type == FieldType::Group) {
            Fields(field.fields, *value.AsObject(), member);
        } else if (field.type == FieldType::List) {
            List(field, *value.AsArray(), member);
        } else if (field.type == FieldType::OneOf) {
            OneOf(field, *value.AsObject(), member);
        } else if (field.type == FieldType::Line) {
            Line(field, *value.AsObject(), member);
        }
    }

    Problems problems;

private:
    void Say(std::string member, Phrase message) { problems.push_back({.member = std::move(member), .message = std::move(message)}); }

    // What is wrong with one value; what is in it is said apart.
    std::optional<Phrase> ValueProblem(const Field& field, const Json::Value& value) const {
        const auto unless = [](const bool isGood) { return isGood ? std::nullopt : std::optional(Phrase{"check.type", {}}); };
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Integer:
        case FieldType::Angle: return NumberProblem(field, value);
        case FieldType::Boolean: return unless(value.AsBool().has_value());
        case FieldType::Position:
        case FieldType::Size:
        case FieldType::Color: return ThreeProblem(field, value);
        case FieldType::Raw: return std::nullopt;
        case FieldType::Group:
        case FieldType::OneOf:
        case FieldType::Line: return unless(value.AsObject().has_value());
        case FieldType::List: return unless(value.AsArray().has_value());
        case FieldType::Span: return SpanProblem(field, value);
        case FieldType::Mark: return unless(value.AsBool() && *value.AsBool());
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
            const auto list = lists_.find(ListKey(field.list, field.byFile));
            const bool known = list == lists_.end() || std::ranges::find(list->second, *text) != list->second.end();
            return known ? std::nullopt : std::optional(Phrase{"check.reference", {{"id", std::string(*text)}}});
        }
        return TextProblem(field, *text);
    }

    void List(const Field& field, const Json::ArrayView& array, const std::string& where) {
        const auto many = static_cast<double>(array.Size());
        if (field.min && many < *field.min) return Say(where, {"check.few", {{"min", NumberText(*field.min)}}});
        if (field.max && many > *field.max) return Say(where, {"check.many", {{"max", NumberText(*field.max)}}});
        std::set<std::string, std::less<>> seen;
        std::size_t index = 0;
        for (const Json::Value value : array) {
            const std::string member = detail::JoinPlace(where, index++);
            Value(field.fields.front(), value, member);
            const auto object = value.AsObject();
            const auto name = !field.unique.empty() && object ? object->Find(field.unique) : std::nullopt;
            const auto text = (name ? *name : value).AsString();
            if (name && text && !seen.emplace(*text).second) {
                Say(detail::Join(member, field.unique), {"check.twice", {{"value", std::string(*text)}}});
            }
        }
    }

    void OneOf(const Field& field, const Json::ObjectView& data, const std::string& where) {
        const auto isIt = [&](const Case& one) { return data.Find(one.by).has_value(); };
        const auto chosen = std::ranges::find_if(field.cases, isIt);
        if (chosen == field.cases.end() || std::ranges::count_if(field.cases, isIt) > 1) return Say(where, {"check.case", {}});
        Fields(field.fields, data, where);
        Fields(chosen->fields, data, where);
        std::set<std::string> own;
        for (const Field& one : chosen->fields) own.insert(one.name);
        for (const Case& other : field.cases) {
            for (const Field& one : other.fields) {
                if (data.Find(one.name) && own.insert(one.name).second) Say(detail::Join(where, one.name), {"check.not_here", {}});
            }
        }
    }

    void Line(const Field& field, const Json::ObjectView& data, const std::string& where) {
        for (const auto& [key, most] : {std::pair{"line", field.lineMaxBytes}, std::pair{"text", field.maxBytes}}) {
            const auto value = data.Find(key);
            const auto text = value ? std::optional(value->AsString()) : std::nullopt;
            if (!text) Say(detail::Join(where, key), {"check.missing", {}});
            else if (!*text) Say(detail::Join(where, key), {"check.type", {}});
            else if ((*text)->empty()) Say(detail::Join(where, key), {"check.short", {}});
            else if (most && (*text)->size() > *most) Say(detail::Join(where, key), {"check.long", {}});
        }
    }

    const ListIds& lists_;
    const RecordAt& recordAt_;
};

// The values a new one starts with, as JSON text. Those of a new thing say which field has nothing to start with; to fill
// a field, any value of its type and range will do, and what is in it and has none is left out.
class Starter final {
public:
    Starter(const ListIds& lists, const RecordAt& recordAt, const bool isFilling) : lists_(lists), recordAt_(recordAt), isFilling_(isFilling) {}

    // place: the top fields that say where the thing is, and their values.
    std::optional<std::string> Object(const std::vector<Field>& fields, const std::string& where,
                                      const std::map<std::string, std::string>& place = {}) {
        std::string text = "{}";
        std::vector<const Field*> left;
        for (const Field& field : fields) {
            if (!field.optional || place.contains(field.name)) left.push_back(&field);
        }
        // One whose when leads through another comes after it, wherever it is written: again until none is added.
        for (bool hasAdded = true; hasAdded;) {
            hasAdded = false;
            for (const Field*& field : left) {
                if (field == nullptr) continue;
                if (WhetherBelongs(field->when, *Json::Parse(text)->Root().AsObject(), recordAt_) != Belongs::Yes) continue;
                const auto placed = place.find(field->name);
                const auto value = placed != place.end() ? placed->second : Value(*field, detail::Join(where, field->name));
                const Field& added = *std::exchange(field, nullptr);
                if (!value && isFilling_) continue;
                if (!value) return std::nullopt;
                auto with = detail::WithMember(text, added.name, *value);
                if (!with) return Lacks(detail::Join(where, added.name), {"place.copy", {}});
                text = std::move(*with);
                hasAdded = true;
            }
        }
        return text;
    }

    std::optional<std::string> Value(const Field& field, const std::string& where) {
        if (field.initial) return field.initial;
        switch (field.type) {
        case FieldType::Reference: {
            const auto list = lists_.find(ListKey(field.list, field.byFile));
            if (list == lists_.end() || list->second.empty()) return Lacks(where, {"place.list", {{"list", field.list}}});
            return detail::Quoted(list->second.front());
        }
        case FieldType::Group: return Object(field.fields, where);
        case FieldType::OneOf: {
            std::vector<Field> all = field.fields;
            all.insert(all.end(), field.cases.front().fields.begin(), field.cases.front().fields.end());
            auto text = Object(all, where);
            // Without what it is known by it would be none of them.
            const std::string& by = field.cases.front().by;
            if (text && !Json::Parse(*text)->Root().AsObject()->Find(by)) return Lacks(detail::Join(where, by), {"place.copy", {}});
            return text;
        }
        case FieldType::List: {
            // Each would start the same.
            if (!field.unique.empty() && field.min > 1.0) return Lacks(where, {"place.copy", {}});
            std::string text = "[";
            for (std::size_t index = 0; static_cast<double>(index) < field.min.value_or(0); ++index) {
                const auto one = Value(field.fields.front(), detail::JoinPlace(where, index));
                if (!one) return std::nullopt;
                text += (index == 0 ? "" : ",") + *one;
            }
            return text + "]";
        }
        case FieldType::Mark: return "true";
        case FieldType::Raw:
        case FieldType::Line: return Lacks(where, {"place.copy", {}});
        default: return isFilling_ ? std::optional(Plain(field)) : Lacks(where, {"place.copy", {}});
        }
    }

    std::optional<Problem> missing;

private:
    std::nullopt_t Lacks(const std::string& member, Phrase why) {
        missing = Problem{.member = member, .message = std::move(why)};
        return std::nullopt;
    }

    static std::string Plain(const Field& field) {
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Integer:
        case FieldType::Span:
        case FieldType::Angle: {
            const double least = field.min.value_or(field.above ? *field.above + 1 : 0);
            const double start = field.nonzero && least == 0 ? 1 : least;
            const std::string text = NumberText(field.max ? std::min(start, *field.max) : start);
            return field.type == FieldType::Span ? "[" + text + ", " + text + "]" : text;
        }
        case FieldType::Boolean: return "false";
        case FieldType::Position: return "[0, 0, 0]";
        case FieldType::Size: return "[1, 1, 1]";
        case FieldType::Color: return "[0.5, 0.5, 0.5]";
        case FieldType::Choice: return detail::Quoted(field.choices.front().value);
        default: return "\"\""; // Text, Id
        }
    }

    const ListIds& lists_;
    const RecordAt& recordAt_;
    const bool isFilling_;
};

void Visit(const std::vector<Field>& fields, const Json::ObjectView& data, const std::string& where, const ValueVisitor& visit);

void VisitOne(const Field& field, const Json::Value& value, const std::string& member, const ValueVisitor& visit) {
    visit(field, value, member);
    if (field.type == FieldType::List) {
        const auto list = value.AsArray();
        std::size_t index = 0;
        if (!list) return;
        for (const Json::Value one : *list) VisitOne(field.fields.front(), one, detail::JoinPlace(member, index++), visit);
    } else if (field.type == FieldType::Group || field.type == FieldType::OneOf) {
        const auto object = value.AsObject();
        if (!object) return;
        Visit(field.fields, *object, member, visit);
        for (const Case& one : field.cases) {
            if (object->Find(one.by)) Visit(one.fields, *object, member, visit);
        }
    }
}

void Visit(const std::vector<Field>& fields, const Json::ObjectView& data, const std::string& where, const ValueVisitor& visit) {
    for (const Field& field : fields) {
        if (const auto value = data.Find(field.name)) VisitOne(field, *value, detail::Join(where, field.name), visit);
    }
}

std::map<std::string, std::string> PlaceOf(const Kind& kind, const Placement& where) {
    std::string at;
    Json::Writer writer(at);
    writer.BeginArray();
    for (const double number : where.at) writer.Double(number);
    writer.EndArray();
    (void)writer.Finish();
    std::map<std::string, std::string> place{{kind.at, at}};
    if (where.yaw) {
        std::string yaw;
        Json::Writer angle(yaw);
        angle.Double(*where.yaw);
        (void)angle.Finish();
        place.emplace(kind.yaw, yaw);
    }
    return place;
}

} // namespace

std::string ListKey(const std::string_view list, const bool byFile) {
    return std::string(list) + (byFile ? ":files" : "");
}

Problems CheckValues(const std::vector<Field>& fields, const Json::ObjectView& data, const ListIds& lists, const RecordAt& recordAt) {
    Checker checker(lists, recordAt);
    checker.Fields(fields, data, "");
    return std::move(checker.problems);
}

Problems CheckValue(const Field& field, const Json::Value& value, const ListIds& lists, const RecordAt& recordAt) {
    Checker checker(lists, recordAt);
    checker.Value(field, value, field.name);
    return std::move(checker.problems);
}

void VisitValues(const std::vector<Field>& fields, const Json::ObjectView& data, const ValueVisitor& visit) {
    Visit(fields, data, "", visit);
}

std::optional<Problem> WhyNoNew(const Kind& kind, const ListIds& lists, const RecordAt& recordAt) {
    Starter starter(lists, recordAt, false);
    (void)starter.Object(kind.fields, "", PlaceOf(kind, {}));
    return std::move(starter.missing);
}

namespace {

// What is one step on from there; none where there is nothing.
std::optional<Json::Value> ValueAt(const std::optional<Json::Value>& from, const detail::PathStep& step) {
    if (!from) return std::nullopt;
    if (const auto* const member = std::get_if<std::string_view>(&step)) {
        const auto object = from->AsObject();
        return object ? object->Find(*member) : std::nullopt;
    }
    const auto list = from->AsArray();
    const std::size_t place = std::get<std::size_t>(step);
    if (!list || place >= list->Size()) return std::nullopt;
    auto at = list->begin();
    for (std::size_t left = place; left > 0; --left) ++at;
    return *at;
}

const Field* Named(const std::vector<Field>& fields, const std::string_view name) {
    const auto one = std::ranges::find(fields, name, &Field::name);
    return one == fields.end() ? nullptr : &*one;
}

// Of a one_of: a shared field, one of the case the value is in, or of any.
const Field* InCases(const Field& of, const std::optional<Json::Value>& value, const std::string_view name) {
    if (const Field* const shared = Named(of.fields, name)) return shared;
    const Field* found = nullptr;
    for (const Case& one : of.cases) {
        if (const Field* const field = Named(one.fields, name)) {
            if (found == nullptr || ValueAt(value, one.by)) found = field;
        }
    }
    return found;
}

} // namespace

const Field* FindField(const std::vector<Field>& fields, const Json::Value& data, const std::string_view path) {
    const auto steps = detail::StepsOf(path);
    if (!steps) return nullptr;
    const Field* field = nullptr;
    std::optional<Json::Value> value = data;
    for (const detail::PathStep& step : *steps) {
        const auto* const name = std::get_if<std::string_view>(&step);
        if (field == nullptr) field = name != nullptr ? Named(fields, *name) : nullptr;
        else if (name == nullptr) field = field->type == FieldType::List ? &field->fields.front() : nullptr;
        else if (field->type == FieldType::Line) return &step == &steps->back() && (*name == "text" || *name == "line") ? field : nullptr;
        else field = field->type == FieldType::Group ? Named(field->fields, *name) : field->type == FieldType::OneOf ? InCases(*field, value, *name) : nullptr;
        if (field == nullptr) return nullptr;
        value = ValueAt(value, step);
    }
    return field;
}

std::optional<Json::Value> FindValue(const Json::Value& data, const std::string_view path) {
    const auto steps = detail::StepsOf(path);
    if (!steps) return std::nullopt;
    std::optional<Json::Value> value = data;
    for (const detail::PathStep& step : *steps) value = ValueAt(value, step);
    return value;
}

std::string WithId(std::string pattern, const std::string_view id) {
    constexpr std::string_view kPlace = "{id}";
    for (std::size_t at = pattern.find(kPlace); at != std::string::npos; at = pattern.find(kPlace, at + id.size())) pattern.replace(at, kPlace.size(), id);
    return pattern;
}

bool MayBeIn(const Field& field, const Json::ObjectView& object, const RecordAt& recordAt) {
    return WhetherBelongs(field.when, object, recordAt) != Belongs::No;
}

std::optional<Json::Value> ValueAlong(const std::vector<Step>& way, const Json::ObjectView& from, const RecordAt& recordAt) {
    const auto end = Lead(way, from, recordAt);
    const auto* const value = std::get_if<Json::Value>(&end);
    return value != nullptr ? std::optional(*value) : std::nullopt;
}

std::optional<std::string> Following(const Field& field, const Json::ObjectView& object, const std::string_view member, const ListIds& lists,
                                     const RecordAt& recordAt) {
    if (field.when.empty() || field.when.front().member != member) return std::nullopt;
    const Belongs belongs = WhetherBelongs(field.when, object, recordAt);
    if (object.Find(field.name)) return belongs == Belongs::No ? std::optional<std::string>("null") : std::nullopt;
    return belongs == Belongs::Yes && !field.optional ? StartValue(field, lists, recordAt) : std::nullopt;
}

std::optional<std::string> AsCase(const Field& oneOf, const Json::Value& object, const Case& to, const ListIds& lists, const RecordAt& recordAt) {
    const auto start = Starter(lists, recordAt, true).Object(to.fields, "");
    const auto document = Json::Parse(*start); // to fill, there is always one
    const Json::ObjectView own = *document->Root().AsObject();
    if (!own.Find(to.by)) return std::nullopt;
    const auto had = object.AsObject();
    std::string text = had ? detail::TextOf(object) : "{}";
    // What the other case has too is not begun again.
    const auto stays = [&](const Field& field) {
        const auto same = std::ranges::find(to.fields, field.name, &Field::name);
        return same != to.fields.end() && same->type == field.type && had && had->Find(field.name);
    };
    const auto change = [&](const std::string_view member, const std::optional<std::string>& value) {
        if (auto with = detail::WithMember(text, member, value)) text = std::move(*with);
    };
    for (const Case& any : oneOf.cases) {
        for (const Field& field : any.fields) {
            if (!stays(field)) change(field.name, std::nullopt);
        }
    }
    const auto now = Json::Parse(text);
    for (const Json::Member& member : own) {
        if (!now->Root().AsObject()->Find(member.key)) change(member.key, detail::TextOf(member.value));
    }
    return text;
}

std::optional<std::string> StartValue(const Field& field, const ListIds& lists, const RecordAt& recordAt) {
    return Starter(lists, recordAt, true).Value(field, field.name);
}

std::optional<std::string> StartRow(const Field& list, const std::optional<Json::Value>& rows, std::optional<std::string> start) {
    const auto all = rows ? std::optional(rows->AsArray()) : std::nullopt;
    if (!start || list.unique.empty() || !all || !*all) return start;
    const auto nameOf = [&](const Json::Value& row) {
        const auto object = row.AsObject();
        return object ? detail::StringOr(*object, list.unique) : std::string();
    };
    std::set<std::string> taken;
    std::string name = nameOf(Json::Parse(*start)->Root());
    std::string last;
    for (const auto row : **all) taken.insert(last = nameOf(row));
    const auto isDigit = [](const char one) { return one >= '0' && one <= '9'; };
    if (!last.empty() && isDigit(last.back())) name = std::move(last);
    while (taken.contains(name)) {
        // One up, as on paper: a number of any length, and what comes before it stays.
        std::size_t at = name.size();
        while (at > 0 && name[at - 1] == '9') name[--at] = '0';
        if (at > 0 && isDigit(name[at - 1])) ++name[at - 1];
        else name.insert(at, at == name.size() ? "_2" : "1");
    }
    return *detail::WithMember(*start, list.unique, detail::Quoted(name));
}

Result<std::string> NewValues(const Kind& kind, const Placement& where, const ListIds& lists, const RecordAt& recordAt) {
    if (!std::ranges::all_of(where.at, [](const double number) { return std::isfinite(number); }) || !std::isfinite(where.yaw.value_or(0))) {
        return Base::Err(Error::Make(ErrorCode::CannotPlace, "the place is not a number", kind.kind));
    }
    Starter starter(lists, recordAt, false);
    auto text = starter.Object(kind.fields, "", PlaceOf(kind, where));
    if (text) return std::move(*text);
    return Base::Err(Error::Make(ErrorCode::CannotPlace, "a new one needs a value that is not in the description",
                                 detail::Join(kind.kind, starter.missing->member)));
}

} // namespace editor
