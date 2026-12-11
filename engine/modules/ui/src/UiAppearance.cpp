#include "engine/ui/UiAppearance.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include "engine/json/Document.hpp"

namespace GYO::Engine::Ui {

namespace {

constexpr std::string_view kSchema = "gyo.ui_appearance";
constexpr std::int64_t kVersion = 1;

// What a number may be: a share or an alpha (0 to 1), or a size (0 or more).
enum class Range : std::uint8_t { Unit, NonNegative };

// Where a field's value goes in UiAppearance, by its kind; a number's range with it.
struct FloatTarget final {
    float& (*at)(UiAppearance&);
    Range range;
};
struct RectTarget final {
    Math::Rect& (*at)(UiAppearance&);
    Range range;
};
struct ColorTarget final {
    UiColor& (*at)(UiAppearance&);
};
struct StringTarget final {
    std::string& (*at)(UiAppearance&);
};

// One field of the data contract: where it is in the file and in UiAppearance. The one table the reading, the check
// that the engine's file writes every field and the ranges come from.
struct Field final {
    std::string_view section;
    std::string_view key;
    std::variant<FloatTarget, RectTarget, ColorTarget, StringTarget> target;
};

constexpr auto kFields = std::to_array<Field>({
    {"text_field", "caret_width", FloatTarget{[](UiAppearance& a) -> float& { return a.textField.caretWidth; }, Range::NonNegative}},
    {"text_field", "composition_underline",
     FloatTarget{[](UiAppearance& a) -> float& { return a.textField.compositionUnderline; }, Range::NonNegative}},
    {"text_field", "selection_alpha", FloatTarget{[](UiAppearance& a) -> float& { return a.textField.selectionAlpha; }, Range::Unit}},
    {"text_field", "inset", FloatTarget{[](UiAppearance& a) -> float& { return a.textField.inset; }, Range::Unit}},
    {"text_field", "placeholder_alpha",
     FloatTarget{[](UiAppearance& a) -> float& { return a.textField.placeholderAlpha; }, Range::Unit}},
    {"text", "color", ColorTarget{[](UiAppearance& a) -> UiColor& { return a.text.color; }}},
    {"text", "ellipsis", StringTarget{[](UiAppearance& a) -> std::string& { return a.text.ellipsis; }}},
    {"text", "ellipsis_fallback", StringTarget{[](UiAppearance& a) -> std::string& { return a.text.ellipsisFallback; }}},
    {"image", "tint", ColorTarget{[](UiAppearance& a) -> UiColor& { return a.image.tint; }}},
    {"slider", "label", RectTarget{[](UiAppearance& a) -> Math::Rect& { return a.slider.label; }, Range::Unit}},
    {"slider", "track", RectTarget{[](UiAppearance& a) -> Math::Rect& { return a.slider.track; }, Range::Unit}},
    {"slider", "track_min_height", FloatTarget{[](UiAppearance& a) -> float& { return a.slider.trackMinHeight; }, Range::NonNegative}},
    {"slider", "thumb_width", FloatTarget{[](UiAppearance& a) -> float& { return a.slider.thumbWidth; }, Range::NonNegative}},
    {"slider", "thumb_min_width", FloatTarget{[](UiAppearance& a) -> float& { return a.slider.thumbMinWidth; }, Range::NonNegative}},
    {"slider", "thumb_height", FloatTarget{[](UiAppearance& a) -> float& { return a.slider.thumbHeight; }, Range::NonNegative}},
});

[[nodiscard]] UiFailure Failure(const UiFailureCode code, std::string message, const std::string_view source,
                                std::string pointer, std::string detail = {}) {
    return UiFailure(code, std::move(message), std::string(source), std::move(pointer), std::move(detail));
}

[[nodiscard]] std::string Pointer(const std::string_view section, const std::string_view key) {
    return "/" + std::string(section) + "/" + std::string(key);
}

[[nodiscard]] bool IsSection(const std::string_view key) noexcept {
    return std::any_of(kFields.begin(), kFields.end(), [key](const Field& field) { return field.section == key; });
}

// The field's place in kFields; none when the contract has no such field.
[[nodiscard]] std::optional<std::size_t> FindField(const std::string_view section, const std::string_view key) {
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (kFields[index].section == section && kFields[index].key == key) return index;
    }
    return std::nullopt;
}

// A number in range; a failure at pointer otherwise.
[[nodiscard]] UiResult<float> NumberIn(const Json::Value value, const Range range, const std::string_view source,
                                       const std::string& pointer) {
    auto number = value.AsDouble();
    if (!number || !std::isfinite(number.value())) {
        return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be a number", source, pointer));
    }
    const double read = number.value();
    if (read < 0.0 || (range == Range::Unit && read > 1.0)) {
        return Base::Err(Failure(UiFailureCode::ValidationFailed,
                                 range == Range::Unit ? "must be from 0 to 1" : "must not be negative", source,
                                 pointer));
    }
    return static_cast<float>(read);
}

// value read as the field's kind.
[[nodiscard]] UiResult<UiAppearancePatch::Value> ReadValue(const Field& field, const Json::Value value,
                                                           const std::string_view source, const std::string& pointer) {
    using Value = UiAppearancePatch::Value;
    return std::visit(
        [&](const auto& target) -> UiResult<Value> {
            using Target = std::decay_t<decltype(target)>;
            if constexpr (std::is_same_v<Target, FloatTarget>) {
                auto number = NumberIn(value, target.range, source, pointer);
                if (!number) return Base::Err(std::move(number).error());
                return Value{number.value()};
            } else if constexpr (std::is_same_v<Target, RectTarget>) {
                auto items = value.AsArray();
                if (!items || items.value().Size() != 4) {
                    return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be [x, y, width, height]", source,
                                             pointer));
                }
                std::array<float, 4> parts{};
                std::size_t index = 0;
                for (const Json::Value item : items.value()) {
                    auto part = NumberIn(item, target.range, source, pointer + "/" + std::to_string(index));
                    if (!part) return Base::Err(std::move(part).error());
                    parts[index++] = part.value();
                }
                return Value{Math::Rect{parts[0], parts[1], parts[2], parts[3]}};
            } else if constexpr (std::is_same_v<Target, ColorTarget>) {
                auto text = value.AsString();
                if (!text) return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be a colour string", source, pointer));
                auto color = DecodeSrgbHexColor(text.value(), source, pointer);
                if (!color) return Base::Err(std::move(color).error());
                return Value{color.value()};
            } else {
                auto text = value.AsString();
                if (!text) return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be a string", source, pointer));
                // A line feed or another control character would lay out as a break or nothing.
                const bool control = std::any_of(text.value().begin(), text.value().end(), [](const char c) {
                    const auto byte = static_cast<unsigned char>(c);
                    return byte < 0x20U || byte == 0x7FU;
                });
                if (control) {
                    return Base::Err(Failure(UiFailureCode::ValidationFailed, "must not hold a control character",
                                             source, pointer));
                }
                return Value{std::string(text.value())};
            }
        },
        field.target);
}

