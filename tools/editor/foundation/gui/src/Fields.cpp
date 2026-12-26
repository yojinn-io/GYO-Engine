#include "editor/foundation/gui/Fields.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/json/Writer.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string_view>
#include <utility>

namespace editor::gui {
namespace {

namespace Json = GYO::Engine::Json;

// Where the values begin, in parts of the pane's width.
constexpr float kValuesAt = 0.38F;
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
void ToValue() {
    const float at = ImGui::GetWindowWidth() * kValuesAt;
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x <= ImGui::GetWindowPos().x + at) ImGui::SameLine(at);
    else ImGui::SetCursorPosX(at);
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

    Fields(const Speech& speech, const FieldsShown& shown) : speech_(speech), shown_(shown), several_(speech("field.several")) {}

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
        for (const Json::Member& member : *of.front().now->AsObject()) {
            if (std::ranges::find(fields, member.key, &Field::name) != fields.end()) continue;
            DrawUnknown(speech_, member.key, IsMixed(in(member.key)) ? several_ : detail::TextOf(member.value));
        }
    }

    FieldEdits edits;

private:
    static bool IsMixed(const std::vector<Cell>& cells) {
        return std::ranges::any_of(cells, [&](const Cell& one) { return !IsSame(one.now, cells.front().now); });
    }

    void Change(const std::string& path, const std::string& value) { edits.made.push_back({path, std::vector(shown_.things.size(), value)}); }

