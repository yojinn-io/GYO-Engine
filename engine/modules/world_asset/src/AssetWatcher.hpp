#pragma once

#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/asset/AssetExecutor.hpp"
#include "engine/asset/AssetId.hpp"
#include "engine/asset/AssetStore.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/os/FileWatch.hpp"
#include "engine/world_asset/AssetWatch.hpp"

// world_asset's own (not a public header): the Product's FileWatch on the content root and what the apply point
// does with it (render-pipeline declaration 20.3, point 3). Only the apply System calls Apply; a rescan's comparison
// runs on the executor and its result waits for the next apply point, so every reload starts at an apply point.

namespace GYO::Engine::WorldAsset::Detail {

class AssetWatcher final {
public:
    AssetWatcher(std::span<const Asset::CatalogEntry> entries, Asset::AssetExecutor* executor);
    ~AssetWatcher();
    AssetWatcher(const AssetWatcher&) = delete;
    AssetWatcher& operator=(const AssetWatcher&) = delete;

    // Opens the watch on the content root as options say; a failure is recorded, not returned.
    void Open(const std::string& contentRoot, const AssetWatchOptions& options);
    // At the apply point, before maintenance: reloads what changed and what the last rescan found, and starts a
    // rescan when the watch lost changes.
    void Apply(Asset::AssetStore& store);
    // The same with a drain already taken (Apply is Drain, then this).
    void ApplyDrain(Asset::AssetStore& store, OS::FileWatchDrain drain);
    // Before the store shuts down: waits for a rescan in progress; none starts later.
    void Stop();

    [[nodiscard]] AssetWatchCounts Counts() const;
    [[nodiscard]] AssetWatchStatus Status() const;

private:
    // What a rescan job shares with the watcher: guarded by its own mutexes so the apply point never waits for a
    // rescan's file reads.
    struct Rescan final {
        std::mutex use; // held while the job reads through the store; Stop takes it
        bool stopped = false;
        std::mutex results;
        bool running = false;
        std::vector<Asset::AssetId> found;
    };

    void ApplyLocked(Asset::AssetStore& store, OS::FileWatchDrain drain);
    void StartRescan(Asset::AssetStore& store);

    Asset::AssetExecutor* executor_;
    std::unordered_map<std::string, std::vector<Asset::AssetId>> byPath_;
    std::optional<OS::FileWatch> watch_;
    std::shared_ptr<Rescan> rescan_;
    // Two Worlds may reach their apply points on two threads: one Apply at a time.
    std::mutex applyMutex_;
    bool rescanWanted_ = false;
    mutable std::mutex stateMutex_;
    AssetWatchCounts counts_;
    AssetWatchStatus status_;
};

} // namespace GYO::Engine::WorldAsset::Detail
