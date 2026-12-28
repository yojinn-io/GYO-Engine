#include "editor/foundation/gui/Fields.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/gui/Icons.hpp"

#include "engine/json/Writer.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>
#include <string_view>
#include <utility>

namespace editor::gui {
namespace {

namespace Json = GYO::Engine::Json;

// Where the values begin, in parts of the pane's width: beside the longest label, but no nearer and no farther than this.
constexpr float kValuesAt = 0.38F;
constexpr float kValuesAtMost = 0.55F;
constexpr float kGroupIndent = 16;
// How small a side is dragged, in metres.
constexpr double kSmallest = 0.01;
// What a pixel of dragging changes.
constexpr float kMetresPerPixel = 0.05F;
constexpr float kDegreesPerPixel = 1;
constexpr float kWholePerPixel = 0.1F;
// A space that a line does not end at: a number is never on another line than its letter or its unit.
constexpr const char* kKeptTogether = "\xC2\xA0";
// Ten digits: enough for any length or angle, and 2.35 does not come out as 2.3500000000000001.
constexpr const char* kNumber = "%.10g";
// A right angle, written to seven digits in radians, is 90 in degrees.
constexpr const char* kDegrees = "%.7g";

std::string Digits(const double number, const char* format = kNumber) {
    std::array<char, 32> text{};
    static_cast<void>(std::snprintf(text.data(), text.size(), format, number));
    return text.data();
}

std::string Quoted(const std::string_view words) {
    std::string text;
    Json::Writer writer(text);
    writer.String(words);
    return writer.Finish() ? text : "\"\"";
}

// The number between what is said before and after it, for Dear ImGui's format.
std::string Format(const std::string_view before, const char* number, const std::string_view after) {
    std::string text;
    const auto add = [&](const std::string_view words) {
        for (const char c : words) text.append(c == '%' ? 2 : 1, c);
    };
    if (!before.empty()) add(std::string(before) + kKeptTogether);
    text += number;
    if (!after.empty()) add((after == "°" ? "" : kKeptTogether) + std::string(after));
    return text;
}

void Label(const ImU32 color, const std::string_view label, const std::string& help) {
    ImGui::AlignTextToFramePadding();
    ColoredWrapped(color, label);
    if (!help.empty()) ImGui::SetItemTooltip("%s", help.c_str());
}

// The value goes beside its label, or under one that is too long for that.
void ToValue(const float part) {
    const float at = ImGui::GetWindowWidth() * part;
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x <= ImGui::GetWindowPos().x + at) ImGui::SameLine(at);
    else ImGui::SetCursorPosX(at);
}

void Unknown(const Speech& speech, const std::string_view name, const std::string& value, const float valuesAt) {
    Label(color::kMuted, name, speech("field.unknown"));
    ToValue(valuesAt);
    ColoredWrapped(color::kMuted, value);
}

// How far the labels go that have their value beside them.
float LabelsTo(const Speech& speech, const std::vector<Field>& fields) {
    float widest = 0;
    for (const Field& field : fields) {
        const bool isGroup = field.type == FieldType::Group;
        if (isGroup) widest = std::max(widest, kGroupIndent + LabelsTo(speech, field.fields));
        else if (field.type != FieldType::Position && field.type != FieldType::Size) widest = std::max(widest, ImGui::CalcTextSize(speech(field.label).c_str()).x);
    }
    return widest;
}

float ValuesAt(const Speech& speech, const std::vector<Field>& fields) {
    const float at = ImGui::GetCursorPosX() + LabelsTo(speech, fields) + ImGui::GetStyle().ItemSpacing.x + 1;
    return std::clamp(at / ImGui::GetWindowWidth(), kValuesAt, kValuesAtMost);
}

using Value = std::optional<Json::Value>;

std::string TextOf(const Value& value) { return value ? detail::TextOf(*value) : "null"; }

// A number of another writing is no other number.
bool IsSame(const Value& one, const Value& other) {
    if (TextOf(one) == TextOf(other)) return true;
    if (!one || !other) return false;
    if (one->AsDouble() && other->AsDouble()) return *one->AsDouble() == *other->AsDouble();
    const auto three = detail::ThreeNumbers(*one);
    return three && three == detail::ThreeNumbers(*other);
}

class Fields final {
public:
    // What one thing has where a row is.
    struct Cell final {
        Value now;
        Value saved;
        bool isInFile = false;
    };

    Fields(const Speech& speech, const FieldsShown& shown) : speech_(speech), shown_(shown), several_(speech("field.several")), valuesAt_(ValuesAt(speech, shown.fields)) {}

