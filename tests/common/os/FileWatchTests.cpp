#include <doctest/doctest.h>

#include "engine/os/FileWatch.hpp"
#include "engine/os/Files.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

#if GYO_TEST_FILE_WATCH
#include "common/FileSystemPolling.hpp"
#include "common/FileWatchQueue.hpp"
#endif

// FileWatch (docs/architecture/os.md Design Invariant 12; render-pipeline
// declaration section 20, judgements O1 and W4). Waiting for an event is a loop
// over Drain until it has come, with no sleep, given up after kWait with a
// "[waited]" failure that names what did not come (so a mutant that stops an
// event fails the case instead of running into CTest's timeout).

namespace OS = GYO::Engine::OS;
namespace fs = std::filesystem;

namespace {

class TempTree final {
public:
    TempTree() {
        std::random_device device;
        std::uniform_int_distribution<unsigned long long> pick;
        // Resolved: macOS's temp directory is /var/... behind a symbolic link.
        base_ = fs::canonical(fs::temp_directory_path()) / ("gyo-file-watch-" + std::to_string(pick(device)));
        fs::create_directories(base_ / "root");
    }
    ~TempTree() {
        std::error_code ignored;
        fs::remove_all(base_, ignored);
    }
    [[nodiscard]] fs::path Root() const { return base_ / "root"; }
    [[nodiscard]] fs::path Outside() const { return base_; }
    [[nodiscard]] std::string RootText() const { return Root().generic_string(); }

private:
    fs::path base_;
};

void Write(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

// Drains until predicate holds over everything drained so far (last kind per path).
struct Seen final {
    std::map<std::string, OS::FileChangeKind> changes;
    bool rescan = false;
    std::optional<OS::OSError> failure;
};

constexpr auto kWait = std::chrono::seconds{20};

template <class Predicate>
Seen DrainUntil(OS::FileWatch& watch, Predicate predicate, const std::string& what) {
    Seen seen;
    const auto until = std::chrono::steady_clock::now() + kWait;
    for (;;) {
        OS::FileWatchDrain drain = watch.Drain();
        for (const OS::FileChange& change : drain.changes) seen.changes[change.path] = change.kind;
        seen.rescan = seen.rescan || drain.rescan;
        if (drain.failure) seen.failure = drain.failure;
        if (predicate(seen)) return seen;
        if (std::chrono::steady_clock::now() > until) {
            FAIL("[waited] " << what);
        }
        std::this_thread::yield();
    }
}

auto Has(const std::string& path, const OS::FileChangeKind kind) {
    return [path, kind](const Seen& seen) {
        const auto found = seen.changes.find(path);
        return found != seen.changes.end() && found->second == kind;
    };
}

std::string Says(const std::string& path, const OS::FileChangeKind kind) {
    return path + (kind == OS::FileChangeKind::Changed ? " Changed" : " Removed");
}

} // namespace

#if GYO_TEST_FILE_WATCH

TEST_CASE("file_watch: the queue keeps one entry per path, the last kind, in path order") {
    OS::Detail::FileWatchQueue queue;
    queue.Changed("b.txt");
    queue.Changed("a.txt");
    queue.Changed("b.txt");
    queue.Removed("a.txt");
    queue.Changed("b.txt");
    const OS::FileWatchDrain drain = queue.Take();
    REQUIRE(drain.changes.size() == 2);
    CHECK(drain.changes[0] == OS::FileChange{"a.txt", OS::FileChangeKind::Removed});
    CHECK(drain.changes[1] == OS::FileChange{"b.txt", OS::FileChangeKind::Changed});
    CHECK_FALSE(drain.rescan);
    CHECK(queue.Take().changes.empty());
    queue.Rescan();
    CHECK(queue.Take().rescan);
    CHECK_FALSE(queue.Take().rescan);
}

TEST_CASE("file_watch: a failure stays on every later drain and stops changes") {
    OS::Detail::FileWatchQueue queue;
    queue.Fail(OS::MakeOSError(OS::OSErrorCode::NotFound, "gone", {OS::NativeErrorDomain::Errno, 2}));
    queue.Changed("a.txt");
    const OS::FileWatchDrain first = queue.Take();
    REQUIRE(first.failure);
    CHECK(first.failure->code == OS::OSErrorCode::NotFound);
    CHECK(first.changes.empty());
    CHECK(queue.Take().failure);
}

TEST_CASE("file_watch: which file systems Auto polls on") {
    using namespace OS::Detail;
    for (const std::int64_t polled : {0x6969LL, 0x517BLL, 0xFF534D42LL, 0xFE534D42LL, 0x01021997LL, 0x65735546LL}) {
        CHECK(LinuxFileSystemNeedsPolling(polled));
    }
    // ext4, btrfs, xfs, tmpfs, overlayfs.
    for (const std::int64_t native : {0xEF53LL, 0x9123683ELL, 0x58465342LL, 0x01021994LL, 0x794C7630LL}) {
        CHECK_FALSE(LinuxFileSystemNeedsPolling(native));
    }
    CHECK(LinuxFileSystemNeedsPolling(static_cast<std::int64_t>(static_cast<std::int32_t>(0xFF534D42))));
    CHECK(MacFileSystemNeedsPolling(false, "smbfs"));
    CHECK(MacFileSystemNeedsPolling(true, "macfuse"));
    CHECK_FALSE(MacFileSystemNeedsPolling(true, "apfs"));
    CHECK(WindowsDriveNeedsPolling(4));
    CHECK_FALSE(WindowsDriveNeedsPolling(3));
}

TEST_CASE("file_watch: a root that is missing or not a directory is refused, whatever the backend") {
    TempTree tree;
    for (const OS::FileWatchBackend backend : {OS::FileWatchBackend::Auto, OS::FileWatchBackend::Native,
                                               OS::FileWatchBackend::Polling}) {
        CAPTURE(OS::ToString(backend));
        auto missing = OS::FileWatch::Open((tree.Root() / "missing").generic_string(), {backend});
        REQUIRE_FALSE(missing);
        CHECK(missing.error().code == OS::OSErrorCode::NotFound);
        Write(tree.Root() / "file.txt", "x");
        auto file = OS::FileWatch::Open((tree.Root() / "file.txt").generic_string(), {backend});
        REQUIRE_FALSE(file);
        CHECK(file.error().code == OS::OSErrorCode::InvalidPath);
    }
}

TEST_CASE("file_watch: Auto on a local directory is native, and Drain does not wait") {
    TempTree tree;
    auto watch = OS::FileWatch::Open(tree.RootText());
    REQUIRE(watch);
    CHECK(watch->Backend() == OS::FileWatchBackend::Native);
    const OS::FileWatchDrain drain = watch->Drain();
    CHECK(drain.changes.empty());
    CHECK_FALSE(drain.failure);
}

TEST_CASE("file_watch: both backends report a write, an atomic replace, a removal and a file in a new directory") {
    for (const OS::FileWatchBackend backend : {OS::FileWatchBackend::Native, OS::FileWatchBackend::Polling}) {
        CAPTURE(OS::ToString(backend));
        TempTree tree;
        Write(tree.Root() / "kept.txt", "old");
        Write(tree.Root() / "gone.txt", "x");
        Write(tree.Root() / "old" / "inner.txt", "there before Open");
        auto watch = OS::FileWatch::Open(tree.RootText(), {backend, std::chrono::milliseconds{10}});
        REQUIRE(watch);
        CHECK(watch->Backend() == backend);

        // A directory that was there before Open is watched too.
        Write(tree.Root() / "old" / "inner.txt", "written after Open");
        DrainUntil(*watch, Has("old/inner.txt", OS::FileChangeKind::Changed), Says("old/inner.txt", OS::FileChangeKind::Changed));

        Write(tree.Root() / "written.txt", "hello");
        DrainUntil(*watch, Has("written.txt", OS::FileChangeKind::Changed), Says("written.txt", OS::FileChangeKind::Changed));

        Write(tree.Root() / ".kept.txt.tmp", "new, longer");
        REQUIRE(OS::Files::RenameReplacing((tree.Root() / ".kept.txt.tmp").generic_string(),
                                           (tree.Root() / "kept.txt").generic_string()));
        DrainUntil(*watch, Has("kept.txt", OS::FileChangeKind::Changed), Says("kept.txt", OS::FileChangeKind::Changed));

        fs::remove(tree.Root() / "gone.txt");
        DrainUntil(*watch, Has("gone.txt", OS::FileChangeKind::Removed), Says("gone.txt", OS::FileChangeKind::Removed));

        // Written right after the directory is made: inotify's watch on the new
        // directory may come after the file, so the new directory is walked once.
        Write(tree.Root() / "sub" / "deeper" / "made.txt", "y");
        DrainUntil(*watch, Has("sub/deeper/made.txt", OS::FileChangeKind::Changed), Says("sub/deeper/made.txt", OS::FileChangeKind::Changed));
    }
}

TEST_CASE("file_watch: a directory renamed in reports the files inside it") {
    for (const OS::FileWatchBackend backend : {OS::FileWatchBackend::Native, OS::FileWatchBackend::Polling}) {
        CAPTURE(OS::ToString(backend));
        TempTree tree;
        Write(tree.Outside() / "moving" / "a.txt", "a");
        Write(tree.Outside() / "moving" / "inner" / "b.txt", "b");
        auto watch = OS::FileWatch::Open(tree.RootText(), {backend, std::chrono::milliseconds{10}});
        REQUIRE(watch);
        fs::rename(tree.Outside() / "moving", tree.Root() / "moved");
        DrainUntil(*watch, [](const Seen& seen) {
            return Has("moved/a.txt", OS::FileChangeKind::Changed)(seen) &&
                   Has("moved/inner/b.txt", OS::FileChangeKind::Changed)(seen);
        }, "moved/a.txt and moved/inner/b.txt Changed");
    }
}

TEST_CASE("file_watch: a directory moved out of the root is a rescan, or its files Removed") {
    for (const OS::FileWatchBackend backend : {OS::FileWatchBackend::Native, OS::FileWatchBackend::Polling}) {
        CAPTURE(OS::ToString(backend));
        TempTree tree;
        Write(tree.Root() / "leaving" / "x.txt", "x");
        auto watch = OS::FileWatch::Open(tree.RootText(), {backend, std::chrono::milliseconds{10}});
        REQUIRE(watch);
        fs::rename(tree.Root() / "leaving", tree.Outside() / "left");
        DrainUntil(*watch, [](const Seen& seen) {
            return seen.rescan || Has("leaving/x.txt", OS::FileChangeKind::Removed)(seen);
        }, "a rescan or leaving/x.txt Removed");
        // Nothing comes later under the old path for changes made where it went.
        Write(tree.Outside() / "left" / "x.txt", "changed outside");
        Write(tree.Root() / "marker.txt", "m");
        const Seen after = DrainUntil(*watch, Has("marker.txt", OS::FileChangeKind::Changed), Says("marker.txt", OS::FileChangeKind::Changed));
        CHECK_FALSE(after.changes.contains("leaving/x.txt"));
    }
}

TEST_CASE("file_watch: polling sees a change of time alone and of size alone") {
    TempTree tree;
    const fs::path file = tree.Root() / "a.txt";
    Write(file, "1234");
    auto watch = OS::FileWatch::Open(tree.RootText(), {OS::FileWatchBackend::Polling, std::chrono::milliseconds{10}});
    REQUIRE(watch);
    const fs::file_time_type original = fs::last_write_time(file);
    fs::last_write_time(file, original + std::chrono::seconds{5});
    DrainUntil(*watch, Has("a.txt", OS::FileChangeKind::Changed), Says("a.txt", OS::FileChangeKind::Changed));

    const fs::file_time_type kept = fs::last_write_time(file);
    Write(file, "123456789");
    fs::last_write_time(file, kept);
    DrainUntil(*watch, Has("a.txt", OS::FileChangeKind::Changed), Says("a.txt", OS::FileChangeKind::Changed));
}

TEST_CASE("file_watch: a root removed while watched ends the watch with NotFound") {
    std::vector<OS::FileWatchBackend> backends{OS::FileWatchBackend::Polling};
#if !defined(_WIN32)
    // Windows keeps a directory with an open handle as delete-pending; its
    // native watch is not part of this case.
    backends.push_back(OS::FileWatchBackend::Native);
#endif
    for (const OS::FileWatchBackend backend : backends) {
        CAPTURE(OS::ToString(backend));
        TempTree tree;
        auto watch = OS::FileWatch::Open(tree.RootText(), {backend, std::chrono::milliseconds{10}});
        REQUIRE(watch);
        fs::remove_all(tree.Root());
        const Seen seen = DrainUntil(*watch, [](const Seen& s) { return s.failure.has_value(); }, "the watch's failure");
        CHECK(seen.failure->code == OS::OSErrorCode::NotFound);
        const OS::FileWatchDrain later = watch->Drain();
        CHECK(later.failure);
        CHECK(later.changes.empty());
    }
}

#if defined(__linux__)
namespace {
std::set<std::string> ThreadIds() {
    std::set<std::string> ids;
    for (const fs::directory_entry& task : fs::directory_iterator("/proc/self/task")) ids.insert(task.path().filename().string());
    return ids;
}

// The threads of the process now that were not among before. A thread of before
// that ends meanwhile changes nothing here.
std::size_t ThreadsSince(const std::set<std::string>& before) {
    const std::set<std::string> now = ThreadIds();
    return static_cast<std::size_t>(std::count_if(now.begin(), now.end(), [&](const std::string& id) { return !before.contains(id); }));
}
} // namespace

TEST_CASE("file_watch: closing a watch ends its thread") {
    for (const OS::FileWatchBackend backend : {OS::FileWatchBackend::Native, OS::FileWatchBackend::Polling}) {
        CAPTURE(OS::ToString(backend));
        TempTree tree;
        // pthread_join returns when the thread has ended; the kernel lists its task a moment longer. So a thread
        // joined just before (an earlier case's watch) may be among before and leave later.
        const std::set<std::string> before = ThreadIds();
        {
            auto watch = OS::FileWatch::Open(tree.RootText(), {backend, std::chrono::milliseconds{10}});
            REQUIRE(watch);
            CHECK(ThreadsSince(before) == 1);
        }
        // The watch's own thread too: listed a moment after its join.
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{5};
        while (ThreadsSince(before) != 0 && std::chrono::steady_clock::now() < until) std::this_thread::yield();
        CHECK(ThreadsSince(before) == 0);
    }
}
#endif


#else // GYO_TEST_FILE_WATCH

TEST_CASE("file_watch: without GYO_FILE_WATCH, Open is Unsupported") {
    TempTree tree;
    for (const OS::FileWatchBackend backend : {OS::FileWatchBackend::Auto, OS::FileWatchBackend::Native,
                                               OS::FileWatchBackend::Polling}) {
        auto watch = OS::FileWatch::Open(tree.RootText(), {backend});
        REQUIRE_FALSE(watch);
        CHECK(watch.error().code == OS::OSErrorCode::Unsupported);
    }
}

#endif
