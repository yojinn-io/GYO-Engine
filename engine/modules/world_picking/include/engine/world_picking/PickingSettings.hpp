#pragma once

// The values picking runs with and their data contract "gyo.picking_settings" (docs/architecture/target/v2/
// picking.zh-Hant.md, section World end). No value is written in the program (Design Invariant PK-5): the engine's file
// (world_picking/data/picking.settings.json, carried in the program) writes every field, an author's file the fields
// it changes. Read once (ParsePickingSettings), then completed (the engine's) or applied over the engine's (an
// author's), as ui's UiAppearance.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/base/Result.hpp"
#include "engine/input/Input.hpp"
#include "engine/picking/StepPicking.hpp"

namespace GYO::Engine::WorldPicking {

// What picking runs with (Bevy's PickingSettings and PointerInputSettings). The author may change it at any time; the
// next frame runs with it.
struct PickingSettings final {
    static constexpr bool kInSummary = false;
    // Off: picking reads its inputs and hits and drops them; no event, the state as it was.
    bool enabled;
    // Off: MapPointerInput writes nothing; the author writes every PointerInput.
    bool defaultInputMapping;
    Picking::GestureSettings gestures;
    // While the mouse drags, this key's press cancels it; none: no key does.
    std::optional<Input::KeyCode> cancelDragKey;
};

// Zero is not a valid code; the numeric values are not a data contract.
enum class PickingSettingsFailureCode : std::uint8_t {
    InvalidJson = 1,
    UnsupportedSchema,
    UnsupportedVersion,
    ValidationFailed,
};

[[nodiscard]] constexpr const char* ToString(const PickingSettingsFailureCode code) noexcept {
    switch (code) {
    case PickingSettingsFailureCode::InvalidJson: return "InvalidJson";
    case PickingSettingsFailureCode::UnsupportedSchema: return "UnsupportedSchema";
    case PickingSettingsFailureCode::UnsupportedVersion: return "UnsupportedVersion";
    case PickingSettingsFailureCode::ValidationFailed: return "ValidationFailed";
    }
    return "Unknown";
}

// Why a file is not a "gyo.picking_settings" file: what, in which file (source) and where in it (a JSON pointer).
struct PickingSettingsFailure final {
    PickingSettingsFailure(const PickingSettingsFailureCode failureCode, std::string failureMessage,
                           std::string failureSource, std::string failureJsonPointer, std::string failureDetail = {})
        : code(failureCode), message(std::move(failureMessage)), source(std::move(failureSource)),
          jsonPointer(std::move(failureJsonPointer)), detail(std::move(failureDetail)) {}

    PickingSettingsFailureCode code;
    std::string message;
    std::string source;
    std::string jsonPointer;
    std::string detail;
};

template <class T>
using PickingSettingsResult = Base::Result<T, PickingSettingsFailure>;

// A "gyo.picking_settings" file read: the fields it writes, not yet over anything.
class PickingSettingsPatch final {
public:
    using Value = std::variant<bool, float, Time::Duration, std::optional<Input::KeyCode>>;

    // The asset or file it was read from (what a failure of CompletePickingSettings names).
    [[nodiscard]] const std::string& Source() const noexcept { return source_; }

private:
    struct Entry final {
        std::size_t field; // its place in the data contract's field list
        Value value;
    };

    friend PickingSettingsResult<PickingSettingsPatch> ParsePickingSettings(std::string_view json,
                                                                            std::string_view source);
    friend PickingSettings ApplyPickingSettings(const PickingSettings& base, const PickingSettingsPatch& patch);
    friend PickingSettingsResult<PickingSettings> CompletePickingSettings(const PickingSettingsPatch& patch);

    std::string source_;
    std::vector<Entry> entries_;
};

// json read as a "gyo.picking_settings" file. A failure names source and the field: not JSON (with the parser's
// detail), another schema or version, a member it does not know, a value of the wrong type or out of its range, a key
// name input does not have.
[[nodiscard]] PickingSettingsResult<PickingSettingsPatch> ParsePickingSettings(std::string_view json,
                                                                               std::string_view source);

// base with the fields patch writes replaced (an author's file over the engine's).
[[nodiscard]] PickingSettings ApplyPickingSettings(const PickingSettings& base, const PickingSettingsPatch& patch);

// patch as whole settings (the engine's file): a failure names the first field it does not write.
[[nodiscard]] PickingSettingsResult<PickingSettings> CompletePickingSettings(const PickingSettingsPatch& patch);

} // namespace GYO::Engine::WorldPicking

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::WorldPicking::PickingSettingsPatch> {
    static constexpr std::string_view value = "picking_settings";
};

namespace GYO::Engine::WorldPicking {

struct PickingSettingsLoaderSettings final {
    [[nodiscard]] friend bool operator==(const PickingSettingsLoaderSettings&,
                                         const PickingSettingsLoaderSettings&) = default;
};

// An author's "gyo.picking_settings" file loaded as an asset: asset type "picking_settings", format json. A failure's
// detail names the asset, its path, the field and the parser's detail. A product that gives PickingOptions::settings
// registers it with AssetLoaderRegistry::Register<PickingSettingsLoader>().
class PickingSettingsLoader final {
public:
    using Output = PickingSettingsPatch;
    using Settings = PickingSettingsLoaderSettings;
    using Code = PickingSettingsFailureCode;

    static constexpr std::string_view kTypeName = "picking_settings";
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{64} * 1024u;

    // Any settings object is accepted and ignored.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    [[nodiscard]] Base::Result<PickingSettingsPatch, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                                     const Settings& settings,
                                                                                     Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<PickingSettingsLoader>);

} // namespace GYO::Engine::WorldPicking
