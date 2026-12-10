#pragma once

// An author's "gyo.ui_appearance" file (UiAppearance.hpp) loaded as an asset: asset type "ui_appearance", format json.
// Load checks it as an author's file (the fields it writes; it need not write every one) and keeps its text; world_ui
// reads it over the engine's (ReadUiAppearance with the engine's as base). A failure's detail names the asset, its
// path and the field. No settings. A product that gives UiOptions::appearance registers it with
// AssetLoaderRegistry::Register<UiAppearanceLoader>().

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::Ui {

struct UiAppearanceAsset final {
    std::string json;    // checked
    std::string source;  // the asset id, for the failures read later name it
};

} // namespace GYO::Engine::Ui

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Ui::UiAppearanceAsset> {
    static constexpr std::string_view value = "ui_appearance";
};

namespace GYO::Engine::Ui {

struct UiAppearanceSettings final {
    [[nodiscard]] friend bool operator==(const UiAppearanceSettings&, const UiAppearanceSettings&) = default;
};

class UiAppearanceLoader final {
public:
    using Output = UiAppearanceAsset;
    using Settings = UiAppearanceSettings;
    using Code = UiFailureCode;

    static constexpr std::string_view kTypeName = "ui_appearance";
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{1024} * 1024u;

    // Any settings object is accepted and ignored.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    [[nodiscard]] Base::Result<UiAppearanceAsset, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                                  const Settings& settings,
                                                                                  Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<UiAppearanceLoader>);

} // namespace GYO::Engine::Ui
