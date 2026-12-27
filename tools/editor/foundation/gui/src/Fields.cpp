#include "editor/foundation/gui/Fields.hpp"

#include "editor/foundation/JsonRead.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string_view>

namespace editor::gui {
namespace {

namespace Json = GYO::Engine::Json;

// Where the values begin, in parts of the pane's width.
constexpr float kValuesAt = 0.38F;
constexpr float kGroupIndent = 16;
// A space that a line does not end at: a number is never on another line than its letter or its unit.
constexpr std::string_view kKeptTogether = "\xC2\xA0";

std::string Short(const double number) {
    // To a tenth of a millimetre, as positions are written; an angle in degrees comes out whole: 90, not 89.9999954.
    std::array<char, 32> text{};
    static_cast<void>(std::snprintf(text.data(), text.size(), "%.10g", std::round(number * 1e4) / 1e4 + 0.0));
    return text.data();
}

std::optional<std::string> Known(const Speech& speech, const Field& field, const Json::Value& value) {
    switch (field.type) {
    case FieldType::Angle:
        if (const auto angle = value.AsDouble()) return Short(*angle * 180 / std::numbers::pi) + speech("field.degrees");
        break;
    case FieldType::Boolean:
        if (const auto yes = value.AsBool()) return speech(*yes ? "field.yes" : "field.no");
        break;
    case FieldType::Text:
    case FieldType::Id:
    case FieldType::Reference:
        if (const auto text = value.AsString()) return std::string(*text);
        break;
    case FieldType::Choice:
        if (const auto text = value.AsString()) {
            const auto choice = std::ranges::find(field.choices, *text, &Choice::value);
            return choice != field.choices.end() ? speech(choice->label) : std::string(*text);
        }
        break;
    case FieldType::Position:
        if (const auto at = detail::ThreeNumbers(value)) {
            return speech("field.position", {{"x", Short((*at)[0])}, {"y", Short((*at)[1])}, {"z", Short((*at)[2])}});
        }
        break;
    case FieldType::Size:
        if (const auto size = detail::ThreeNumbers(value)) return Short((*size)[0]) + " × " + Short((*size)[1]) + " × " + Short((*size)[2]);
        break;
    case FieldType::Number:
    case FieldType::Integer:
        if (value.AsDouble()) return detail::TextOf(value);
        break;
    case FieldType::Color:
    case FieldType::Group:
    case FieldType::Raw: break;
    }
    return std::nullopt;
}

void Label(const std::string_view label, const std::string& help) {
    ImGui::AlignTextToFramePadding();
    ColoredWrapped(color::kMuted, label);
    if (!help.empty()) ImGui::SetItemTooltip("%s", help.c_str());
}

// The value goes beside its label, or under one that is too long for that.
void ToValue() {
    const float at = ImGui::GetWindowWidth() * kValuesAt;
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x <= ImGui::GetWindowPos().x + at) ImGui::SameLine(at);
    else ImGui::SetCursorPosX(at);
}

void Draw(const Speech& speech, const std::vector<Field>& fields, const Json::ObjectView& data, const Problems& problems,
          const std::string& within) {
    for (const Field& field : fields) {
        const std::string path = detail::Join(within, field.name);
        const std::optional<Json::Value> value = data.Find(field.name);
        std::optional<Json::ObjectView> group;
        if (field.type == FieldType::Group && value && value->AsObject()) group = *value->AsObject();
        ImGui::PushID(field.name.c_str());
        Label(speech(field.label), speech(field.help));
        if (group) {
            ImGui::Indent(kGroupIndent);
            Draw(speech, field.fields, *group, problems, path);
            ImGui::Unindent(kGroupIndent);
        } else {
            ToValue();
            const auto rgb = field.type == FieldType::Color && value ? detail::ThreeNumbers(*value) : std::nullopt;
            if (rgb) {
                const auto part = [&](const std::size_t i) { return static_cast<float>((*rgb)[i]); };
                ImGui::ColorButton("##color", {part(0), part(1), part(2), 1}, ImGuiColorEditFlags_NoDragDrop, {0, 0});
            } else {
                ColoredWrapped(value ? color::kInk : color::kMuted, TextOfValue(speech, field, value));
            }
        }
        for (const Problem& problem : problems) {
            if (problem.member != path) continue;
            ColoredWrapped(ColorOf(problem.severity), problem.Message(speech.words, speech.language));
        }
        ImGui::PopID();
    }
    for (const Json::Member& member : data) {
        if (std::ranges::find(fields, member.key, &Field::name) != fields.end()) continue;
        Label(member.key, speech("field.unknown"));
        ToValue();
        ColoredWrapped(color::kMuted, detail::TextOf(member.value));
    }
}

} // namespace

std::string TextOfValue(const Speech& speech, const Field& field, const std::optional<Json::Value>& value) {
    if (!value) return speech("field.none");
    auto text = Known(speech, field, *value);
    if (!text) return detail::TextOf(*value);
    if (!field.unit.empty()) text->append(kKeptTogether).append(field.unit);
    return std::move(*text);
}

void DrawFields(const Speech& speech, const std::vector<Field>& fields, const Json::ObjectView& data, const Problems& problems) {
    Draw(speech, fields, data, problems, {});
}

} // namespace editor::gui
