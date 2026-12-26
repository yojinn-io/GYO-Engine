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

class Fields final {
public:
    Fields(const Speech& speech, const FieldsShown& shown) : speech_(speech), shown_(shown) {}

    void Draw(const std::vector<Field>& fields, const Json::ObjectView& data, const std::optional<Json::ObjectView>& saved, const std::string& within) {
        for (const Field& field : fields) {
            ImGui::PushID(field.name.c_str());
            Row(field, data.Find(field.name), saved ? saved->Find(field.name) : std::nullopt, detail::Join(within, field.name));
            ImGui::PopID();
        }
        for (const Json::Member& member : data) {
            if (std::ranges::find(fields, member.key, &Field::name) != fields.end()) continue;
            Label(color::kMuted, member.key, speech_("field.unknown"));
            ToValue();
            ColoredWrapped(color::kMuted, detail::TextOf(member.value));
        }
    }

    FieldEdits edits;

private:
    using Value = std::optional<Json::Value>;

    // A number of another writing is no other number.
    static bool SameNumbers(const Json::Value& one, const Json::Value& other) {
        if (one.AsDouble() && other.AsDouble()) return *one.AsDouble() == *other.AsDouble();
        const auto three = detail::ThreeNumbers(one);
        return three && three == detail::ThreeNumbers(other);
    }

    static void Label(const ImU32 color, const std::string_view label, const std::string& help) {
        ImGui::AlignTextToFramePadding();
        ColoredWrapped(color, label);
        if (!help.empty()) ImGui::SetItemTooltip("%s", help.c_str());
    }

