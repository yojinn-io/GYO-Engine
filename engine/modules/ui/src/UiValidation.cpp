// Validating a gyo.ui document (ported from master's engine/ui/src/UiValidation.cpp; the rules, failure codes and
// JSON Pointers are master's). Parse calls it after reading and adds the source to the failure; Serialize calls it
// before writing.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "engine/ui/UiDocumentCodec.hpp"
#include "engine/ui/UiLayout.hpp"
#include "UiDetail.hpp"

namespace GYO::Engine::Ui {
namespace {

[[nodiscard]] UiResult<void> Invalid(
    std::string message,
    std::string path,
    UiFailureCode code = UiFailureCode::ValidationFailed) {
    return Base::Err(UiFailure(code, std::move(message), {}, std::move(path)));
}

[[nodiscard]] bool IsUnit(float value) noexcept {
    return std::isfinite(value) && value >= 0.0F && value <= 1.0F;
}

// A colour a document holds (its colors, a color preview): linear channels in [0,1], as sRGB hex decodes to.
[[nodiscard]] bool IsUnitColor(const UiColor value) noexcept {
    return IsUnit(value.red) && IsUnit(value.green) && IsUnit(value.blue) && IsUnit(value.alpha);
}

// A preview value holds a colour that is not one (MatchesScalar has checked its type).
[[nodiscard]] bool IsBadColor(const UiScalarValue& value) noexcept {
    const auto* color = std::get_if<UiColor>(&value);
    return color != nullptr && !IsUnitColor(*color);
}

[[nodiscard]] bool MatchesScalar(
    const UiScalarValue& value,
    UiScalarType type) noexcept {
    switch (type) {
    case UiScalarType::String:
    case UiScalarType::Enum:
        return std::holds_alternative<std::string>(value);
    case UiScalarType::Integer:
        return std::holds_alternative<std::int64_t>(value);
    case UiScalarType::Number:
        return std::holds_alternative<double>(value);
    case UiScalarType::Boolean:
        return std::holds_alternative<bool>(value);
    case UiScalarType::Color:
        return std::holds_alternative<UiColor>(value);
    }
    return false;
}

[[nodiscard]] bool MatchesBinding(
    const UiBindingValue& value,
    UiBindingType type) noexcept {
    switch (type) {
    case UiBindingType::String:
    case UiBindingType::Enum:
        return std::holds_alternative<std::string>(value);
    case UiBindingType::Integer:
        return std::holds_alternative<std::int64_t>(value);
    case UiBindingType::Number:
        return std::holds_alternative<double>(value);
    case UiBindingType::Boolean:
        return std::holds_alternative<bool>(value);
    case UiBindingType::List:
        return std::holds_alternative<UiList>(value);
    case UiBindingType::Color:
        return std::holds_alternative<UiColor>(value);
    }
    return false;
}

struct ValidationContext final {
    const UiDocument& document;
    std::unordered_map<std::string_view, const UiActionDeclaration*> actions;
    std::unordered_map<std::string_view, const UiBindingDeclaration*> bindings;
    std::unordered_set<std::string_view> colors;
    std::unordered_set<std::string_view> fonts;
};

[[nodiscard]] UiResult<void> ValidateValueReference(
    const UiValueReference& reference,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    if (reference.id.empty()) {
        return Invalid("value reference cannot be empty", path);
    }
    if (reference.kind == UiValueReferenceKind::Binding) {
        const auto found = context.bindings.find(reference.id);
        if (found == context.bindings.end()) {
            return Invalid("unknown binding '" + reference.id + "'", path, UiFailureCode::MissingReference);
        }
        if (found->second->type == UiBindingType::List) {
            return Invalid("a list binding is not a single value", path, UiFailureCode::BindingTypeMismatch);
        }
        return {};
    }
    if (listBinding == nullptr) {
        return Invalid("item_field is valid only inside a fixed_step_list template", path);
    }
    if (!listBinding->itemFields.contains(reference.id)) {
        return Invalid("unknown list item field '" + reference.id + "'", path, UiFailureCode::MissingReference);
    }
    return {};
}

// A value source standing alone (visible, an anchor's or a position's axis, a picture): a binding of one of bindingTypes, or a list
// item field of one of fieldTypes inside a fixed_step_list template.
[[nodiscard]] UiResult<void> ValidateTypedReference(
    const UiValueReference& reference,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path,
    const std::initializer_list<UiBindingType> bindingTypes,
    const std::initializer_list<UiScalarType> fieldTypes,
    const std::string_view expected) {
    auto validation = ValidateValueReference(reference, context, listBinding, path);
    if (!validation) return validation;
    const bool matches = reference.kind == UiValueReferenceKind::Binding
        ? std::find(bindingTypes.begin(), bindingTypes.end(), context.bindings.at(reference.id)->type) != bindingTypes.end()
        : std::find(fieldTypes.begin(), fieldTypes.end(), listBinding->itemFields.at(reference.id)) != fieldTypes.end();
    if (!matches) {
        return Invalid("the value source must be " + std::string(expected), path, UiFailureCode::BindingTypeMismatch);
    }
    return {};
}

// A selection's cases: exactly the domain of what selects (a boolean or enum binding, or from version 8 a boolean list
// item field), each a colour in colors where valuesAreColors.
[[nodiscard]] UiResult<void> ValidateCases(
    const UiValueReference& selection,
    const std::map<std::string, std::string, std::less<>>& cases,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path,
    bool valuesAreColors) {
    std::vector<std::string> requiredCases;
    if (selection.kind == UiValueReferenceKind::ItemField) {
        if (context.document.version < 8) {
            return Invalid("a selection by a list item field needs gyo.ui version 8", path + "/item_field",
                           UiFailureCode::UnsupportedVersion);
        }
        auto validation = ValidateTypedReference(selection, context, listBinding, path + "/item_field", {},
                                                 {UiScalarType::Boolean}, "a boolean");
        if (!validation) return validation;
        requiredCases = {"false", "true"};
    } else {
        const auto found = context.bindings.find(selection.id);
        if (found == context.bindings.end()) {
            return Invalid("unknown selection binding '" + selection.id + "'", path + "/binding", UiFailureCode::MissingReference);
        }
        const UiBindingDeclaration& binding = *found->second;
        if (binding.type == UiBindingType::Boolean) {
            requiredCases = {"false", "true"};
        } else if (binding.type == UiBindingType::Enum) {
            requiredCases = binding.enumValues;
        } else {
            return Invalid("selection binding must be boolean or enum", path + "/binding", UiFailureCode::BindingTypeMismatch);
        }
    }
    if (cases.size() != requiredCases.size()) {
        return Invalid("selection cases must exactly cover the binding domain", path + "/cases");
    }
    for (const std::string& required : requiredCases) {
        const auto selected = cases.find(required);
        if (selected == cases.end()) {
            return Invalid("selection case '" + required + "' is missing", path + "/cases");
        }
        if (valuesAreColors && !context.colors.contains(selected->second)) {
            return Invalid("unknown color '" + selected->second + "'", path + "/cases/" + required, UiFailureCode::MissingReference);
        }
    }
    return {};
}

// An axis of a rect read from a value source, written at path.
[[nodiscard]] UiResult<void> ValidateAxisSource(const UiValueReference& reference, const ValidationContext& context,
                                                const UiBindingDeclaration* listBinding, const std::string& path) {
    return ValidateTypedReference(reference, context, listBinding, path, {UiBindingType::Number, UiBindingType::Integer},
                                  {UiScalarType::Number, UiScalarType::Integer}, "a number or an integer");
}

// A rect's anchors: numbers in [0, 1] in order, or (version 10) value sources, whose values the layout holds to the
// same. The number under a source is not used, so any finite one may stay there: an editor may leave it.
[[nodiscard]] UiResult<void> ValidateAnchors(
    const UiRectTransform& rect,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    const auto unordered = [&path] { return Invalid("anchor_min/anchor_max must be ordered values in [0,1]", path); };
    const float anchorMin[] = {rect.anchorMin.x, rect.anchorMin.y};
    const float anchorMax[] = {rect.anchorMax.x, rect.anchorMax.y};
    for (std::size_t axis = 0; axis < 2; ++axis) {
        for (const auto& [source, number, name] :
             {std::tuple{&rect.anchorMinSources[axis], anchorMin[axis], "anchor_min/"},
              std::tuple{&rect.anchorMaxSources[axis], anchorMax[axis], "anchor_max/"}}) {
            if (!*source) {
                if (!IsUnit(number)) return unordered();
                continue;
            }
            const std::string member = name + std::to_string(axis);
            if (context.document.version < 10) {
                return Invalid(member + " read from a value source needs gyo.ui version 10", path + "/" + member,
                               UiFailureCode::UnsupportedVersion);
            }
            auto validation = ValidateAxisSource(**source, context, listBinding, path + "/" + member);
            if (!validation) return validation;
        }
        if (!Detail::IsAnchorRead(rect, axis) && anchorMin[axis] > anchorMax[axis]) return unordered();
    }
    return {};
}

// A rect's version 4 members: the position's value sources, fit_content and the size limits.
[[nodiscard]] UiResult<void> ValidateRectVersion4(
    const UiRectTransform& rect,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    const bool written = rect.positionSources[0] || rect.positionSources[1] || rect.fitContent || rect.minSize[0] ||
                         rect.minSize[1] || rect.maxSize[0] || rect.maxSize[1];
    if (!written) return {};
    const auto versionError = [&](const std::string& member) {
        return Invalid(member + " needs gyo.ui version 4", path + "/" + member, UiFailureCode::UnsupportedVersion);
    };
    for (std::size_t axis = 0; axis < 2; ++axis) {
        const std::string axisPath = "position/" + std::to_string(axis);
        if (!rect.positionSources[axis]) continue;
        if (context.document.version < 4) return versionError(axisPath);
        auto validation = ValidateAxisSource(*rect.positionSources[axis], context, listBinding, path + "/" + axisPath);
        if (!validation) return validation;
    }
    if (rect.fitContent) {
        if (context.document.version < 4) return versionError("fit_content");
        const float anchorMin[] = {rect.anchorMin.x, rect.anchorMin.y};
        const float anchorMax[] = {rect.anchorMax.x, rect.anchorMax.y};
        for (std::size_t axis = 0; axis < 2; ++axis) {
            // Anchors that are read may come apart in any frame.
            if ((*rect.fitContent)[axis] && (Detail::IsAnchorRead(rect, axis) || anchorMin[axis] != anchorMax[axis])) {
                return Invalid("an axis sized by its content needs its anchors at one point", path + "/fit_content");
            }
        }
    }
    constexpr std::string_view kMinNames[] = {"min_width", "min_height"};
    constexpr std::string_view kMaxNames[] = {"max_width", "max_height"};
    for (std::size_t axis = 0; axis < 2; ++axis) {
        for (const auto& [limit, name] : {std::pair{rect.minSize[axis], kMinNames[axis]},
                                          std::pair{rect.maxSize[axis], kMaxNames[axis]}}) {
            if (!limit) continue;
            if (context.document.version < 4) return versionError(std::string(name));
            if (!std::isfinite(*limit) || *limit < 0.0F) {
                return Invalid(std::string(name) + " must be finite and not negative", path + "/" + std::string(name));
            }
        }
        if (rect.minSize[axis] && rect.maxSize[axis] && *rect.maxSize[axis] < *rect.minSize[axis]) {
            return Invalid(std::string(kMaxNames[axis]) + " cannot be less than " + std::string(kMinNames[axis]),
                           path + "/" + std::string(kMaxNames[axis]));
        }
    }
    return {};
}

[[nodiscard]] UiResult<void> ValidateTextSource(
    const UiTextSource& source,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    switch (source.kind) {
    case UiTextSourceKind::Literal:
        return {};
    case UiTextSourceKind::Value:
        return ValidateValueReference(source.value, context, listBinding, path);
    case UiTextSourceKind::Compose: {
        if (source.composeFormat.empty() || source.placeholders.empty()) {
            return Invalid("compose requires a format and at least one placeholder", path);
        }
        std::unordered_set<std::string> used;
        for (std::size_t index = 0; index < source.composeFormat.size();) {
            const char current = source.composeFormat[index];
            if (current == '{') {
                if (index + 1U < source.composeFormat.size() &&
                    source.composeFormat[index + 1U] == '{') {
                    index += 2U;
                    continue;
                }
                const std::size_t end = source.composeFormat.find('}', index + 1U);
                if (end == std::string::npos) {
                    return Invalid("compose format has an unclosed placeholder", path + "/format");
                }
                const std::string name = source.composeFormat.substr(index + 1U, end - index - 1U);
                const bool validName = !name.empty() &&
                    (std::isalpha(static_cast<unsigned char>(name.front())) || name.front() == '_') &&
                    std::all_of(name.begin() + 1, name.end(), [](char value) {
                        return std::isalnum(static_cast<unsigned char>(value)) || value == '_';
                    });
                if (!validName || !source.placeholders.contains(name)) {
                    return Invalid("compose format refers to an unknown or invalid placeholder '" + name + "'", path + "/format");
                }
                used.emplace(name);
                index = end + 1U;
                continue;
            }
            if (current == '}') {
                if (index + 1U < source.composeFormat.size() &&
                    source.composeFormat[index + 1U] == '}') {
                    index += 2U;
                    continue;
                }
                return Invalid("compose format has an unmatched closing brace", path + "/format");
            }
            ++index;
        }
        if (used.size() != source.placeholders.size()) {
            return Invalid("every compose placeholder must occur in format", path + "/placeholders");
        }
        for (const auto& [name, placeholder] : source.placeholders) {
            auto validation = ValidateValueReference(
                placeholder.value,
                context,
                listBinding,
                path + "/placeholders/" + name);
            if (!validation) return validation;
        }
        return {};
    }
    case UiTextSourceKind::Select:
        return ValidateCases(source.selection, source.cases, context, listBinding, path, false);
    }
    return Invalid("unknown text source kind", path);
}

// A colour source not written is valid (its default, or not drawn). writtenAsName: a colour written as a name before
// version 8 (a background's, a slider's track, fill and thumb, a placeholder's), which takes a selection from version 8.
[[nodiscard]] UiResult<void> ValidateColorSource(
    const std::optional<UiColorSource>& written,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path,
    const bool writtenAsName) {
    if (!written) return {};
    const UiColorSource& source = *written;
    switch (source.kind) {
    case UiColorSourceKind::Color:
        if (!context.colors.contains(source.color)) {
            return Invalid("unknown color '" + source.color + "'", path, UiFailureCode::MissingReference);
        }
        return {};
    case UiColorSourceKind::Select:
        if (writtenAsName && context.document.version < 8) {
            return Invalid("a selected colour here needs gyo.ui version 8", path, UiFailureCode::UnsupportedVersion);
        }
        return ValidateCases(source.selection, source.cases, context, listBinding, path, true);
    case UiColorSourceKind::Value:
        if (context.document.version < 8) {
            return Invalid("a colour read from a value source needs gyo.ui version 8", path,
                           UiFailureCode::UnsupportedVersion);
        }
        return ValidateTypedReference(source.value, context, listBinding, path, {UiBindingType::Color},
                                      {UiScalarType::Color}, "a color");
    }
    return Invalid("unknown color source kind", path);
}

[[nodiscard]] UiResult<void> ValidateTextStyle(
    const UiTextStyle& style,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    if (!std::isfinite(style.pointSize) || style.pointSize <= 0.0F) {
        return Invalid("point_size must be finite and positive", path + "/point_size");
    }
    if (!style.font.empty() && !context.fonts.contains(style.font)) {
        return Invalid("unknown font alias '" + style.font + "'", path + "/font", UiFailureCode::MissingReference);
    }
    if (style.overflow && context.document.version < 3) {
        return Invalid("text_overflow needs gyo.ui version 3", path + "/text_overflow", UiFailureCode::UnsupportedVersion);
    }
    if (style.lineBreak && context.document.version < 4) {
        return Invalid("line_break needs gyo.ui version 4", path + "/line_break", UiFailureCode::UnsupportedVersion);
    }
    return ValidateColorSource(style.color, context, listBinding, path + "/text_color", false);
}

// A pressable element's background colours, then the colours of colors (key, colour) it names besides.
[[nodiscard]] UiResult<void> ValidateElementColors(
    const UiElement& element,
    const std::initializer_list<std::pair<std::string_view, const std::optional<UiColorSource>*>> colors,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    for (const auto& [name, color] : {std::pair<std::string_view, const std::optional<UiColorSource>*>{
                                          "background/normal", &element.background.normal},
                                      {"background/focused", &element.background.focused},
                                      {"background/pressed", &element.background.pressed},
                                      {"background/hovered", &element.background.hovered}}) {
        auto validation = ValidateColorSource(*color, context, listBinding, path + "/" + std::string(name), true);
        if (!validation) return validation;
    }
    for (const auto& [name, color] : colors) {
        auto validation = ValidateColorSource(*color, context, listBinding, path + "/" + std::string(name), true);
        if (!validation) return validation;
    }
    return {};
}

[[nodiscard]] bool AreLengths(const std::array<float, 4>& values) noexcept {
    return std::all_of(values.begin(), values.end(),
                       [](const float value) { return std::isfinite(value) && value >= 0.0F; });
}

// An image's picture: an asset id, or (version 11) a string that is one when it is read.
[[nodiscard]] UiResult<void> ValidateTexture(
    const UiElement& element,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    if (!element.textureSource) {
        if (element.textureAsset.empty()) return Invalid("texture_asset cannot be empty", path);
        return {};
    }
    if (context.document.version < 11) {
        return Invalid("texture_asset read from a value source needs gyo.ui version 11", path,
                       UiFailureCode::UnsupportedVersion);
    }
    if (!element.textureAsset.empty()) return Invalid("texture_asset is an id or a value source, not both", path);
    return ValidateTypedReference(*element.textureSource, context, listBinding, path, {UiBindingType::String},
                                  {UiScalarType::String}, "a string");
}

// What version 9 adds to an element: radius, border, slice and show_value.
[[nodiscard]] UiResult<void> ValidateElementVersion9(
    const UiElement& element,
    const ValidationContext& context,
    const UiBindingDeclaration* listBinding,
    const std::string& path) {
    const bool pressable = IsInteractive(element.type);
    const bool box = pressable || element.type == UiElementType::Panel;
    for (const auto& [name, written, taken] :
         {std::tuple{"radius", element.radius.has_value(), box}, std::tuple{"border", element.border.has_value(), box},
          std::tuple{"slice", element.slice.has_value(), element.type == UiElementType::Image},
          std::tuple{"show_value", element.showValue.has_value(), element.type == UiElementType::HorizontalSlider}}) {
        if (!written) continue;
        const std::string at = path + "/" + name;
        if (context.document.version < 9) {
            return Invalid(std::string(name) + " needs gyo.ui version 9", at, UiFailureCode::UnsupportedVersion);
        }
        if (!taken) return Invalid(std::string("this element does not take ") + name, at);
    }
    if (element.radius && !AreLengths(*element.radius)) {
        return Invalid("radius must be finite and not negative", path + "/radius");
    }
    if (element.slice) {
        if (!AreLengths(element.slice->insets)) {
            return Invalid("slice insets must be finite and not negative", path + "/slice/insets");
        }
        if (element.slice->scale && (!std::isfinite(*element.slice->scale) || *element.slice->scale <= 0.0F)) {
            return Invalid("slice scale must be finite and positive", path + "/slice/scale");
        }
    }
    if (!element.border) return {};
    const UiBorder& border = *element.border;
    if (!AreLengths(border.width)) return Invalid("border width must be finite and not negative", path + "/border/width");
    // The colour the other kind of element has would not be written.
    if (pressable && border.color) return Invalid("this border's color is in its colors", path + "/border/color");
    if (!pressable) {
        const UiButtonColors& states = border.colors;
        if (states.normal || states.focused || states.pressed || states.hovered) {
            return Invalid("this border has one color, not colors", path + "/border/colors");
        }
        if (!border.color) return Invalid("a border needs a color", path + "/border/color");
        return ValidateColorSource(border.color, context, listBinding, path + "/border/color", false);
    }
    if (!border.colors.normal) return Invalid("a border needs a normal color", path + "/border/colors/normal");
    for (const auto& [name, color] :
         {std::pair{"normal", &border.colors.normal}, std::pair{"focused", &border.colors.focused},
          std::pair{"pressed", &border.colors.pressed}, std::pair{"hovered", &border.colors.hovered}}) {
        auto validation = ValidateColorSource(*color, context, listBinding, path + "/border/colors/" + name, true);
        if (!validation) return validation;
    }
    return {};
}

struct CanvasElementState final {
    std::unordered_set<std::string> ids;
    std::vector<std::string> interactive;
};

[[nodiscard]] UiResult<void> ValidateElements(
    const std::vector<UiElement>& elements,
    const ValidationContext& context,
    CanvasElementState& state,
    const UiBindingDeclaration* listBinding,
    bool insideListTemplate,
    const std::string& path) {
    for (std::size_t index = 0; index < elements.size(); ++index) {
        const UiElement& element = elements[index];
        const std::string elementPath = path + "/" + std::to_string(index);
        if (element.id.empty()) {
            return Invalid("element id cannot be empty", elementPath + "/id");
        }
        if (!state.ids.emplace(element.id).second) {
            return Invalid("duplicate element id '" + element.id + "'", elementPath + "/id");
        }
        const UiRectTransform& rect = element.rect;
        if (!Math::IsFinite(rect.anchorMin) || !Math::IsFinite(rect.anchorMax) ||
            !Math::IsFinite(rect.pivot) || !Math::IsFinite(rect.position) ||
            !Math::IsFinite(rect.sizeDelta)) {
            return Invalid("rect transform values must be finite", elementPath + "/rect");
        }
        if (auto validation = ValidateAnchors(rect, context, listBinding, elementPath + "/rect"); !validation) {
            return validation;
        }
        if (!IsUnit(rect.pivot.x) || !IsUnit(rect.pivot.y)) {
            return Invalid("pivot must be in [0,1]", elementPath + "/rect/pivot");
        }
        if (auto validation = ValidateRectVersion4(rect, context, listBinding, elementPath + "/rect"); !validation) {
            return validation;
        }
        if (element.visible) {
            if (context.document.version < 4) {
                return Invalid("visible needs gyo.ui version 4", elementPath + "/visible", UiFailureCode::UnsupportedVersion);
            }
            auto validation = ValidateTypedReference(*element.visible, context, listBinding, elementPath + "/visible",
                                                     {UiBindingType::Boolean}, {UiScalarType::Boolean}, "a boolean");
            if (!validation) return validation;
        }
        if (element.pickable && context.document.version < 5) {
            return Invalid("pickable needs gyo.ui version 5", elementPath + "/pickable", UiFailureCode::UnsupportedVersion);
        }
        if (element.background.hovered && context.document.version < 6) {
            return Invalid("a hovered background needs gyo.ui version 6", elementPath + "/background/hovered",
                           UiFailureCode::UnsupportedVersion);
        }
        if (element.activateOn) {
            if (context.document.version < 6) {
                return Invalid("activate_on needs gyo.ui version 6", elementPath + "/activate_on",
                               UiFailureCode::UnsupportedVersion);
            }
            if (element.type != UiElementType::Button) {
                return Invalid("only button takes activate_on", elementPath + "/activate_on");
            }
        }
        if (auto validation = ValidateElementVersion9(element, context, listBinding, elementPath); !validation) {
            return validation;
        }
        // Only a text's and a button's text breaks to fit its bounds: a slider's label shares its line with the
        // value, a text field holds one line.
        if (element.textStyle.lineBreak && element.type != UiElementType::Text && element.type != UiElementType::Button) {
            return Invalid("only text and button take line_break", elementPath + "/line_break");
        }

        switch (element.type) {
        case UiElementType::Container:
            break;
        case UiElementType::Panel: {
            auto validation = ValidateColorSource(element.color, context, listBinding, elementPath + "/color", false);
            if (!validation) return validation;
            break;
        }
        case UiElementType::Image: {
            auto validation = ValidateTexture(element, context, listBinding, elementPath + "/texture_asset");
            if (!validation) return validation;
            const Math::Rect uv = element.sourceUv;
            if (!Math::IsFinite(uv) ||
                uv.x < 0.0F || uv.y < 0.0F || uv.width <= 0.0F || uv.height <= 0.0F ||
                uv.x + uv.width > 1.0F || uv.y + uv.height > 1.0F) {
                return Invalid("source_uv must be a positive normalized rectangle", elementPath + "/source_uv");
            }
            validation = ValidateColorSource(element.color, context, listBinding, elementPath + "/tint", false);
            if (!validation) return validation;
            break;
        }
        case UiElementType::Text: {
            auto validation = ValidateTextSource(element.text, context, listBinding, elementPath + "/text");
            if (!validation) return validation;
            validation = ValidateTextStyle(element.textStyle, context, listBinding, elementPath);
            if (!validation) return validation;
            break;
        }
        case UiElementType::Button: {
            if (insideListTemplate) {
                return Invalid("interactive elements are forbidden in list templates", elementPath);
            }
            const auto action = context.actions.find(element.action);
            if (action == context.actions.end()) {
                return Invalid("unknown action '" + element.action + "'", elementPath + "/action", UiFailureCode::MissingReference);
            }
            if (action->second->payload != UiActionPayloadType::None) {
                return Invalid("button action payload must be none", elementPath + "/action", UiFailureCode::BindingTypeMismatch);
            }
            auto validation = ValidateTextSource(element.text, context, listBinding, elementPath + "/text");
            if (!validation) return validation;
            validation = ValidateTextStyle(element.textStyle, context, listBinding, elementPath);
            if (!validation) return validation;
            validation = ValidateElementColors(element, {}, context, listBinding, elementPath);
            if (!validation) return validation;
            state.interactive.push_back(element.id);
            break;
        }
        case UiElementType::HorizontalSlider: {
            if (insideListTemplate) {
                return Invalid("interactive elements are forbidden in list templates", elementPath);
            }
            const auto action = context.actions.find(element.action);
            if (action == context.actions.end()) {
                return Invalid("unknown action '" + element.action + "'", elementPath + "/action", UiFailureCode::MissingReference);
            }
            if (action->second->payload != UiActionPayloadType::Number) {
                return Invalid("slider action payload must be number", elementPath + "/action", UiFailureCode::BindingTypeMismatch);
            }
            const auto binding = context.bindings.find(element.binding);
            if (binding == context.bindings.end()) {
                return Invalid("unknown binding '" + element.binding + "'", elementPath + "/binding", UiFailureCode::MissingReference);
            }
            if (binding->second->type != UiBindingType::Number) {
                return Invalid("slider binding must be number", elementPath + "/binding", UiFailureCode::BindingTypeMismatch);
            }
            if (!std::isfinite(element.minimum) || !std::isfinite(element.maximum) ||
                !std::isfinite(element.step) || element.minimum >= element.maximum || element.step <= 0.0) {
                return Invalid("slider requires finite minimum < maximum and step > 0", elementPath);
            }
            auto validation = ValidateTextSource(element.text, context, listBinding, elementPath + "/text");
            if (!validation) return validation;
            validation = ValidateTextStyle(element.textStyle, context, listBinding, elementPath);
            if (!validation) return validation;
            validation = ValidateElementColors(element,
                                             {{"track_color", &element.trackColor},
                                              {"fill_color", &element.fillColor},
                                              {"thumb_color", &element.thumbColor}},
                                             context, listBinding, elementPath);
            if (!validation) return validation;
            state.interactive.push_back(element.id);
            break;
        }
        case UiElementType::TextField: {
            if (context.document.version < 2) {
                return Invalid("text_field needs gyo.ui version 2", elementPath + "/type", UiFailureCode::UnsupportedVersion);
            }
            if (insideListTemplate) {
                return Invalid("interactive elements are forbidden in list templates", elementPath);
            }
            const auto action = context.actions.find(element.action);
            if (action == context.actions.end()) {
                return Invalid("unknown action '" + element.action + "'", elementPath + "/action", UiFailureCode::MissingReference);
            }
            if (action->second->payload != UiActionPayloadType::String) {
                return Invalid("text_field action payload must be string", elementPath + "/action", UiFailureCode::BindingTypeMismatch);
            }
            const auto binding = context.bindings.find(element.binding);
            if (binding == context.bindings.end()) {
                return Invalid("unknown binding '" + element.binding + "'", elementPath + "/binding", UiFailureCode::MissingReference);
            }
            if (binding->second->type != UiBindingType::String) {
                return Invalid("text_field binding must be string", elementPath + "/binding", UiFailureCode::BindingTypeMismatch);
            }
            if (element.maxLength == 0) {
                return Invalid("text_field requires max_length > 0", elementPath + "/max_length");
            }
            if (element.textStyle.overflow) {
                return Invalid("text_field does not take text_overflow", elementPath + "/text_overflow");
            }
            auto validation = ValidateTextStyle(element.textStyle, context, listBinding, elementPath);
            if (!validation) return validation;
            validation = ValidateElementColors(element, {{"placeholder_color", &element.placeholderColor}}, context,
                                             listBinding, elementPath);
            if (!validation) return validation;
            state.interactive.push_back(element.id);
            break;
        }
        case UiElementType::FixedStepList: {
            if (insideListTemplate) {
                return Invalid("nested fixed_step_list is forbidden", elementPath);
            }
            const auto binding = context.bindings.find(element.binding);
            if (binding == context.bindings.end()) {
                return Invalid("unknown binding '" + element.binding + "'", elementPath + "/binding", UiFailureCode::MissingReference);
            }
            if (binding->second->type != UiBindingType::List) {
                return Invalid("fixed_step_list binding must be list", elementPath + "/binding", UiFailureCode::BindingTypeMismatch);
            }
            if (element.maxItems == 0 || element.itemTemplate.empty()) {
                return Invalid("fixed_step_list requires max_items > 0 and a non-empty template", elementPath);
            }
            // Finite in float: JSON numbers beyond the float range (1e39) load as
            // infinity (UiDocumentCodec.cpp, ToFloat) and are rejected here too
            // (master's docs/ui_toolchain.md, JSON v1).
            if (!Math::IsFinite(element.itemStep)) {
                return Invalid("fixed_step_list item_step must be finite", elementPath + "/item_step");
            }
            auto validation = ValidateElements(
                element.itemTemplate,
                context,
                state,
                binding->second,
                true,
                elementPath + "/template");
            if (!validation) return validation;
            break;
        }
        }

        auto childrenValidation = ValidateElements(
            element.children,
            context,
            state,
            listBinding,
            insideListTemplate,
            elementPath + "/children");
        if (!childrenValidation) return childrenValidation;
    }
    return {};
}

} // namespace

UiResult<void> UiDocumentCodec::Validate(const UiDocument& document) {
    if (document.version < kUiSchemaMinimumVersion || document.version > kUiSchemaVersion) {
        return Invalid("unsupported UI schema version " + std::to_string(document.version), "/version",
                       UiFailureCode::UnsupportedVersion);
    }
    if (!Math::IsFinite(document.designCanvas.size) ||
        document.designCanvas.size.x <= 0.0F || document.designCanvas.size.y <= 0.0F) {
        return Invalid("design canvas size must be finite and positive", "/design_canvas/size");
    }
    if (document.designCanvas.scaleMode == UiScaleMode::Expand && document.version < 7) {
        return Invalid("the expand scale mode needs gyo.ui version 7", "/design_canvas/scale_mode",
                       UiFailureCode::UnsupportedVersion);
    }
    if (document.fonts.empty()) {
        return Invalid("at least one font alias is required", "/fonts");
    }
    if (!document.fonts.contains(document.defaultFont)) {
        return Invalid("default_font must name a declared font alias", "/default_font", UiFailureCode::MissingReference);
    }

    ValidationContext context{document, {}, {}, {}, {}};
    for (const auto& [alias, asset] : document.fonts) {
        if (alias.empty() || asset.empty()) {
            return Invalid("font aliases and asset ids cannot be empty", "/fonts");
        }
        context.fonts.emplace(alias);
    }
    for (const auto& [name, color] : document.colors) {
        if (name.empty() || !IsUnitColor(color)) {
            return Invalid("colors must have a name and finite linear channels in [0,1]", "/colors");
        }
        context.colors.emplace(name);
    }

    std::unordered_set<std::string_view> declarationIds;
    for (std::size_t index = 0; index < document.actions.size(); ++index) {
        const UiActionDeclaration& action = document.actions[index];
        if (action.id.empty() || !context.actions.emplace(action.id, &action).second) {
            return Invalid("action ids must be non-empty and unique", "/actions/" + std::to_string(index) + "/id");
        }
        if (action.payload == UiActionPayloadType::String && document.version < 2) {
            return Invalid("the string payload needs gyo.ui version 2", "/actions/" + std::to_string(index) + "/payload",
                           UiFailureCode::UnsupportedVersion);
        }
        declarationIds.emplace(action.id);
    }

    for (std::size_t index = 0; index < document.bindings.size(); ++index) {
        const UiBindingDeclaration& binding = document.bindings[index];
        const std::string path = "/bindings/" + std::to_string(index);
        if (binding.id.empty() || !context.bindings.emplace(binding.id, &binding).second) {
            return Invalid("binding ids must be non-empty and unique", path + "/id");
        }
        if (!declarationIds.emplace(binding.id).second) {
            return Invalid("action and binding ids must be globally unique", path + "/id");
        }
        if (binding.type == UiBindingType::Color && document.version < 8) {
            return Invalid("the color type needs gyo.ui version 8", path + "/type", UiFailureCode::UnsupportedVersion);
        }
        for (const auto& [name, type] : binding.itemFields) {
            if (type == UiScalarType::Color && document.version < 8) {
                return Invalid("the color type needs gyo.ui version 8", path + "/item_fields/" + name,
                               UiFailureCode::UnsupportedVersion);
            }
        }
        if (binding.preview && !MatchesBinding(*binding.preview, binding.type)) {
            return Invalid("preview does not match the declared binding type", path + "/preview", UiFailureCode::BindingTypeMismatch);
        }
        if (const auto* color = binding.preview ? std::get_if<UiColor>(&*binding.preview) : nullptr;
            color != nullptr && !IsUnitColor(*color)) {
            return Invalid("a color preview must have finite linear channels in [0,1]", path + "/preview");
        }
        if (binding.type == UiBindingType::Enum) {
            std::unordered_set<std::string_view> values;
            if (binding.enumValues.empty()) {
                return Invalid("enum values cannot be empty", path + "/values");
            }
            for (const std::string& value : binding.enumValues) {
                if (value.empty() || !values.emplace(value).second) {
                    return Invalid("enum values must be non-empty and unique", path + "/values");
                }
            }
            if (binding.preview && !values.contains(std::get<std::string>(*binding.preview))) {
                return Invalid("enum preview must be one of values", path + "/preview");
            }
        }
        if (binding.type == UiBindingType::List) {
            if (binding.itemFields.empty()) {
                return Invalid("list item_fields cannot be empty", path + "/item_fields");
            }
            if (binding.preview) {
                const UiList& list = std::get<UiList>(*binding.preview);
                for (std::size_t itemIndex = 0; itemIndex < list.items.size(); ++itemIndex) {
                    const UiListItem& item = list.items[itemIndex];
                    if (item.fields.size() != binding.itemFields.size()) {
                        return Invalid("list preview item fields must exactly match item_fields", path + "/preview/" + std::to_string(itemIndex));
                    }
                    for (const auto& [name, type] : binding.itemFields) {
                        const auto field = item.fields.find(name);
                        if (field == item.fields.end() || !MatchesScalar(field->second, type)) {
                            return Invalid("list preview field has the wrong type", path + "/preview/" + std::to_string(itemIndex) + "/" + name, UiFailureCode::BindingTypeMismatch);
                        }
                        if (IsBadColor(field->second)) {
                            return Invalid("a color preview must have finite linear channels in [0,1]",
                                           path + "/preview/" + std::to_string(itemIndex) + "/" + name);
                        }
                    }
                }
            }
        }
    }

    std::unordered_set<std::string_view> canvasIds;
    for (std::size_t index = 0; index < document.canvases.size(); ++index) {
        const UiCanvas& canvas = document.canvases[index];
        const std::string path = "/canvases/" + std::to_string(index);
        if (canvas.id.empty() || !canvasIds.emplace(canvas.id).second) {
            return Invalid("canvas ids must be non-empty and unique", path + "/id");
        }
        if (canvas.hoverMovesFocus && document.version < 6) {
            return Invalid("hover_moves_focus needs gyo.ui version 6", path + "/hover_moves_focus",
                           UiFailureCode::UnsupportedVersion);
        }
        if (!context.colors.contains(canvas.backdropColor)) {
            return Invalid("unknown backdrop color '" + canvas.backdropColor + "'", path + "/backdrop_color", UiFailureCode::MissingReference);
        }
        if (canvas.cancelAction) {
            const auto action = context.actions.find(*canvas.cancelAction);
            if (action == context.actions.end()) {
                return Invalid("unknown cancel action", path + "/cancel_action", UiFailureCode::MissingReference);
            }
            if (action->second->payload != UiActionPayloadType::None) {
                return Invalid("cancel action payload must be none", path + "/cancel_action", UiFailureCode::BindingTypeMismatch);
            }
        }

        CanvasElementState elementState;
        auto elements = ValidateElements(
            canvas.children, context, elementState, nullptr, false, path + "/children");
        if (!elements) return elements;

        // The elements it does not list are passed by the keyboard's navigation (the pointer still focuses them).
        std::unordered_set<std::string_view> focusIds;
        for (const std::string& id : canvas.focusOrder) {
            if (!focusIds.emplace(id).second) {
                return Invalid("focus_order cannot contain duplicates", path + "/focus_order");
            }
            if (std::find(elementState.interactive.begin(), elementState.interactive.end(), id) ==
                elementState.interactive.end()) {
                return Invalid("focus_order names '" + id + "', which is not an interactive element",
                               path + "/focus_order");
            }
        }
        if (canvas.defaultFocus && !focusIds.contains(*canvas.defaultFocus)) {
            return Invalid("default_focus must occur in focus_order", path + "/default_focus");
        }
    }
    if (document.canvases.empty()) {
        return Invalid("at least one canvas is required", "/canvases");
    }
    return {};
}

} // namespace GYO::Engine::Ui