    void Draw(const std::vector<Field>& fields, const std::vector<Cell>& of, const std::string& within) {
        const auto in = [&](const std::string_view name) {
            const auto find = [&](const Value& group) { return group && group->AsObject() ? group->AsObject()->Find(name) : std::nullopt; };
            std::vector<Cell> cells;
            for (const Cell& one : of) cells.push_back({find(one.now), find(one.saved), one.isInFile});
            return cells;
        };
        for (const Field& field : fields) {
            ImGui::PushID(field.name.c_str());
            Row(field, in(field.name), detail::Join(within, field.name));
            ImGui::PopID();
        }
        std::vector<std::string_view> unknown;
        for (const Cell& one : of) {
            for (const Json::Member& member : *one.now->AsObject()) {
                if (std::ranges::find(fields, member.key, &Field::name) != fields.end() || std::ranges::find(unknown, member.key) != unknown.end()) continue;
                unknown.push_back(member.key);
                Unknown(speech_, member.key, IsMixed(in(member.key)) ? several_ : detail::TextOf(member.value), valuesAt_);
            }
        }
    }

    FieldEdits edits;

private:
    static bool IsMixed(const std::vector<Cell>& cells) {
        return std::ranges::any_of(cells, [&](const Cell& one) { return !IsSame(one.now, cells.front().now); });
    }

    void Change(const std::string& path, const std::string& value) { edits.made.push_back({path, std::vector(shown_.things.size(), std::optional(value))}); }

    void Row(const Field& field, const std::vector<Cell>& cells, const std::string& path) {
        // What there is to go on from, whichever of them has it.
        const auto usable = std::ranges::find_if(cells, [&](const Cell& one) { return Holds(field, one.now); });
        const bool isUsable = usable != cells.end();
        const Value& value = isUsable ? usable->now : cells.front().now;
        mixed_ = IsMixed(cells);
        const bool isGroup = field.type == FieldType::Group && std::ranges::all_of(cells, [&](const Cell& one) { return Holds(field, one.now); });
        const auto isChanged = [](const Cell& one) { return one.isInFile && !IsSame(one.now, one.saved); };
        const bool anyChanged = std::ranges::any_of(cells, isChanged);
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        Label(anyChanged ? color::kInk : color::kMuted, speech_(field.label), speech_(field.help));
        // At the right end: back to the file's value, or to none.
        constexpr std::string_view kBack = "field.back";
        std::vector<std::pair<std::string_view, std::vector<std::optional<std::string>>>> back;
        if (anyChanged && !isGroup) {
            std::vector<std::optional<std::string>> before;
            bool can = true;
            for (const Cell& one : cells) {
                before.push_back(isChanged(one) ? std::optional(TextOf(one.saved)) : std::nullopt);
                can &= !isChanged(one) || one.saved || !field.optional; // else it is taken out
            }
            if (can) back.emplace_back(kBack, std::move(before));
        }
        if (field.optional && field.type != FieldType::Raw && std::ranges::any_of(cells, [](const Cell& one) { return one.now.has_value(); })) {
            back.emplace_back("field.take_out", std::vector<std::optional<std::string>>(cells.size(), "null"));
        }
        const float each = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
        const float wide = each * static_cast<float>(back.size());
        if (IsSaidAt(field, path, shown_.reveal)) ImGui::SetScrollHereY();
        const bool isThree = isUsable && (field.type == FieldType::Position || field.type == FieldType::Size);
        const auto drawBack = [&] {
            float at = right - wide + ImGui::GetStyle().ItemInnerSpacing.x;
            for (const auto& [word, to] : back) {
                ImGui::SameLine(at);
                if (IconButton(word == kBack ? "reset" : "close", speech_(word), "###" + std::string(word))) edits.made.push_back({path, to});
                at += each;
            }
        };
        if (isGroup) {
            drawBack();
            ImGui::Indent(kGroupIndent);
            Draw(field.fields, cells, path);
            ImGui::Unindent(kGroupIndent);
        } else if (isThree) {
            drawBack();
            Three_(field, *value, cells, path);
        } else {
            ToValue(valuesAt_);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - wide);
            const bool isEdited = isUsable && field.type != FieldType::Group;
            if (isEdited) Edit(field, *value, path);
            else AsWritten(field, cells, path, right - wide, drawBack);
            if (isEdited) drawBack();
        }
        for (const Problem& problem : shown_.problems) {
            if (IsSaidAt(field, path, problem.member)) ColoredWrapped(ColorOf(problem.severity), problem.Message(speech_.words, speech_.language));
        }
    }

