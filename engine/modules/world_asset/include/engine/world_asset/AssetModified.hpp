#pragma once

#include "engine/asset/AssetId.hpp"
#include "engine/kernel/Hash.hpp"

// A value replaced by a reload (render-pipeline declaration section 20, Q-B3-3 C; asset.zh-Hant.md section 8): a
// Kernel Message world_asset registers in every World it is built into. Only the apply System writes it, once per
// id per pull, the ids of that pull in id order, the same set AssetView::Modified() lists at that apply point; no
// message for the first view or a new life. It has a lifetime: a reader that falls behind the trimmed records misses
// it (DroppedMessages records that). A reader that must not miss a change compares AssetView::Revision instead.
//
// One type for every asset type: a reader that cares about one type compares the id with its Handle's, or asks
// AssetView::TypeOf(id).

namespace GYO::Engine::WorldAsset {

struct AssetModified final {
    Asset::AssetId id;

    [[nodiscard]] friend bool operator==(const AssetModified&, const AssetModified&) = default;
};

// Into World::Summary: the id's text, as AssetId's own.
inline void HashValue(Kernel::Hasher& hasher, const AssetModified& message) {
    HashValue(hasher, message.id);
}

} // namespace GYO::Engine::WorldAsset
