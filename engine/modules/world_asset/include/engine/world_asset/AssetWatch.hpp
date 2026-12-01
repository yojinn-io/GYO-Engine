#pragma once

#include <chrono>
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
    OS::FileWatchBackend backend = OS::FileWatchBackend::Auto;
    // The polling backend's period (Auto polls on network shares, 9P, FUSE, virtiofs).
    std::chrono::milliseconds pollInterval{500};
};

// changes == reloads + ignored: each change taken either named catalog entries (each reloaded) or none.
// rescans: drains that said changes were lost; rescanReloads: items a rescan found changed, reloaded at the next
// apply point.
struct AssetWatchCounts final {
    std::uint64_t changes = 0;
    std::uint64_t reloads = 0;
    std::uint64_t ignored = 0;
    std::uint64_t rescans = 0;
    std::uint64_t rescanReloads = 0;
};

struct AssetWatchStatus final {
    // AssetWatchOptions::enabled.
    bool requested = false;
    // The backend watching, or none (not requested, or it could not be opened).
    std::optional<OS::FileWatchBackend> backend;
    // Why it could not be opened, or why it stopped later.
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