// value put in its field's place in out.
void Put(const Field& field, const UiAppearancePatch::Value& value, UiAppearance& out) {
    std::visit(
        [&](const auto& target) {
            using Target = std::decay_t<decltype(target)>;
            if constexpr (std::is_same_v<Target, FloatTarget>) {
                target.at(out) = std::get<float>(value);
            } else if constexpr (std::is_same_v<Target, RectTarget>) {
                target.at(out) = std::get<Math::Rect>(value);
            } else if constexpr (std::is_same_v<Target, ColorTarget>) {
                target.at(out) = std::get<UiColor>(value);
            } else {
                target.at(out) = std::get<std::string>(value);
            }
        },
        field.target);
}

} // namespace

UiResult<UiAppearancePatch> ParseUiAppearance(const std::string_view json, const std::string_view source) {
    auto document = Json::Parse(json);
    if (!document) {
        return Base::Err(Failure(UiFailureCode::InvalidJson, document.error().message, source, {}, document.error().detail));
    }
    auto root = document.value().Root().AsObject();
    if (!root) return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be an object", source, ""));

    const std::optional<Json::Value> schema = root.value().Find("schema");
    const auto schemaText = schema ? schema->AsString() : Json::JsonResult<std::string_view>(std::string_view());
    if (!schemaText || schemaText.value() != kSchema) {
        return Base::Err(Failure(UiFailureCode::UnsupportedSchema, "schema must be \"" + std::string(kSchema) + "\"",
                                 source, "/schema"));
    }
    const std::optional<Json::Value> version = root.value().Find("version");
    const auto versionNumber = version ? version->AsInt64() : Json::JsonResult<std::int64_t>(std::int64_t{0});
    if (!versionNumber || versionNumber.value() != kVersion) {
        return Base::Err(Failure(UiFailureCode::UnsupportedVersion, "version must be " + std::to_string(kVersion),
                                 source, "/version"));
    }

    UiAppearancePatch patch;
    patch.source_ = std::string(source);
    for (const Json::Member member : root.value()) {
        if (member.key == "schema" || member.key == "version") continue;
        const std::string sectionPointer = "/" + std::string(member.key);
        if (!IsSection(member.key)) {
            return Base::Err(Failure(UiFailureCode::ValidationFailed, "unknown member", source, sectionPointer));
        }
        auto section = member.value.AsObject();
        if (!section) return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be an object", source, sectionPointer));
        for (const Json::Member entry : section.value()) {
            const std::string pointer = Pointer(member.key, entry.key);
            const std::optional<std::size_t> index = FindField(member.key, entry.key);
            if (!index) return Base::Err(Failure(UiFailureCode::ValidationFailed, "unknown member", source, pointer));
            auto value = ReadValue(kFields[*index], entry.value, source, pointer);
            if (!value) return Base::Err(std::move(value).error());
            patch.entries_.push_back({*index, std::move(value).value()});
        }
    }
    return patch;
}

UiAppearance ApplyUiAppearance(const UiAppearance& base, const UiAppearancePatch& patch) {
    UiAppearance out = base;
    for (const UiAppearancePatch::Entry& entry : patch.entries_) Put(kFields[entry.field], entry.value, out);
    return out;
}

UiResult<UiAppearance> CompleteUiAppearance(const UiAppearancePatch& patch) {
    std::array<bool, kFields.size()> written{};
    for (const UiAppearancePatch::Entry& entry : patch.entries_) written[entry.field] = true;
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (!written[index]) {
            return Base::Err(Failure(UiFailureCode::ValidationFailed, "missing", patch.source_,
                                     Pointer(kFields[index].section, kFields[index].key)));
        }
    }
    return ApplyUiAppearance(UiAppearance{}, patch);
}

} // namespace GYO::Engine::Ui
