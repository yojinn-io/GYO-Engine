#pragma once

#include <cstdint>
#include <functional>
#include <optional>

#include "engine/os/FileWatch.hpp"
#include "engine/os/OSError.hpp"

// Watching the content for changed files (render-pipeline declaration section 20, AS-15): which files of alive
// items changed, so the store reloads them. One source per Product: the author's (AssetWatchOptions::source, Q-B3-5)
// or, by default, the OS layer's FileWatch on the content root. Changes are taken only at the apply point, so which
// frame a reload starts in depends on the apply points, not on when they were reported. Off by default; a build
// without GYO_FILE_WATCH has no OS watch (Open is Unsupported): the Product carries on and AssetWatchDiagnostics says
// so. An author's source works in any build.
//
// Every World of the Product sees reloaded values, a World that decides the game or rolls back included: a Product
// that has one turns watching on only when it accepts that content it decides with may change mid-game (AS-7).

namespace GYO::Engine::WorldAsset {

struct AssetWatchOptions final {
    bool enabled = false;
    // The OS layer's own options: which backend (Auto by default) and the polling period.
    OS::FileWatchOptions watch;
    // The author's source of changes, in place of the OS layer's FileWatch on the content root (an editor's IPC, a
    // content server, a test). Called at the apply point, one call at a time, possibly from different Worlds'
    // threads; it returns what changed since its last call, paths relative to the content root with '/'. A failure
    // in what it returns stops it: it is not called again. Empty: the OS layer's FileWatch.
    std::function<OS::FileWatchDrain()> source;
};

// changes == matched + ignored: each change taken either matched a catalog path (each of its entries reloaded) or
// none. rescans: drains that said changes were lost; rescanReloads: items the store's changed scan found changed,
// reloaded at a later apply point; rescansNotRun: rescans the store had no executor for.
struct AssetWatchCounts final {
    std::uint64_t changes = 0;
    std::uint64_t matched = 0;
    std::uint64_t ignored = 0;
    std::uint64_t rescans = 0;
    std::uint64_t rescanReloads = 0;
    std::uint64_t rescansNotRun = 0;
};

struct AssetWatchStatus final {
    // AssetWatchOptions::enabled.
    bool requested = false;
    // The OS layer's backend watching, or none (not requested, an author's source, or it could not be opened).
    std::optional<OS::FileWatchBackend> backend;
    // Why it could not be opened, or why it stopped later (it is closed then). Requested with no content root: no
    // backend and no failure.
    std::optional<OS::OSError> failure;
};

namespace Detail {
class AssetWatcher;
} // namespace Detail

// world_asset puts one in the Product's buffer beside AssetStoreDiagnostics (tests and tools read it).
class AssetWatchDiagnostics final {
public:
    explicit AssetWatchDiagnostics(const Detail::AssetWatcher& watcher) noexcept : watcher_(&watcher) {}
    [[nodiscard]] AssetWatchCounts Counts() const;
    [[nodiscard]] AssetWatchStatus Status() const;

private:
    const Detail::AssetWatcher* watcher_;
};

} // namespace GYO::Engine::WorldAsset
