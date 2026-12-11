#include "engine/world_picking/PickingSettings.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include "engine/input/KeyCodeName.hpp"
#include "engine/json/Document.hpp"

namespace GYO::Engine::WorldPicking {

namespace {

constexpr std::string_view kSchema = "gyo.picking_settings";
constexpr std::int64_t kVersion = 1;

// Where a field's value goes in PickingSettings, by its kind.
struct BoolTarget final {
    bool& (*at)(PickingSettings&);
};
struct DistanceTarget final { // a number, finite, 0 or more (logical pixels)
    float& (*at)(PickingSettings&);
};
struct IntervalTarget final { // whole milliseconds, 0 or more
    Time::Duration& (*at)(PickingSettings&);
};
struct KeyTarget final { // a key name of input, or null
    std::optional<Input::KeyCode>& (*at)(PickingSettings&);
};

// One field of the data contract: its name in the file and where it goes. The one table the reading and the check
// that the engine's file writes every field come from.
struct Field final {
    std::string_view key;
    std::variant<BoolTarget, DistanceTarget, IntervalTarget, KeyTarget> target;
};

constexpr auto kFields = std::to_array<Field>({
    {"enabled", BoolTarget{[](PickingSettings& s) -> bool& { return s.enabled; }}},
    {"default_input_mapping", BoolTarget{[](PickingSettings& s) -> bool& { return s.defaultInputMapping; }}},
    {"drag_threshold", DistanceTarget{[](PickingSettings& s) -> float& { return s.gestures.dragThreshold; }}},
    {"multi_click_interval",
     IntervalTarget{[](PickingSettings& s) -> Time::Duration& { return s.gestures.multiClickInterval; }}},
    {"cancel_drag_key", KeyTarget{[](PickingSettings& s) -> std::optional<Input::KeyCode>& { return s.cancelDragKey; }}},
});

using Value = PickingSettingsPatch::Value;

[[nodiscard]] PickingSettingsFailure Failure(const PickingSettingsFailureCode code, std::string message,
                                             const std::string_view source, std::string pointer,
                                             std::string detail = {}) {
    return PickingSettingsFailure(code, std::move(message), std::string(source), std::move(pointer), std::move(detail));
}

[[nodiscard]] PickingSettingsFailure Invalid(std::string message, const std::string_view source, std::string pointer) {
    return Failure(PickingSettingsFailureCode::ValidationFailed, std::move(message), source, std::move(pointer));
}

// The field's place in kFields; none when the contract has no such field.
[[nodiscard]] std::optional<std::size_t> FindField(const std::string_view key) {
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (kFields[index].key == key) return index;
    }
    return std::nullopt;
}

// value read as the field's kind.
[[nodiscard]] PickingSettingsResult<Value> ReadValue(const Field& field, const Json::Value value,
                                                     const std::string_view source, const std::string& pointer) {
    return std::visit(
        [&](const auto& target) -> PickingSettingsResult<Value> {
            using Target = std::decay_t<decltype(target)>;
            if constexpr (std::is_same_v<Target, BoolTarget>) {
                auto flag = value.AsBool();
                if (!flag) return Base::Err(Invalid("must be true or false", source, pointer));
                return Value{flag.value()};
            } else if constexpr (std::is_same_v<Target, DistanceTarget>) {
                auto number = value.AsDouble();
                if (!number || !std::isfinite(number.value())) {
                    return Base::Err(Invalid("must be a number", source, pointer));
                }
                if (number.value() < 0.0) return Base::Err(Invalid("must not be negative", source, pointer));
                if (number.value() > std::numeric_limits<float>::max()) {
                    return Base::Err(Invalid("is too large", source, pointer));
                }
                return Value{static_cast<float>(number.value())};
            } else if constexpr (std::is_same_v<Target, IntervalTarget>) {
                auto milliseconds = value.AsInt64();
                if (!milliseconds) return Base::Err(Invalid("must be a whole number of milliseconds", source, pointer));
                if (milliseconds.value() < 0) return Base::Err(Invalid("must not be negative", source, pointer));
                // The most milliseconds Time::Duration holds.
                constexpr auto kMost =
                    std::chrono::duration_cast<std::chrono::milliseconds>(Time::Duration::max()).count();
                if (milliseconds.value() > kMost) return Base::Err(Invalid("is too large", source, pointer));
                return Value{std::chrono::duration_cast<Time::Duration>(
                    std::chrono::milliseconds(milliseconds.value()))};
            } else {
                if (value.GetKind() == Json::Kind::Null) return Value{std::optional<Input::KeyCode>()};
                auto name = value.AsString();
                if (!name) return Base::Err(Invalid("must be a key name or null", source, pointer));
                const std::optional<Input::KeyCode> key = Input::KeyCodeFromName(name.value());
                if (!key) return Base::Err(Invalid("is not a key name of input", source, pointer));
                return Value{key};
            }
        },
        field.target);
}

// value put in its field's place in out.
void Put(const Field& field, const Value& value, PickingSettings& out) {
    std::visit(
        [&](const auto& target) {
            using Target = std::decay_t<decltype(target)>;
            if constexpr (std::is_same_v<Target, BoolTarget>) {
                target.at(out) = std::get<bool>(value);
            } else if constexpr (std::is_same_v<Target, DistanceTarget>) {
                target.at(out) = std::get<float>(value);
            } else if constexpr (std::is_same_v<Target, IntervalTarget>) {
                target.at(out) = std::get<Time::Duration>(value);
            } else {
                target.at(out) = std::get<std::optional<Input::KeyCode>>(value);
            }
        },
        field.target);
}

} // namespace

