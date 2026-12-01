#pragma once

#include "engine/base/Result.hpp"
#include "engine/os/OSError.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Watching a directory tree for changed files (docs/architecture/os.md, Design
// Invariant 12; render-pipeline declaration section 20). One interface: a
// native backend (inotify on Linux, FSEvents on macOS, ReadDirectoryChangesW on
// Windows) or a polling one behind it. The backend's own thread only puts what
// it sees into this watch's queue; nothing is called back. The caller takes the
// queue with Drain, when it chooses, and never waits for it.
//
// What each backend reports, as far as one type can promise it: a file's
// change, one entry per path between two drains; a directory that went is a
// rescan (or, polling, a Removed per file it held). When Changed comes differs:
// Linux reports a file once written and closed (IN_CLOSE_WRITE) or renamed in;
// macOS, Windows and polling may report it while a writer is still writing. A
// caller that needs whole files relies on writers replacing files atomically
// (as the content assembler does) or waits for quiet itself.
//
// Built only with GYO_FILE_WATCH on. Without it this header stays and Open is
// Unsupported, so a caller needs no #if (Design Invariant 10).

namespace GYO::Engine::OS {

enum class FileWatchBackend : std::uint8_t {
    // Native, unless the root is on a file system whose native notifications
    // do not arrive (a network share, 9P, FUSE, virtiofs) or the native path
    // cannot be opened (unsupported, out of watches or handles): then polling.
    Auto = 1,
    Native,
    Polling,
};

[[nodiscard]] constexpr const char* ToString(const FileWatchBackend backend) noexcept {
    switch (backend) {
    case FileWatchBackend::Auto:    return "Auto";
    case FileWatchBackend::Native:  return "Native";
    case FileWatchBackend::Polling: return "Polling";
    }
    return "Unknown";
}

struct FileWatchOptions final {
    FileWatchBackend backend = FileWatchBackend::Auto;
    // How often the polling backend walks the tree (at least 1 ms).
    std::chrono::milliseconds pollInterval{500};
};

enum class FileChangeKind : std::uint8_t {
    // Created, written (see above for when), or renamed in.
    Changed = 1,
    // Removed or renamed away.
    Removed,
};

struct FileChange final {
    // Relative to the root, '/'-separated, UTF-8.
    std::string path;
    FileChangeKind kind = FileChangeKind::Changed;

    [[nodiscard]] friend bool operator==(const FileChange&, const FileChange&) = default;
};

struct FileWatchDrain final {
    // Since the last Drain: one entry per path (the last kind), in path order.
    std::vector<FileChange> changes;
    // Changes were lost (the OS's queue or buffer overflowed, or the backend
    // could not record one): compare against what the caller knows.
    bool rescan = false;
    // The watch has stopped (the root went, the OS ended it): every later
    // Drain carries it too and has no changes.
    std::optional<OSError> failure;
};

class FileWatch final {
public:
    // Watches utf8Root and everything under it. A root that does not exist is
    // NotFound and one that is not a directory InvalidPath, whatever the
    // backend. Native that cannot be opened is its error; Auto then polls.
    [[nodiscard]] static Base::Result<FileWatch, OSError> Open(std::string_view utf8Root, FileWatchOptions options = {});

    FileWatch(FileWatch&& other) noexcept;
    FileWatch& operator=(FileWatch&& other) noexcept;
    FileWatch(const FileWatch&) = delete;
    FileWatch& operator=(const FileWatch&) = delete;
    // Stops the OS watch and joins the backend's thread.
    ~FileWatch();

    // Never blocks on the backend. On a moved-from watch: an empty drain.
    [[nodiscard]] FileWatchDrain Drain();
    // Native or Polling, as opened (a moved-from watch watches nothing: it says
    // Native, which means nothing then).
    [[nodiscard]] FileWatchBackend Backend() const noexcept;

    struct Impl;

private:
    explicit FileWatch(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

} // namespace GYO::Engine::OS
