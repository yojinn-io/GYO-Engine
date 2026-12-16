#pragma once

// What a gyo.ui document's pointer fields are when it does not write them (docs/architecture/target/v2/ui.zh-Hant.md,
// section 4.5): whether a canvas moves the focus with the pointer, and when a button acts. Its values come from data
// only: the engine's file (world_ui's data/ui_pointer.defaults.json) writes every field, an author's writes the fields
// it changes, as UiAppearance. The type has no defaults of its own.
//
// The data contract "gyo.ui_pointer", version 1:
//   { "schema": "gyo.ui_pointer", "version": 1, "hover_moves_focus": true | false, "activate_on": "press" | "release" }

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::Ui {

struct UiPointerDefaults final {
    static constexpr bool kInSummary = false;
    // A canvas that does not write hover_moves_focus.
    bool hoverMovesFocus;
    // A button that does not write activate_on.
    UiActivateOn activateOn;
};

// Whether canvas moves its focus with the pointer: what it writes, else the defaults.
[[nodiscard]] inline bool HoverMovesFocus(const UiCanvas& canvas, const UiPointerDefaults& defaults) noexcept {
    return canvas.hoverMovesFocus.value_or(defaults.hoverMovesFocus);
}

// When button acts: what it writes, else the defaults.
[[nodiscard]] inline UiActivateOn ActivateOn(const UiElement& button, const UiPointerDefaults& defaults) noexcept {
    return button.activateOn.value_or(defaults.activateOn);
}

// A "gyo.ui_pointer" file read: the fields it writes, not yet over anything.
class UiPointerDefaultsPatch final {
private:
    friend UiResult<UiPointerDefaultsPatch> ParseUiPointerDefaults(std::string_view json, std::string_view source);
    friend UiPointerDefaults ApplyUiPointerDefaults(const UiPointerDefaults& base, const UiPointerDefaultsPatch& patch);
    friend UiResult<UiPointerDefaults> CompleteUiPointerDefaults(const UiPointerDefaultsPatch& patch);

    std::string source_;
    UiPointerDefaults values_{};  // the fields it writes hold the file's values; the others are not read
    std::vector<std::size_t> written_;  // the fields it writes: their places in the data contract's field list
};

// json read as a "gyo.ui_pointer" file. A failure names source and the field: not JSON, another schema or version, a
// member it does not know, a value of the wrong type or name.
[[nodiscard]] UiResult<UiPointerDefaultsPatch> ParseUiPointerDefaults(std::string_view json, std::string_view source);

// base with the fields patch writes replaced (an author's file over the engine's).
[[nodiscard]] UiPointerDefaults ApplyUiPointerDefaults(const UiPointerDefaults& base, const UiPointerDefaultsPatch& patch);

// patch as whole defaults (the engine's file): a failure names the first field it does not write.
[[nodiscard]] UiResult<UiPointerDefaults> CompleteUiPointerDefaults(const UiPointerDefaultsPatch& patch);

} // namespace GYO::Engine::Ui

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Ui::UiPointerDefaultsPatch> {
    static constexpr std::string_view value = "ui_pointer";
};

namespace GYO::Engine::Ui {

struct UiPointerDefaultsSettings final {
    [[nodiscard]] friend bool operator==(const UiPointerDefaultsSettings&, const UiPointerDefaultsSettings&) = default;
};

// An author's "gyo.ui_pointer" file as an asset: type "ui_pointer", format json; no settings. A product that gives
// world_ui's UiOptions::pointerDefaults registers it with AssetLoaderRegistry::Register<UiPointerDefaultsLoader>().
class UiPointerDefaultsLoader final {
public:
    using Output = UiPointerDefaultsPatch;
    using Settings = UiPointerDefaultsSettings;
    using Code = UiFailureCode;

    static constexpr std::string_view kTypeName = "ui_pointer";
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{64} * 1024u;

    // Any settings object is accepted and ignored.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    [[nodiscard]] Base::Result<UiPointerDefaultsPatch, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                                       const Settings& settings,
                                                                                       Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<UiPointerDefaultsLoader>);

} // namespace GYO::Engine::Ui
