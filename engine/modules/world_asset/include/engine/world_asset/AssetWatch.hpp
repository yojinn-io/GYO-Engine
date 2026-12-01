#pragma once

#include <cstdint>
#include <optional>

#include "engine/os/FileWatch.hpp"
#include "engine/os/OSError.hpp"

// Watching the content for changed files (render-pipeline declaration section 20, AS-15): which files of alive
// items changed, so the store reloads them. One per Product, on the content root, through the OS layer's FileWatch.
// Changes are taken only at the apply point, so which frame a reload starts in depends on the apply points, not on
// when the OS reported it. Off by default; a build without GYO_FILE_WATCH has no watching at all (Open is
// Unsupported): the Product carries on and AssetWatchDiagnostics says so.
//
// Every World of the Product sees reloaded values, a World that decides the game or rolls back included: a Product
// that has one turns watching on only when it accepts that content it decides with may change mid-game (AS-7).

namespace GYO::Engine::WorldAsset {

struct AssetWatchOptions final {
    bool enabled = false;
    // The OS layer's own options: which backend (Auto by default) and the polling period.
    OS::FileWatchOptions watch;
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
    // The backend watching, or none (not requested, or it could not be opened).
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
