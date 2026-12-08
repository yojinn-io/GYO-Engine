#pragma once

// The loader of a skeleton's mask file: asset type "bone_masks", format json
// (docs/architecture/target/v2/animation.zh-Hant.md section 6). Load reads the file (ParseBoneMasks); building the
// masks against a skeleton is BuildMasks's, by the one who has the skeleton. No settings. A product registers it with
// AssetLoaderRegistry::Register<BoneMasksLoader>().

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

#include "engine/animation_model/BoneMasks.hpp"
#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/AssetTypeName.hpp"
#include "engine/asset/LoadContext.hpp"

template <>
struct GYO::Engine::Asset::AssetTypeName<GYO::Engine::AnimationModel::BoneMasks> {
    static constexpr std::string_view value = "bone_masks";
};

namespace GYO::Engine::AnimationModel {

struct BoneMasksSettings final {
    [[nodiscard]] friend bool operator==(const BoneMasksSettings&, const BoneMasksSettings&) = default;
};

class BoneMasksLoader final {
public:
    using Output = BoneMasks;
    using Settings = BoneMasksSettings;
    using Code = BoneMasksFileCode;

    static constexpr std::string_view kTypeName = Asset::AssetTypeName<BoneMasks>::value;
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{4} * 1024u * 1024u;

    // Any settings object is accepted and ignored.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(
        std::optional<std::string_view> settingsJson) const;

    // A failure's detail names the asset, its path and ParseBoneMasks's detail.
    [[nodiscard]] Base::Result<BoneMasks, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                                          const Settings& settings,
                                                                          Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<BoneMasksLoader>);

} // namespace GYO::Engine::AnimationModel
