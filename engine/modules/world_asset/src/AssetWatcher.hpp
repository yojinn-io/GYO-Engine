#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/asset/AssetId.hpp"
#include "engine/asset/AssetStore.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/os/FileWatch.hpp"
#include "engine/world_asset/AssetWatch.hpp"

// world_asset's own (not a public header): the Product's source of changes (the author's, or the OS layer's FileWatch
// on the content root) and what the apply point does with it (render-pipeline declaration 20.3, point 3; Q-B3-5).
// Only the apply System calls Apply; a rescan is the store's changed scan (a store job, its result taken at a later
// apply point), so every reload starts at an apply point.

namespace GYO::Engine::WorldAsset::Detail {

class AssetWatcher final {
public:
    explicit AssetWatcher(std::span<const Asset::CatalogEntry> entries);
    AssetWatcher(const AssetWatcher&) = delete;
    AssetWatcher& operator=(const AssetWatcher&) = delete;

    // Takes the author's source, or opens the watch on the content root, as options say; a failure is recorded,
    // not returned.
    void Open(const std::string& contentRoot, const AssetWatchOptions& options);
    // At the apply point, before maintenance: takes a drain from the source, reloads what it names and what the last
    // changed scan found, starts a changed scan when the drain lost changes, and closes the source when it stopped.
    void Apply(Asset::AssetStore& store);

    [[nodiscard]] AssetWatchCounts Counts() const;
    [[nodiscard]] AssetWatchStatus Status() const;

private:
    void ApplyLocked(Asset::AssetStore& store, OS::FileWatchDrain drain);

    std::unordered_map<std::string, std::vector<Asset::AssetId>> byPath_;
    // At most one of the two: the author's source, or the OS layer's watch.
    std::function<OS::FileWatchDrain()> source_;
    std::optional<OS::FileWatch> watch_;
    // Two Worlds may reach their apply points on two threads: one Apply at a time.
    std::mutex applyMutex_;
    // A drain lost changes and the changed scan has not been started yet (one was running).
    bool rescanWanted_ = false;
    mutable std::mutex stateMutex_;
    AssetWatchCounts counts_;
    AssetWatchStatus status_;
};

} // namespace GYO::Engine::WorldAsset::Detail