    // The value goes beside its label, or under one that is too long for that.
    static void ToValue() {
        const float at = ImGui::GetWindowWidth() * kValuesAt;
        if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x <= ImGui::GetWindowPos().x + at) ImGui::SameLine(at);
        else ImGui::SetCursorPosX(at);
    }

    void Change(const std::string& path, std::string value) { edits.made.push_back({path, std::move(value)}); }

    void Row(const Field& field, const Value& value, const Value& saved, const std::string& path) {
        const bool isGroup = field.type == FieldType::Group && value && value->AsObject();
        const std::string now = value ? detail::TextOf(*value) : "null";
        const std::string before = saved ? detail::TextOf(*saved) : "null";
        const bool isChanged = shown_.saved && now != before && !(value && saved && SameNumbers(*value, *saved));
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        Label(isChanged ? color::kInk : color::kMuted, speech_(field.label), speech_(field.help));
        // At the right end: back to the file's value, or to none.
        std::vector<std::pair<const char*, const std::string*>> back;
        static const std::string kNone = "null";
        if (isChanged && !isGroup && (saved || !field.optional)) back.emplace_back("field.back", &before);
        if (field.optional && value) back.emplace_back("field.take_out", &kNone);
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
                if (ImGui::Button((speech_(word) + "###" + word).c_str())) Change(path, *to);
                at += ImGui::GetItemRectSize().x + ImGui::GetStyle().ItemInnerSpacing.x;
            }
        };
        if (isGroup) {
            drawBack();
            ImGui::Indent(kGroupIndent);
            std::optional<Json::ObjectView> group;
            if (saved && saved->AsObject()) group = *saved->AsObject();
            Draw(field.fields, *value->AsObject(), group, path);
            ImGui::Unindent(kGroupIndent);
        } else if (isThree) {
            drawBack();
            Three_(field, *value, path);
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
        ColoredWrapped(value ? color::kInk : color::kMuted, value ? detail::TextOf(*value) : speech_("field.none"));
        const auto start = StartValue(field, shown_.lists);
        if (!start) return;
        ImGui::SameLine();
        if (ImGui::Button((speech_("field.fill") + "###field.fill").c_str())) Change(path, *start);
    }

    // The widget before this: whether it goes on being used.
    void Followed() { edits.goesOn |= ImGui::IsItemActive(); }

    std::optional<double> Number(const char* id, double number, const Field& field, const char* digits, const std::string& format, const float speed, const double scale) {
        double shown = std::strtod(Digits(number * scale, digits).c_str(), nullptr);
        const auto bound = [&](const std::optional<double>& one) { return one.value_or(0) * scale; };
        const double least = bound(field.min);
        const double most = bound(field.max);
        // A bound is for dragging; a number that is typed is taken and what is wrong with it said.
        const bool moved = ImGui::DragScalar(id, ImGuiDataType_Double, &shown, speed, field.min ? &least : nullptr, field.max ? &most : nullptr, format.c_str());
        Followed();
        if (!moved || !std::isfinite(shown)) return std::nullopt;
        // Dragged, to a tenth of a millimetre; typed, as it is.
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) shown = std::round(shown * 1e4) / 1e4 + 0.0;
        return shown / scale;
    }

    void Three_(const Field& field, const Json::Value& value, const std::string& path) {
        const bool isPlace = field.type == FieldType::Position;
        const std::array<double, 3> three = *detail::ThreeNumbers(value);
        // What is not changed stays as it is written.
        std::vector<std::string> written;
        for (const Json::Value one : *value.AsArray()) written.push_back(detail::TextOf(one));
        Field bounds;
        if (!isPlace) bounds.min = kSmallest;
        const std::array names{std::string(isPlace ? "X" : speech_("field.wide")), speech_("field.high"), std::string(isPlace ? "Z" : speech_("field.deep"))};
        const float between = ImGui::GetStyle().ItemInnerSpacing.x;
        const float width = (ImGui::GetContentRegionAvail().x - 2 * between) / 3;
        bool changed = false;
        for (std::size_t i = 0; i < three.size(); ++i) {
            if (i > 0) ImGui::SameLine(0, between);
            ImGui::SetNextItemWidth(width);
            const auto number = Number(("##" + std::to_string(i)).c_str(), three[i], bounds, kNumber, Format(names[i], kNumber, {}), kMetresPerPixel, 1);
            if (number) written[i] = Digits(*number);
            changed |= number.has_value();
        }
        if (changed) Change(path, "[" + written[0] + "," + written[1] + "," + written[2] + "]");
    }

    void Choices(const std::string& now, const std::string& path, const std::vector<std::pair<std::string, std::string>>& choices) {
        const auto chosen = std::ranges::find(choices, now, &std::pair<std::string, std::string>::first);
        if (!ImGui::BeginCombo("##value", (chosen != choices.end() ? chosen->second : now).c_str(), ImGuiComboFlags_HeightLarge)) return;
        for (const auto& [value, name] : choices) {
            if (ImGui::Selectable((name + "###" + value).c_str(), value == now) && value != now) Change(path, Quoted(value));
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
            const auto to = Number("##value", *number, field, digits, Format({}, digits, isAngle ? "°" : field.unit),
                                   isAngle ? kDegreesPerPixel : kMetresPerPixel, isAngle ? 180 / std::numbers::pi : 1);
            // An angle to the digits the files have.
            if (to) Change(path, isAngle ? Digits(std::round(*to * 1e7) / 1e7 + 0.0) : Digits(*to));
            return true;
        }
        case FieldType::Integer: {
            if (!value.IsIntegerLiteral() || !value.AsInt64()) return false;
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
            bool yes = *now;
            if (ImGui::Checkbox((speech_(yes ? "field.yes" : "field.no") + "###value").c_str(), &yes)) Change(path, yes ? "true" : "false");
            return true;
        }
        case FieldType::Text:
        case FieldType::Id: {
            const auto words = value.AsString();
            if (!words) return false;
            std::string text(*words);
            if (ImGui::InputText("##value", &text)) Change(path, Quoted(text));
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
};

} // namespace

FieldEdits DrawFields(const Speech& speech, const FieldsShown& shown) {
    Fields fields(speech, shown);
    fields.Draw(shown.fields, shown.data, shown.saved, {});
    return std::move(fields.edits);
}

} // namespace editor::gui
