#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "engine/asset/AssetSnapshot.hpp"
#include "engine/asset/AssetStore.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

// world_asset's own access to the two Resources (not a public header): making them, the store and the watcher
// behind the requests, and the version a view was pulled at.

namespace GYO::Engine::WorldAsset::Detail {

class AssetWatcher;

struct AssetAccess final {
    [[nodiscard]] static AssetRequests MakeRequests(Asset::AssetStore& store, AssetWatcher* watcher) {
        return AssetRequests(store, watcher);
    }
    // A view with nothing modified (the first one, or one built again).
    [[nodiscard]] static AssetView MakeView(Asset::AssetSnapshot snapshot) { return AssetView(std::move(snapshot), {}); }
    // A view pulled after previous: the ids whose value a reload replaced in between (same life, a greater
    // revision, and a value already there before: the first value is no replacement), in id order.
    [[nodiscard]] static AssetView MakeView(Asset::AssetSnapshot snapshot, const AssetView& previous) {
        std::vector<Asset::AssetId> modified;
        for (const Asset::AssetRecord& record : snapshot.Records()) {
            const Asset::AssetRecord* before = previous.snapshot_.Find(record.id);
            if (before != nullptr && before->life == record.life && before->revision > 0 &&
                record.revision > before->revision) {
                modified.push_back(record.id);
            }
        }
        std::sort(modified.begin(), modified.end(),
                  [](const Asset::AssetId& left, const Asset::AssetId& right) { return left.Text() < right.Text(); });
        return AssetView(std::move(snapshot), std::move(modified));
    }
    // At an apply point that pulled nothing new: nothing was modified since the previous one.
    static void ClearModified(AssetView& view) { view.modified_.clear(); }
    [[nodiscard]] static Asset::AssetStore& Store(const AssetRequests& requests) { return *requests.store_; }
    [[nodiscard]] static AssetWatcher* Watcher(const AssetRequests& requests) { return requests.watcher_; }
    [[nodiscard]] static std::uint64_t Version(const AssetView& view) { return view.snapshot_.Version(); }
};

} // namespace GYO::Engine::WorldAsset::Detail