    void Row(const Field& field, const std::vector<Cell>& cells, const std::string& path) {
        const Value& value = cells.front().now;
        mixed_ = IsMixed(cells);
        const bool isGroup = field.type == FieldType::Group && std::ranges::all_of(cells, [](const Cell& one) { return one.now && one.now->AsObject(); });
        const auto isChanged = [](const Cell& one) { return one.isInFile && !IsSame(one.now, one.saved); };
        const bool anyChanged = std::ranges::any_of(cells, isChanged);
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        Label(anyChanged ? color::kInk : color::kMuted, speech_(field.label), speech_(field.help));
        // At the right end: back to the file's value, or to none.
        std::vector<std::pair<const char*, std::vector<std::string>>> back;
        if (anyChanged && !isGroup) {
            std::vector<std::string> before;
            bool can = true;
            for (const Cell& one : cells) {
                before.push_back(TextOf(isChanged(one) ? one.saved : one.now));
                can &= !isChanged(one) || one.saved || !field.optional; // else it is taken out
            }
            if (can) back.emplace_back("field.back", std::move(before));
        }
        if (field.optional && std::ranges::any_of(cells, [](const Cell& one) { return one.now.has_value(); })) {
            back.emplace_back("field.take_out", std::vector<std::string>(cells.size(), "null"));
        }
        float wide = 0;
        for (const auto& [word, to] : back) {
            wide += ImGui::CalcTextSize(speech_(word).c_str()).x + 2 * ImGui::GetStyle().FramePadding.x + ImGui::GetStyle().ItemInnerSpacing.x;
        }
        if (!shown_.reveal.empty() && path == shown_.reveal) ImGui::SetScrollHereY();
        const bool isThree = value && (field.type == FieldType::Position || field.type == FieldType::Size) && detail::ThreeNumbers(*value);
        const auto drawBack = [&] {
            float at = right - wide + ImGui::GetStyle().ItemInnerSpacing.x;
            for (const auto& [word, to] : back) {
                ImGui::SameLine(at);
                if (ImGui::Button((speech_(word) + "###" + word).c_str())) edits.made.push_back({path, to});
                at += ImGui::GetItemRectSize().x + ImGui::GetStyle().ItemInnerSpacing.x;
            }
        };
        if (isGroup) {
            drawBack();
            ImGui::Indent(kGroupIndent);
            Draw(field.fields, cells, path);
            ImGui::Unindent(kGroupIndent);
        } else if (isThree) {
            drawBack();
            Three_(field, cells, path);
        } else {
            ToValue();
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - wide);
            if (!value || !Edit(field, *value, path)) AsWritten(field, value, path);
            if (!back.empty()) drawBack();
        }
        for (const Problem& problem : shown_.problems) {
            if (problem.member == path) ColoredWrapped(ColorOf(problem.severity), problem.Message(speech_.words, speech_.language));
        }
    }

    // One that is empty or holds what the field cannot, and what to go on from.
    void AsWritten(const Field& field, const Value& value, const std::string& path) {
        ColoredWrapped(value ? color::kInk : color::kMuted, mixed_ ? several_ : value ? detail::TextOf(*value) : speech_("field.none"));
        const auto start = StartValue(field, shown_.lists);
        if (!start) return;
        ImGui::SameLine();
        if (ImGui::Button((speech_("field.fill") + "###field.fill").c_str())) Change(path, *start);
    }

    // The widget before this: whether it goes on being used.
    void Followed() { edits.goesOn |= ImGui::IsItemActive(); }

    std::optional<double> Number(const char* id, double number, const Field& field, const char* digits, const std::string& format, const float speed, const double scale) {
        // Several begin at what no one types, so that the first one's number is taken too.
        double shown = mixed_ ? -0.0 : std::strtod(Digits(number * scale, digits).c_str(), nullptr);
        const auto bound = [&](const std::optional<double>& one) { return one.value_or(0) * scale; };
        const double least = bound(field.min);
        const double most = bound(field.max);
        // A bound is for dragging; a number that is typed is taken and what is wrong with it said.
        const bool moved = ImGui::DragScalar(id, ImGuiDataType_Double, &shown, speed, field.min ? &least : nullptr, field.max ? &most : nullptr, format.c_str());
        Followed();
        if (!moved || !std::isfinite(shown)) return std::nullopt;
        const bool isDragged = ImGui::IsMouseDragging(ImGuiMouseButton_Left);
        if (mixed_ && isDragged) return std::nullopt; // there is no number to begin at
        // Dragged, to a tenth of a millimetre; typed, as it is.
        if (isDragged) shown = std::round(shown * 1e4) / 1e4 + 0.0;
        return shown / scale;
    }

    void Three_(const Field& field, const std::vector<Cell>& cells, const std::string& path) {
        const bool isPlace = field.type == FieldType::Position;
        const std::array<double, 3> three = *detail::ThreeNumbers(*cells.front().now);
        // What is not changed stays as it is written, each thing's own.
        std::vector<std::vector<std::string>> written;
        for (const Cell& cell : cells) {
            const bool isOne = cell.now && detail::ThreeNumbers(*cell.now);
            auto& parts = written.emplace_back();
            for (const Json::Value one : *(isOne ? cell.now : cells.front().now)->AsArray()) parts.push_back(detail::TextOf(one));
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
            if (!number) continue;
            for (auto& parts : written) parts[i] = Digits(*number);
            changed = true;
        }
        if (!changed) return;
        FieldEdits::Edit edit{path, {}};
        for (const auto& parts : written) edit.values.push_back("[" + parts[0] + "," + parts[1] + "," + parts[2] + "]");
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

    // False for a value the field does not have, or a field that is shown as written.
    bool Edit(const Field& field, const Json::Value& value, const std::string& path) {
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Angle: {
            const auto number = value.AsDouble();
            if (!number) return false;
            const bool isAngle = field.type == FieldType::Angle;
            const char* digits = isAngle ? kDegrees : kNumber;
            const auto to = Number("##value", *number, field, digits, mixed_ ? several_ : Format({}, digits, isAngle ? "°" : field.unit),
                                   isAngle ? kDegreesPerPixel : kMetresPerPixel, isAngle ? 180 / std::numbers::pi : 1);
            // An angle to the digits the files have.
            if (to) Change(path, isAngle ? Digits(std::round(*to * 1e7) / 1e7 + 0.0) : Digits(*to));
            return true;
        }
        case FieldType::Integer: {
            if (!value.IsIntegerLiteral() || !value.AsInt64()) return false;
            if (mixed_) {
                const auto to = Number("##value", 0, field, kNumber, several_, kWholePerPixel, 1);
                if (to && std::abs(*to) < 1e15) Change(path, std::to_string(std::llround(*to)));
                return true;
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
            return true;
        }
        case FieldType::Boolean: {
            const auto now = value.AsBool();
            if (!now) return false;
            bool yes = *now && !mixed_; // the first click is a yes
            const std::string says = mixed_ ? several_ : speech_(yes ? "field.yes" : "field.no");
            if (ImGui::Checkbox((says + "###value").c_str(), &yes)) Change(path, yes ? "true" : "false");
            return true;
        }
        case FieldType::Text:
        case FieldType::Id: {
            const auto words = value.AsString();
            if (!words) return false;
            std::string text(mixed_ ? std::string_view() : *words);
            if (ImGui::InputTextWithHint("##value", mixed_ ? several_.c_str() : "", &text)) Change(path, Quoted(text));
            Followed();
            return true;
        }
        case FieldType::Choice:
        case FieldType::Reference: {
            const auto now = value.AsString();
            if (!now) return false;
            std::vector<std::pair<std::string, std::string>> choices;
            for (const Choice& choice : field.choices) choices.emplace_back(choice.value, speech_(choice.label));
            if (const auto list = shown_.lists.find(field.list); field.type == FieldType::Reference && list != shown_.lists.end()) {
                for (const std::string& id : list->second) choices.emplace_back(id, id);
            }
            Choices(std::string(*now), path, choices);
            return true;
        }
        case FieldType::Color: {
            const auto rgb = detail::ThreeNumbers(value);
            if (!rgb) return false;
            std::array<float, 3> parts{};
            std::ranges::transform(*rgb, parts.begin(), [](const double part) { return static_cast<float>(part); });
            if (ImGui::ColorEdit3("##value", parts.data(), ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float | ImGuiColorEditFlags_NoLabel)) {
                const auto part = [&](const std::size_t i) { return Digits(static_cast<double>(parts[i]), "%.3g"); };
                Change(path, "[" + part(0) + "," + part(1) + "," + part(2) + "]");
            }
            Followed();
            if (mixed_) {
                ImGui::SameLine();
                Colored(color::kMuted, several_);
            }
            return true;
        }
        case FieldType::Position:
        case FieldType::Size:
        case FieldType::Group:
        case FieldType::Raw: break;
        }
        return false;
    }

    const Speech& speech_;
    const FieldsShown& shown_;
    const std::string several_;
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
    Label(color::kMuted, name, speech("field.unknown"));
    ToValue();
    ColoredWrapped(color::kMuted, value);
}

} // namespace editor::gui
