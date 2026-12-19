#pragma once

// The loaders of the profile's two documents: asset types "animation_profile" and "animation_rules", format json
// (docs/architecture/target/v2/animation.zh-Hant.md section 3). Load reads the document (ParseProfile, ParseRules);
// compiling it with its fragments is the user's, who knows which fragments join which profile. The clip libraries the
// rules name are not declared as references: the one who binds the profile loads them. No settings. A product
// registers them with AssetLoaderRegistry::Register<ProfileLoader>() and Register<RulesLoader>().

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

#include "engine/animation/ProfileDocument.hpp"
#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/LoadContext.hpp"

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Animation::ProfileDocument> {
    static constexpr std::string_view value = "animation_profile";
};

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::Animation::RulesDocument> {
    static constexpr std::string_view value = "animation_rules";
};

namespace GYO::Engine::Animation {

struct ProfileSettings final {
    [[nodiscard]] friend bool operator==(const ProfileSettings&, const ProfileSettings&) = default;
};

class ProfileLoader final {
public:
    using Output = ProfileDocument;
    using Settings = ProfileSettings;
    using Code = ProfileFileCode;

    static constexpr std::string_view kTypeName = Asset::AssetTypeName<ProfileDocument>::value;
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{16} * 1024u * 1024u;

    // Any settings object is accepted and ignored.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    // A failure's detail names the asset, its path and ParseProfile's detail.
    [[nodiscard]] Base::Result<ProfileDocument, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                                const Settings& settings,
                                                                                Asset::LoadContext& context) const;
};

class RulesLoader final {
public:
    using Output = RulesDocument;
    using Settings = ProfileSettings;
    using Code = ProfileFileCode;

    static constexpr std::string_view kTypeName = Asset::AssetTypeName<RulesDocument>::value;
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{16} * 1024u * 1024u;

    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    // A failure's detail names the asset, its path and ParseRules's detail.
    [[nodiscard]] Base::Result<RulesDocument, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                              const Settings& settings,
                                                                              Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<ProfileLoader>);
static_assert(Asset::AssetLoader<RulesLoader>);

} // namespace GYO::Engine::Animation