PickingSettingsResult<PickingSettingsPatch> ParsePickingSettings(const std::string_view json,
                                                                 const std::string_view source) {
    auto document = Json::Parse(json);
    if (!document) {
        return Base::Err(Failure(PickingSettingsFailureCode::InvalidJson, document.error().message, source, {},
                                 document.error().detail));
    }
    auto root = document.value().Root().AsObject();
    if (!root) return Base::Err(Invalid("must be an object", source, ""));

    const std::optional<Json::Value> schema = root.value().Find("schema");
    const auto schemaText = schema ? schema->AsString() : Json::JsonResult<std::string_view>(std::string_view());
    if (!schemaText || schemaText.value() != kSchema) {
        return Base::Err(Failure(PickingSettingsFailureCode::UnsupportedSchema,
                                 "schema must be \"" + std::string(kSchema) + "\"", source, "/schema"));
    }
    const std::optional<Json::Value> version = root.value().Find("version");
    const auto versionNumber = version ? version->AsInt64() : Json::JsonResult<std::int64_t>(std::int64_t{0});
    if (!versionNumber || versionNumber.value() != kVersion) {
        return Base::Err(Failure(PickingSettingsFailureCode::UnsupportedVersion,
                                 "version must be " + std::to_string(kVersion), source, "/version"));
    }

    PickingSettingsPatch patch;
    patch.source_ = std::string(source);
    for (const Json::Member member : root.value()) {
        if (member.key == "schema" || member.key == "version") continue;
        const std::string pointer = "/" + std::string(member.key);
        const std::optional<std::size_t> index = FindField(member.key);
        if (!index) return Base::Err(Invalid("unknown member", source, pointer));
        auto value = ReadValue(kFields[*index], member.value, source, pointer);
        if (!value) return Base::Err(std::move(value).error());
        patch.entries_.push_back({*index, std::move(value).value()});
    }
    return patch;
}

PickingSettings ApplyPickingSettings(const PickingSettings& base, const PickingSettingsPatch& patch) {
    PickingSettings out = base;
    for (const PickingSettingsPatch::Entry& entry : patch.entries_) Put(kFields[entry.field], entry.value, out);
    return out;
}

PickingSettingsResult<PickingSettings> CompletePickingSettings(const PickingSettingsPatch& patch) {
    std::array<bool, kFields.size()> written{};
    for (const PickingSettingsPatch::Entry& entry : patch.entries_) written[entry.field] = true;
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (!written[index]) return Base::Err(Invalid("missing", patch.source_, "/" + std::string(kFields[index].key)));
    }
    return ApplyPickingSettings(PickingSettings{.enabled = false,
                                                .defaultInputMapping = false,
                                                .gestures = {.dragThreshold = 0.0F, .multiClickInterval = {}},
                                                .cancelDragKey = std::nullopt},
                                patch);
}

Base::Result<PickingSettingsLoaderSettings, Asset::LoaderFailure<PickingSettingsFailureCode>>
PickingSettingsLoader::ParseSettings(const std::optional<std::string_view>) const {
    return PickingSettingsLoaderSettings{};
}

Base::Result<PickingSettingsPatch, Asset::LoaderFailure<PickingSettingsFailureCode>> PickingSettingsLoader::Load(
    const std::span<const std::byte> bytes, const PickingSettingsLoaderSettings&, Asset::LoadContext& context) const {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    auto parsed = ParsePickingSettings(text, context.Id().Text());
    if (!parsed) {
        const PickingSettingsFailure& failure = parsed.error();
        std::string detail = context.Id().Text() + " (" + context.Path() + ")";
        if (!failure.jsonPointer.empty()) detail += " at " + failure.jsonPointer;
        if (!failure.detail.empty()) detail += ": " + failure.detail;
        return Base::Err(
            Asset::LoaderFailure<PickingSettingsFailureCode>::Make(failure.code, failure.message, std::move(detail)));
    }
    return std::move(parsed).value();
}

} // namespace GYO::Engine::WorldPicking