    // Whether it is a value of the field's type.
    static bool Holds(const Field& field, const Value& value) {
        if (!value) return false;
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Angle: return value->AsDouble().has_value();
        case FieldType::Integer: return value->IsIntegerLiteral() && value->AsInt64();
        case FieldType::Boolean: return value->AsBool().has_value();
        case FieldType::Text:
        case FieldType::Id:
        case FieldType::Choice:
        case FieldType::Reference: return value->AsString().has_value();
        case FieldType::Color:
        case FieldType::Position:
        case FieldType::Size: return detail::ThreeNumbers(*value).has_value();
        case FieldType::Group: return value->AsObject().has_value();
        case FieldType::List:
        case FieldType::OneOf:
        case FieldType::Span:
        case FieldType::Line:
        case FieldType::Mark:
        case FieldType::Raw: break;
        }
        return false;
    }

    static bool IsOnlyShown(const FieldType type) {
        return type == FieldType::List || type == FieldType::OneOf || type == FieldType::Span || type == FieldType::Line || type == FieldType::Mark;
    }

    // Whether the field's row is where that member is: what is inside one that is only shown has no row of its own.
    static bool IsSaidAt(const Field& field, const std::string& path, const std::string_view member) {
        if (member == path) return true;
        return IsOnlyShown(field.type) && member.size() > path.size() && member.starts_with(path) && (member[path.size()] == '.' || member[path.size()] == '[');
    }

    // Empty, or what the field cannot be, and what those that are can go on from. What drawBack draws
    // begins at right.
    void AsWritten(const Field& field, const std::vector<Cell>& cells, const std::string& path, const float right, const std::function<void()>& drawBack) {
        const Value& value = cells.front().now;
        const float at = ImGui::GetCursorPosX();
        ImGui::PushTextWrapPos(right);
        Colored(value ? color::kInk : color::kMuted, mixed_ ? several_ : value ? detail::TextOf(*value) : speech_("field.none"));
        ImGui::PopTextWrapPos();
        // One this cannot edit is shown the same when nothing is wrong with it: it is not to be started again.
        const bool isKept = IsOnlyShown(field.type) && std::ranges::any_of(cells, [](const Cell& one) { return one.now.has_value(); });
        const auto start = isKept ? std::nullopt : StartValue(field, shown_.lists);
        if (!start) return drawBack();
        const std::string fill = speech_("field.fill");
        // Under what is too long for it to go beside, and then under all of the row: there may be no room between either.
        const bool isBeside = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + ImGui::GetStyle().ItemSpacing.x + ButtonWidth(fill) <= right;
        if (isBeside) {
            ImGui::SameLine();
        } else {
            drawBack();
            ImGui::SetCursorPosX(at);
        }
        if (ImGui::Button((fill + "###field.fill").c_str())) {
            FieldEdits::Edit edit{path, {}};
            for (const Cell& one : cells) edit.values.push_back(Holds(field, one.now) ? std::nullopt : start);
            edits.made.push_back(std::move(edit));
        }
        if (isBeside) drawBack();
    }

    // The widget before this: whether it goes on being used. What it gives back at Escape is the text it began with, which
    // may not be the value there was.
    void Followed() {
        const bool isLeft = ImGui::IsItemDeactivated();
        const bool isEscape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
        edits.goesOn |= ImGui::IsItemActive();
        edits.hasEnded |= isLeft && !isEscape;
        edits.isGivenUp |= isLeft && isEscape;
    }

    // Where several differ there is no number to begin at, so one is only typed; the field goes on as this until that ends.
    enum Typing : int { kNotTyped, kTyped, kGiven };
    int& TypingOf(const char* id) { return *ImGui::GetStateStorage()->GetIntRef(ImGui::GetID(id), kNotTyped); }

    std::string Typed(const char* id, const ImGuiInputTextFlags flags) {
        std::string text;
        ImGui::InputTextWithHint(id, several_.c_str(), &text, flags);
        Followed();
        int& typing = TypingOf(id);
        if (!ImGui::IsItemActive()) {
            typing = kNotTyped;
        } else if (typing == kNotTyped || (typing == kGiven && text.empty())) {
            edits.isGivenUp |= typing == kGiven; // emptied: several again
            typing = kTyped;
        }
        return text;
    }
    void Given(const char* id) {
        if (int& typing = TypingOf(id); typing == kTyped) typing = kGiven;
    }

    std::optional<double> Number(const char* id, double number, const Field& field, const char* digits, const std::string& format, const float speed, const double scale) {
        if (mixed_ || TypingOf(id) != kNotTyped) {
            const std::string text = Typed(id, ImGuiInputTextFlags_CharsDecimal);
            char* end = nullptr;
            const double typed = std::strtod(text.c_str(), &end);
            if (end == text.c_str() || !std::isfinite(typed)) return std::nullopt;
            Given(id);
            return typed / scale;
        }
        double shown = std::strtod(Digits(number * scale, digits).c_str(), nullptr);
        const auto bound = [&](const std::optional<double>& one) { return one.value_or(0) * scale; };
        const double least = bound(field.min);
        const double most = bound(field.max);
        // A bound is for dragging; a number that is typed is taken and what is wrong with it said.
        const bool moved = ImGui::DragScalar(id, ImGuiDataType_Double, &shown, speed, field.min ? &least : nullptr, field.max ? &most : nullptr, format.c_str());
        Followed();
        if (!moved || !std::isfinite(shown)) return std::nullopt;
        // Dragged, to a tenth of a millimetre; typed, as it is.
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) shown = std::round(shown * 1e4) / 1e4 + 0.0;
        return shown / scale;
    }

    void Three_(const Field& field, const Json::Value& value, const std::vector<Cell>& cells, const std::string& path) {
        const bool isPlace = field.type == FieldType::Position;
        const std::array<double, 3> three = *detail::ThreeNumbers(value);
        // What is not changed stays as it is written, each thing's own. One without three numbers has none of its own for
        // the other two: it keeps what it has.
        std::vector<std::vector<std::string>> written;
        for (const Cell& cell : cells) {
            auto& parts = written.emplace_back();
            if (!Holds(field, cell.now)) continue;
            for (const Json::Value one : *cell.now->AsArray()) parts.push_back(detail::TextOf(one));
        }
        Field bounds;
        if (!isPlace) bounds.min = kSmallest;
        const std::array names{std::string(isPlace ? "X" : speech_("field.wide")), speech_("field.high"), std::string(isPlace ? "Z" : speech_("field.deep"))};
        const float between = ImGui::GetStyle().ItemInnerSpacing.x;
        const float width = (ImGui::GetContentRegionAvail().x - 2 * between) / 3;
        bool changed = false;
        for (std::size_t i = 0; i < three.size(); ++i) {
            if (i > 0) ImGui::SameLine(0, between);
            ImGui::SetNextItemWidth(width);
            mixed_ = std::ranges::any_of(cells, [&](const Cell& one) {
                const auto its = one.now ? detail::ThreeNumbers(*one.now) : std::nullopt;
                return !its || (*its)[i] != three[i];
            });
            const auto number = Number(("##" + std::to_string(i)).c_str(), three[i], bounds, kNumber, Format(names[i], mixed_ ? several_.c_str() : kNumber, {}), kMetresPerPixel, 1);
            if (mixed_) ImGui::SetItemTooltip("%s", names[i].c_str()); // no room beside what it says
            if (!number) continue;
            for (auto& parts : written) {
                if (!parts.empty()) parts[i] = Digits(*number);
            }
            changed = true;
        }
        if (!changed) return;
        FieldEdits::Edit edit{path, {}};
        for (const auto& parts : written) {
            if (parts.empty()) edit.values.push_back(std::nullopt);
            else edit.values.push_back("[" + parts[0] + "," + parts[1] + "," + parts[2] + "]");
        }
        edits.made.push_back(std::move(edit));
    }

    void Choices(const std::string& now, const std::string& path, const std::vector<std::pair<std::string, std::string>>& choices) {
        const auto chosen = std::ranges::find(choices, now, &std::pair<std::string, std::string>::first);
        if (!ImGui::BeginCombo("##value", (mixed_ ? several_ : chosen != choices.end() ? chosen->second : now).c_str(), ImGuiComboFlags_HeightLarge)) return;
        for (const auto& [value, name] : choices) {
            if (ImGui::Selectable((name + "###" + value).c_str(), !mixed_ && value == now) && (mixed_ || value != now)) Change(path, Quoted(value));
        }
        ImGui::EndCombo();
    }

    // A value it Holds.
    void Edit(const Field& field, const Json::Value& value, const std::string& path) {
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Angle: {
            const bool isAngle = field.type == FieldType::Angle;
            const char* digits = isAngle ? kDegrees : kNumber;
            const auto to = Number("##value", *value.AsDouble(), field, digits, mixed_ ? several_ : Format({}, digits, isAngle ? "°" : field.unit),
                                   isAngle ? kDegreesPerPixel : kMetresPerPixel, isAngle ? 180 / std::numbers::pi : 1);
            // An angle to the digits the files have.
            if (to) Change(path, isAngle ? Digits(std::round(*to * 1e7) / 1e7 + 0.0) : Digits(*to));
            return;
        }
        case FieldType::Integer: {
            if (mixed_ || TypingOf("##value") != kNotTyped) {
                const auto to = Number("##value", 0, field, kNumber, several_, kWholePerPixel, 1);
                if (to && std::abs(*to) < 1e15) Change(path, std::to_string(std::llround(*to)));
                return;
            }
            std::int64_t whole = *value.AsInt64();
            const auto bound = [](const std::optional<double>& one) { return static_cast<std::int64_t>(one.value_or(0)); };
            const std::int64_t least = bound(field.min);
            const std::int64_t most = bound(field.max);
            if (ImGui::DragScalar("##value", ImGuiDataType_S64, &whole, kWholePerPixel, field.min ? &least : nullptr, field.max ? &most : nullptr,
                                  Format({}, "%lld", field.unit).c_str())) {
                Change(path, std::to_string(whole));
            }
            Followed();
            return;
        }
        case FieldType::Boolean: {
            bool yes = *value.AsBool() && !mixed_; // the first click is a yes
            const std::string says = mixed_ ? several_ : speech_(yes ? "field.yes" : "field.no");
            if (ImGui::Checkbox((says + "###value").c_str(), &yes)) Change(path, yes ? "true" : "false");
            return;
        }
        case FieldType::Text:
        case FieldType::Id: {
            if (mixed_ || TypingOf("##value") != kNotTyped) {
                const std::string typed = Typed("##value", ImGuiInputTextFlags_None);
                if (typed.empty()) return;
                Given("##value");
                Change(path, Quoted(typed));
                return;
            }
            std::string text(*value.AsString());
            const bool isGiven = ImGui::InputText("##value", &text);
            Followed();
            if (isGiven) Change(path, Quoted(text));
            return;
        }
        case FieldType::Choice:
        case FieldType::Reference: {
            std::vector<std::pair<std::string, std::string>> choices;
            for (const Choice& choice : field.choices) choices.emplace_back(choice.value, speech_(choice.label));
            if (const auto list = shown_.lists.find(ListKey(field.list, field.byFile)); field.type == FieldType::Reference && list != shown_.lists.end()) {
                for (const std::string& id : list->second) choices.emplace_back(id, id);
            }
            Choices(std::string(*value.AsString()), path, choices);
            return;
        }
        case FieldType::Color: {
            const std::array<double, 3> rgb = *detail::ThreeNumbers(value);
            std::array<float, 3> parts{};
            std::ranges::transform(rgb, parts.begin(), [](const double part) { return static_cast<float>(part); });
            if (ImGui::ColorEdit3("##value", parts.data(), ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float | ImGuiColorEditFlags_NoLabel)) {
                const auto part = [&](const std::size_t i) { return Digits(static_cast<double>(parts[i]), "%.3g"); };
                Change(path, "[" + part(0) + "," + part(1) + "," + part(2) + "]");
            }
            Followed();
            if (mixed_) {
                ImGui::SameLine();
                Colored(color::kMuted, several_);
            }
            return;
        }
        case FieldType::Position:
        case FieldType::Size:
        case FieldType::Group:
        case FieldType::List:
        case FieldType::OneOf:
        case FieldType::Span:
        case FieldType::Line:
        case FieldType::Mark:
        case FieldType::Raw: break;
        }
    }

    const Speech& speech_;
    const FieldsShown& shown_;
    const std::string several_;
    const float valuesAt_;
    bool mixed_ = false; // the row's, or the number's
};

} // namespace

FieldEdits DrawFields(const Speech& speech, const FieldsShown& shown) {
    Fields fields(speech, shown);
    std::vector<Fields::Cell> cells;
    for (const FieldsShown::Thing& thing : shown.things) cells.push_back({thing.data, thing.saved, thing.saved.has_value()});
    fields.Draw(shown.fields, cells, {});
    return std::move(fields.edits);
}

void DrawUnknown(const Speech& speech, const std::string_view name, const std::string& value) {
    Unknown(speech, name, value, kValuesAt);
}

} // namespace editor::gui
