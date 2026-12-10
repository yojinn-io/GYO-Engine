#include "engine/ui/UiAppearance.hpp"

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

using FloatField = float& (*)(UiAppearance&);
using ColorField = UiColor& (*)(UiAppearance&);
using StringField = std::string& (*)(UiAppearance&);
using RectField = Math::Rect& (*)(UiAppearance&);

// One field of the data contract: where it is in the file and in UiAppearance. The one table the reading, the check
// that the engine's file writes every field and the ranges come from.
struct Field final {
    std::string_view section;
    std::string_view key;
    std::variant<FloatField, ColorField, StringField, RectField> target;
    Range range = Range::NonNegative;
};

const std::array<Field, 15> kFields{{
    {"text_field", "caret_width", +[](UiAppearance& a) -> float& { return a.textField.caretWidth; }},
    {"text_field", "composition_underline", +[](UiAppearance& a) -> float& { return a.textField.compositionUnderline; }},
    {"text_field", "selection_alpha", +[](UiAppearance& a) -> float& { return a.textField.selectionAlpha; }, Range::Unit},
    {"text_field", "inset", +[](UiAppearance& a) -> float& { return a.textField.inset; }, Range::Unit},
    {"text_field", "placeholder_alpha", +[](UiAppearance& a) -> float& { return a.textField.placeholderAlpha; },
     Range::Unit},
    {"text", "color", +[](UiAppearance& a) -> UiColor& { return a.text.color; }},
    {"text", "ellipsis", +[](UiAppearance& a) -> std::string& { return a.text.ellipsis; }},
    {"text", "ellipsis_fallback", +[](UiAppearance& a) -> std::string& { return a.text.ellipsisFallback; }},
    {"image", "tint", +[](UiAppearance& a) -> UiColor& { return a.image.tint; }},
    {"slider", "label", +[](UiAppearance& a) -> Math::Rect& { return a.slider.label; }, Range::Unit},
    {"slider", "track", +[](UiAppearance& a) -> Math::Rect& { return a.slider.track; }, Range::Unit},
    {"slider", "track_min_height", +[](UiAppearance& a) -> float& { return a.slider.trackMinHeight; }},
    {"slider", "thumb_width", +[](UiAppearance& a) -> float& { return a.slider.thumbWidth; }},
    {"slider", "thumb_min_width", +[](UiAppearance& a) -> float& { return a.slider.thumbMinWidth; }},
    {"slider", "thumb_height", +[](UiAppearance& a) -> float& { return a.slider.thumbHeight; }},
}};

[[nodiscard]] UiFailure Failure(const UiFailureCode code, std::string message, const std::string_view source,
                                std::string pointer) {
    return UiFailure(code, std::move(message), std::string(source), std::move(pointer));
}

[[nodiscard]] std::string Pointer(const std::string_view section, const std::string_view key) {
    return "/" + std::string(section) + "/" + std::string(key);
}

[[nodiscard]] bool IsSection(const std::string_view key) noexcept {
    for (const Field& field : kFields) {
        if (field.section == key) return true;
    }
    return false;
}

[[nodiscard]] const Field* FindField(const std::string_view section, const std::string_view key, std::size_t& index) {
    for (index = 0; index < kFields.size(); ++index) {
        if (kFields[index].section == section && kFields[index].key == key) return &kFields[index];
    }
    return nullptr;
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

// value read into field's place in out.
[[nodiscard]] UiResult<void> ReadField(const Field& field, const Json::Value value, const std::string_view source,
                                       const std::string& pointer, UiAppearance& out) {
    return std::visit(
        [&](const auto target) -> UiResult<void> {
            using Target = std::remove_const_t<decltype(target)>;
            if constexpr (std::is_same_v<Target, FloatField>) {
                auto number = NumberIn(value, field.range, source, pointer);
                if (!number) return Base::Err(std::move(number).error());
                target(out) = number.value();
            } else if constexpr (std::is_same_v<Target, ColorField>) {
                auto text = value.AsString();
                if (!text) return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be a colour string", source, pointer));
                auto color = DecodeSrgbHexColor(text.value(), source, pointer);
                if (!color) return Base::Err(std::move(color).error());
                target(out) = color.value();
            } else if constexpr (std::is_same_v<Target, StringField>) {
                auto text = value.AsString();
                if (!text) return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be a string", source, pointer));
                target(out) = std::string(text.value());
            } else {
                auto items = value.AsArray();
                if (!items || items.value().Size() != 4) {
                    return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be [x, y, width, height]", source,
                                             pointer));
                }
                std::array<float, 4> parts{};
                std::size_t index = 0;
                for (const Json::Value item : items.value()) {
                    auto part = NumberIn(item, field.range, source, pointer + "/" + std::to_string(index));
                    if (!part) return Base::Err(std::move(part).error());
                    parts[index++] = part.value();
                }
                target(out) = Math::Rect{parts[0], parts[1], parts[2], parts[3]};
            }
            return {};
        },
        field.target);
}

} // namespace

UiResult<UiAppearance> ReadUiAppearance(const std::string_view json, const std::string_view source,
                                        const UiAppearance* const base) {
    auto document = Json::Parse(json);
    if (!document) {
        return Base::Err(Failure(UiFailureCode::InvalidJson, "not JSON", source, {}));
    }
    auto root = document.value().Root().AsObject();
    if (!root) return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be an object", source, ""));

    const std::optional<Json::Value> schema = root.value().Find("schema");
    const auto schemaText = schema ? schema->AsString() : Json::JsonResult<std::string_view>(std::string_view());
    if (!schemaText || schemaText.value() != kSchema) {
        return Base::Err(Failure(UiFailureCode::UnsupportedSchema, "schema must be \"gyo.ui_appearance\"", source,
                                 "/schema"));
    }
    const std::optional<Json::Value> version = root.value().Find("version");
    const auto versionNumber = version ? version->AsInt64() : Json::JsonResult<std::int64_t>(std::int64_t{0});
    if (!versionNumber || versionNumber.value() != kVersion) {
        return Base::Err(Failure(UiFailureCode::UnsupportedVersion, "version must be 1", source, "/version"));
    }

    UiAppearance out = base != nullptr ? *base : UiAppearance{};
    std::array<bool, kFields.size()> written{};
    for (const Json::Member member : root.value()) {
        if (member.key == "schema" || member.key == "version") continue;
        if (!IsSection(member.key)) {
            return Base::Err(Failure(UiFailureCode::ValidationFailed, "unknown member", source,
                                     "/" + std::string(member.key)));
        }
        auto section = member.value.AsObject();
        if (!section) {
            return Base::Err(Failure(UiFailureCode::ValidationFailed, "must be an object", source,
                                     "/" + std::string(member.key)));
        }
        for (const Json::Member entry : section.value()) {
            const std::string pointer = Pointer(member.key, entry.key);
            std::size_t index = 0;
            const Field* field = FindField(member.key, entry.key, index);
            if (field == nullptr) return Base::Err(Failure(UiFailureCode::ValidationFailed, "unknown member", source, pointer));
            if (auto read = ReadField(*field, entry.value, source, pointer, out); !read) return Base::Err(std::move(read).error());
            written[index] = true;
        }
    }
    if (base == nullptr) {
        for (std::size_t index = 0; index < kFields.size(); ++index) {
            if (!written[index]) {
                return Base::Err(Failure(UiFailureCode::ValidationFailed, "missing", source,
                                         Pointer(kFields[index].section, kFields[index].key)));
            }
        }
    }
    return out;
}

} // namespace GYO::Engine::Ui
