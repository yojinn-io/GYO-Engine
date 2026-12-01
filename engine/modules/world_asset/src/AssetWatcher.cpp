#include "AssetWatcher.hpp"

#include <utility>

namespace GYO::Engine::WorldAsset {

AssetWatchCounts AssetWatchDiagnostics::Counts() const { return watcher_->Counts(); }
AssetWatchStatus AssetWatchDiagnostics::Status() const { return watcher_->Status(); }

namespace Detail {

AssetWatcher::AssetWatcher(const std::span<const Asset::CatalogEntry> entries, Asset::AssetExecutor* executor)
    : executor_(executor), rescan_(std::make_shared<Rescan>()) {
    for (const Asset::CatalogEntry& entry : entries) byPath_[entry.path].push_back(entry.id);
}

AssetWatcher::~AssetWatcher() { Stop(); }

void AssetWatcher::Open(const std::string& contentRoot, const AssetWatchOptions& options) {
    const std::lock_guard guard(stateMutex_);
    status_.requested = options.enabled;
    if (!options.enabled) return;
    auto opened = OS::FileWatch::Open(contentRoot, OS::FileWatchOptions{options.backend, options.pollInterval});
    if (!opened) {
        status_.failure = std::move(opened.error());
        return;
    }
    status_.backend = opened->Backend();
    watch_.emplace(std::move(*opened));
}

void AssetWatcher::Apply(Asset::AssetStore& store) {
    const std::lock_guard apply(applyMutex_);
    if (!watch_) return;
    ApplyLocked(store, watch_->Drain());
}

void AssetWatcher::ApplyDrain(Asset::AssetStore& store, OS::FileWatchDrain drain) {
    const std::lock_guard apply(applyMutex_);
    ApplyLocked(store, std::move(drain));
}

void AssetWatcher::ApplyLocked(Asset::AssetStore& store, OS::FileWatchDrain drain) {
    AssetWatchCounts counts;
    for (const OS::FileChange& change : drain.changes) {
        ++counts.changes;
        const auto found = byPath_.find(change.path);
        if (found == byPath_.end()) {
            ++counts.ignored;
            continue;
        }
        ++counts.reloads;
        for (const Asset::AssetId& id : found->second) store.Reload(id);
    }
    std::vector<Asset::AssetId> found;
    {
        const std::lock_guard guard(rescan_->results);
        found.swap(rescan_->found);
    }
    for (const Asset::AssetId& id : found) store.Reload(id);
    counts.rescanReloads = found.size();
    if (drain.rescan) {
        ++counts.rescans;
        rescanWanted_ = true;
    }
    if (rescanWanted_) StartRescan(store);
    const std::lock_guard guard(stateMutex_);
    counts_.changes += counts.changes;
    counts_.reloads += counts.reloads;
    counts_.ignored += counts.ignored;
    counts_.rescans += counts.rescans;
    counts_.rescanReloads += counts.rescanReloads;
    if (drain.failure && !status_.failure) {
        status_.failure = std::move(drain.failure);
        status_.backend.reset();
    }
}

void AssetWatcher::StartRescan(Asset::AssetStore& store) {
    if (executor_ == nullptr) return;
    {
        const std::lock_guard guard(rescan_->results);
        if (rescan_->running) return; // the one in progress compares again later; the wish stays
        rescan_->running = true;
    }
    rescanWanted_ = false;
    executor_->Submit([rescan = rescan_, store = &store] {
        std::vector<Asset::AssetId> changed;
        {
            const std::lock_guard use(rescan->use);
            if (!rescan->stopped) changed = store->ChangedSinceRead();
        }
        const std::lock_guard guard(rescan->results);
        rescan->found.insert(rescan->found.end(), changed.begin(), changed.end());
        rescan->running = false;
    });
}

void AssetWatcher::Stop() {
    const std::lock_guard apply(applyMutex_);
    {
        const std::lock_guard use(rescan_->use);
        rescan_->stopped = true;
    }
    watch_.reset();
}

AssetWatchCounts AssetWatcher::Counts() const {
    const std::lock_guard guard(stateMutex_);
    return counts_;
}

AssetWatchStatus AssetWatcher::Status() const {
    const std::lock_guard guard(stateMutex_);
    return status_;
}

} // namespace Detail

} // namespace GYO::Engine::WorldAsset
