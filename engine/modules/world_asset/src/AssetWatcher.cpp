#include "AssetWatcher.hpp"

#include <utility>

namespace GYO::Engine::WorldAsset {

AssetWatchCounts AssetWatchDiagnostics::Counts() const { return watcher_->Counts(); }
AssetWatchStatus AssetWatchDiagnostics::Status() const { return watcher_->Status(); }

namespace Detail {

AssetWatcher::AssetWatcher(const std::span<const Asset::CatalogEntry> entries) {
    for (const Asset::CatalogEntry& entry : entries) byPath_[entry.path].push_back(entry.id);
}

void AssetWatcher::Open(const std::string& contentRoot, const AssetWatchOptions& options) {
    const std::lock_guard apply(applyMutex_);
    if (!options.enabled) return;
    if (options.source) {
        source_ = options.source;
        const std::lock_guard guard(stateMutex_);
        status_.requested = true;
        return;
    }
    std::optional<OS::FileWatch> opened;
    std::optional<OS::OSError> failure;
    if (!contentRoot.empty()) {
        auto result = OS::FileWatch::Open(contentRoot, options.watch);
        if (result) {
            opened.emplace(std::move(*result));
        } else {
            failure = std::move(result.error());
        }
    }
    const std::lock_guard guard(stateMutex_);
    status_.requested = true;
    status_.failure = std::move(failure);
    if (opened) status_.backend = opened->Backend();
    watch_ = std::move(opened);
}

void AssetWatcher::Apply(Asset::AssetStore& store) {
    const std::lock_guard apply(applyMutex_);
    if (source_) {
        ApplyLocked(store, source_());
    } else if (watch_) {
        ApplyLocked(store, watch_->Drain());
    }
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
        ++counts.matched;
        for (const Asset::AssetId& id : found->second) store.Reload(id);
    }
    if (std::optional<std::vector<Asset::AssetId>> found = store.TakeChangedScan()) {
        for (const Asset::AssetId& id : *found) store.Reload(id);
        counts.rescanReloads = found->size();
    }
    if (drain.rescan) {
        ++counts.rescans;
        rescanWanted_ = true;
    }
    if (rescanWanted_) {
        switch (store.StartChangedScan()) {
        case Asset::ChangedScan::Started:
        case Asset::ChangedScan::Closed:
            rescanWanted_ = false;
            break;
        case Asset::ChangedScan::NoExecutor:
            rescanWanted_ = false;
            ++counts.rescansNotRun;
            break;
        case Asset::ChangedScan::Running:
            break; // the one running compares again at a later apply point
        }
    }
    const std::lock_guard guard(stateMutex_);
    counts_.changes += counts.changes;
    counts_.matched += counts.matched;
    counts_.ignored += counts.ignored;
    counts_.rescans += counts.rescans;
    counts_.rescanReloads += counts.rescanReloads;
    counts_.rescansNotRun += counts.rescansNotRun;
    if (drain.failure) {
        // The source has stopped: closed now (not called again), the reason kept.
        if (!status_.failure) status_.failure = std::move(drain.failure);
        status_.backend.reset();
        source_ = nullptr;
        watch_.reset();
    }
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
