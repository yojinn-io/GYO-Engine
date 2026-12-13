#include "engine/ui/UiPointerDefaults.hpp"

#include <array>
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

constexpr std::string_view kSchema = "gyo.ui_pointer";
constexpr std::int64_t kVersion = 1;

// Where a field's value goes in UiPointerDefaults, by its kind.
struct BoolTarget final {
    bool& (*at)(UiPointerDefaults&);
};
struct ActivateOnTarget final {
    UiActivateOn& (*at)(UiPointerDefaults&);
};

// One field of the data contract: its name in the file and where it goes. The one table the reading and the check
// that the engine's file writes every field come from.
struct Field final {
    std::string_view key;
    std::variant<BoolTarget, ActivateOnTarget> target;
};

constexpr auto kFields = std::to_array<Field>({
    {"hover_moves_focus", BoolTarget{[](UiPointerDefaults& d) -> bool& { return d.hoverMovesFocus; }}},
    {"activate_on", ActivateOnTarget{[](UiPointerDefaults& d) -> UiActivateOn& { return d.activateOn; }}},
});

[[nodiscard]] UiFailure Failure(const UiFailureCode code, std::string message, const std::string_view source,
                                std::string pointer, std::string detail = {}) {
    return UiFailure(code, std::move(message), std::string(source), std::move(pointer), std::move(detail));
}

[[nodiscard]] UiFailure Invalid(std::string message, const std::string_view source, std::string pointer) {
    return Failure(UiFailureCode::ValidationFailed, std::move(message), source, std::move(pointer));
}

// The field's place in kFields; none when the contract has no such field.
[[nodiscard]] std::optional<std::size_t> FindField(const std::string_view key) {
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (kFields[index].key == key) return index;
    }
    return std::nullopt;
}

// value read as the field's kind into its place in out.
[[nodiscard]] UiResult<void> ReadInto(const Field& field, const Json::Value value, const std::string_view source,
                                      const std::string& pointer, UiPointerDefaults& out) {
    return std::visit(
        [&](const auto& target) -> UiResult<void> {
            using Target = std::decay_t<decltype(target)>;
            if constexpr (std::is_same_v<Target, BoolTarget>) {
                auto flag = value.AsBool();
                if (!flag) return Base::Err(Invalid("must be true or false", source, pointer));
                target.at(out) = flag.value();
                return {};
            } else {
                auto name = value.AsString();
                if (!name) return Base::Err(Invalid("must be \"press\" or \"release\"", source, pointer));
                const std::optional<UiActivateOn> activateOn = UiActivateOnFromName(name.value());
                if (!activateOn) return Base::Err(Invalid("must be \"press\" or \"release\"", source, pointer));
                target.at(out) = *activateOn;
                return {};
            }
        },
        field.target);
}

// The field's value in from put in its place in out.
void Copy(const Field& field, UiPointerDefaults& from, UiPointerDefaults& out) {
    std::visit([&](const auto& target) { target.at(out) = target.at(from); }, field.target);
}

} // namespace

UiResult<UiPointerDefaultsPatch> ParseUiPointerDefaults(const std::string_view json, const std::string_view source) {
    auto document = Json::Parse(json);
    if (!document) {
        return Base::Err(Failure(UiFailureCode::InvalidJson, document.error().message, source, {}, document.error().detail));
    }
    auto root = document.value().Root().AsObject();
    if (!root) return Base::Err(Invalid("must be an object", source, ""));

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

    UiPointerDefaultsPatch patch;
    patch.source_ = std::string(source);
    for (const Json::Member member : root.value()) {
        if (member.key == "schema" || member.key == "version") continue;
        const std::string pointer = "/" + std::string(member.key);
        const std::optional<std::size_t> index = FindField(member.key);
        if (!index) return Base::Err(Invalid("unknown member", source, pointer));
        auto read = ReadInto(kFields[*index], member.value, source, pointer, patch.values_);
        if (!read) return Base::Err(std::move(read).error());
        patch.written_.push_back(*index);
    }
    return patch;
}

UiPointerDefaults ApplyUiPointerDefaults(const UiPointerDefaults& base, const UiPointerDefaultsPatch& patch) {
    UiPointerDefaults out = base;
    UiPointerDefaults from = patch.values_;
    for (const std::size_t field : patch.written_) Copy(kFields[field], from, out);
    return out;
}

UiResult<UiPointerDefaults> CompleteUiPointerDefaults(const UiPointerDefaultsPatch& patch) {
    std::array<bool, kFields.size()> written{};
    for (const std::size_t field : patch.written_) written[field] = true;
    for (std::size_t index = 0; index < kFields.size(); ++index) {
        if (!written[index]) return Base::Err(Invalid("missing", patch.source_, "/" + std::string(kFields[index].key)));
    }
    return ApplyUiPointerDefaults(UiPointerDefaults{}, patch);
}

Base::Result<UiPointerDefaultsSettings, Asset::LoaderFailure<UiFailureCode>> UiPointerDefaultsLoader::ParseSettings(
    const std::optional<std::string_view>) const {
    return UiPointerDefaultsSettings{};
}

Base::Result<UiPointerDefaultsPatch, Asset::LoaderFailure<UiFailureCode>> UiPointerDefaultsLoader::Load(
    const std::span<const std::byte> bytes, const UiPointerDefaultsSettings&, Asset::LoadContext& context) const {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    auto parsed = ParseUiPointerDefaults(text, context.Id().Text());
    if (!parsed) {
        const UiFailure& failure = parsed.error();
        std::string detail = context.Id().Text() + " (" + context.Path() + ")";
        if (!failure.jsonPointer.empty()) detail += " at " + failure.jsonPointer;
        if (!failure.detail.empty()) detail += ": " + failure.detail;
        return Base::Err(Asset::LoaderFailure<UiFailureCode>::Make(failure.code, failure.message, std::move(detail)));
    }
    return std::move(parsed).value();
}

} // namespace GYO::Engine::Ui
