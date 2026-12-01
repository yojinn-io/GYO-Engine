#include "FileWatchQueue.hpp"

#include "engine/os/Files.hpp"

#include <algorithm>
#include <cerrno>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

// The polling backend of FileWatch: a thread walks the tree every interval and
// compares each regular file's modification time and size with the last walk
// (Godot's editor file system scans the same way). Its last walk is the watch's
// own state (Design Invariant 8 as Design Invariant 12 extends it). std::filesystem
// is used inside engine/os only (Design Invariant 2).

namespace GYO::Engine::OS::Detail {

namespace {

// A std::filesystem error as the OS reported it: Win32 on Windows (system_category), errno elsewhere.
NativeError NativeOf(const std::error_code& error) noexcept {
#if defined(_WIN32)
    if (error.category() == std::system_category()) return {NativeErrorDomain::Win32, error.value()};
#endif
    return {NativeErrorDomain::Errno, error.value()};
}

struct Seen final {
    std::filesystem::file_time_type modified;
    std::uintmax_t size = 0;

    [[nodiscard]] friend bool operator==(const Seen&, const Seen&) = default;
};

using Walk = std::map<std::string, Seen>;

class PollingRunner final : public FileWatchRunner {
public:
    PollingRunner(std::filesystem::path root, const std::chrono::milliseconds interval, std::shared_ptr<FileWatchQueue> queue,
                  Walk first)
        : root_(std::move(root)), interval_((std::max)(interval, std::chrono::milliseconds{1})), queue_(std::move(queue)),
          last_(std::move(first)) {
        thread_ = std::thread([this] { Run(); });
    }

    ~PollingRunner() override {
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        wake_.notify_all();
        thread_.join();
    }

    // The tree as it is now, or why not: the root gone (NotFound, the end of
    // the watch) or a walk that could not see every entry (IOFailed: this round
    // only, a rescan).
    static Base::Result<Walk, OSError> WalkTree(const std::filesystem::path& root) {
        Walk walk;
        std::error_code error;
        if (!std::filesystem::is_directory(root, error)) {
            if (error) return Base::Err(MakeOSError(OSErrorCode::NotFound, "the watched root is gone", NativeOf(error)));
            return Base::Err(MakeOSError(OSErrorCode::NotFound, "the watched root is gone", {NativeErrorDomain::Errno, ENOENT}));
        }
        std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied, error);
        if (error) return Base::Err(MakeOSError(OSErrorCode::IOFailed, "cannot walk the watched root", NativeOf(error)));
        for (const std::filesystem::recursive_directory_iterator end; it != end; it.increment(error)) {
            if (error) return Base::Err(MakeOSError(OSErrorCode::IOFailed, "cannot walk the watched root", NativeOf(error)));
            std::error_code fileError;
            if (!it->is_regular_file(fileError) || fileError) continue;
            Seen seen;
            seen.modified = it->last_write_time(fileError);
            if (fileError) continue; // removed during the walk: the next walk sees it missing
            seen.size = it->file_size(fileError);
            if (fileError) continue;
            auto relative = Files::PathToUtf8(it->path().lexically_relative(root));
            if (!relative) continue;
            walk.emplace(std::move(*relative), seen);
        }
        return walk;
    }

private:
    void Run() noexcept {
        std::unique_lock lock(mutex_);
        while (!stopping_) {
            wake_.wait_for(lock, interval_, [this] { return stopping_; });
            if (stopping_) break;
            lock.unlock();
            const bool going = Poll();
            lock.lock();
            if (!going) break;
        }
    }

    // False when the watch has stopped (the root went).
    bool Poll() noexcept {
        try {
            auto now = WalkTree(root_);
            if (!now) {
                if (now.error().code == OSErrorCode::NotFound) {
                    queue_->Fail(std::move(now.error()));
                    return false;
                }
                // This round could not see every entry; the next one walks again.
                queue_->Rescan();
                return true;
            }
            for (const auto& [path, seen] : *now) {
                const auto found = last_.find(path);
                if (found == last_.end() || !(found->second == seen)) queue_->Changed(path);
            }
            for (const auto& [path, seen] : last_) {
                if (!now->contains(path)) queue_->Removed(path);
            }
            last_ = std::move(*now);
        } catch (...) {
            queue_->Rescan();
        }
        return true;
    }

    std::filesystem::path root_;
    std::chrono::milliseconds interval_;
    std::shared_ptr<FileWatchQueue> queue_;
    Walk last_;
    std::mutex mutex_;
    std::condition_variable wake_;
    bool stopping_ = false;
    std::thread thread_;
};

} // namespace

Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenPollingWatch(const std::string& root,
                                                                          const std::chrono::milliseconds interval,
                                                                          std::shared_ptr<FileWatchQueue> queue) {
    auto path = Files::PathFromUtf8(root);
    if (!path) return Base::Err(std::move(path.error()));
    // The first walk is the baseline, made before Open returns: a change made
    // after Open is always seen.
    auto first = PollingRunner::WalkTree(*path);
    if (!first) return Base::Err(std::move(first.error()));
    std::unique_ptr<FileWatchRunner> runner =
        std::make_unique<PollingRunner>(std::move(*path), interval, std::move(queue), std::move(*first));
    return runner;
}

} // namespace GYO::Engine::OS::Detail
