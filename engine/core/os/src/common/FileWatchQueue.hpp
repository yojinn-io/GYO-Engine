#pragma once

#include "engine/base/Result.hpp"
#include "engine/os/FileWatch.hpp"
#include "engine/os/OSError.hpp"

#include <atomic>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

// Internal to engine/os: what every FileWatch backend shares. The queue a
// backend's thread (or FSEvents' callback) fills and Drain empties, the walk
// of a directory a backend reports when one is renamed in or created, and the
// seam each platform implements.

namespace GYO::Engine::OS::Detail {

class FileWatchQueue final {
public:
    // A path relative to the root, '/'-separated. Holds the lock only to put.
    void Changed(std::string path);
    void Removed(std::string path);
    // Lock-free: the one thing a backend still does when recording fails.
    void Rescan() noexcept { rescan_.store(true, std::memory_order_release); }
    // Once: the first failure stays.
    void Fail(OSError failure);
    [[nodiscard]] FileWatchDrain Take();

private:
    std::mutex mutex_;
    std::map<std::string, FileChangeKind> changes_;
    std::optional<OSError> failure_;
    std::atomic<bool> rescan_{false};
};

// Every regular file under root/relativeDirectory, reported Changed (relative
// to root). Errors while walking are a rescan: the walk could not see all.
void ReportFilesUnder(const std::filesystem::path& root, std::string_view relativeDirectory, FileWatchQueue& queue) noexcept;

// path's form relative to root in '/' form, or nothing when path is not under
// root (both absolute, '/' form, root without a trailing '/').
[[nodiscard]] std::optional<std::string> RelativeTo(std::string_view root, std::string_view path);

// A running watch: stops and joins in its destructor.
class FileWatchRunner {
public:
    FileWatchRunner() = default;
    FileWatchRunner(const FileWatchRunner&) = delete;
    FileWatchRunner& operator=(const FileWatchRunner&) = delete;
    virtual ~FileWatchRunner() = default;
};

// The platform's native backend on root (absolute, resolved, '/' form, a
// directory). Unsupported where there is none.
[[nodiscard]] Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenNativeWatch(
    const std::string& root, std::shared_ptr<FileWatchQueue> queue);
// Whether root lies on a file system whose native notifications do not arrive.
// A file system the platform cannot be asked about is false (native).
[[nodiscard]] bool RootNeedsPolling(const std::string& root) noexcept;
// The polling backend (src/common/PollingFileWatch.cpp).
[[nodiscard]] Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenPollingWatch(
    const std::string& root, std::chrono::milliseconds interval, std::shared_ptr<FileWatchQueue> queue);

} // namespace GYO::Engine::OS::Detail
