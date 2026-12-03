#include "../../common/FileSystemPolling.hpp"
#include "../../common/FileWatchQueue.hpp"

#include "engine/os/Files.hpp"

#include <cerrno>
#include <cstring>
#include <map>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <poll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/vfs.h>
#include <unistd.h>

// FileWatch's native backend on Linux: inotify. inotify is not recursive, so
// every directory under the root gets its own watch, and a directory created
// or renamed in gets one and is walked once (a file made in it before the
// watch was added is reported too). Files are reported when written and
// closed (IN_CLOSE_WRITE), not on each write, so no one reads half a file.

namespace GYO::Engine::OS::Detail {

namespace {

constexpr std::uint32_t kDirectoryMask = IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM | IN_DELETE | IN_CREATE |
                                         IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR;

OSError FromErrno(const int error, std::string message) {
    OSErrorCode code = OSErrorCode::IOFailed;
    if (error == ENOENT || error == ENOTDIR) code = OSErrorCode::NotFound;
    if (error == EACCES || error == EPERM) code = OSErrorCode::AccessDenied;
    return MakeOSError(code, std::move(message), {NativeErrorDomain::Errno, error});
}

class InotifyRunner final : public FileWatchRunner {
public:
    InotifyRunner(const int inotify, const int stop, std::string root, std::shared_ptr<FileWatchQueue> queue)
        : inotify_(inotify), stop_(stop), root_(std::move(root)), queue_(std::move(queue)) {}

    ~InotifyRunner() override {
        if (thread_.joinable()) {
            const std::uint64_t one = 1;
            [[maybe_unused]] const ssize_t written = ::write(stop_, &one, sizeof one);
            thread_.join();
        }
        ::close(inotify_);
        ::close(stop_);
    }

    // Adds a watch on root/relative and every directory under it. A directory
    // that cannot be watched (out of watches, no access) is an error: the tree
    // would be watched in part. One that went meanwhile is not (its parent's
    // events tell). A walk that could not see every entry is a rescan.
    Base::Result<void, OSError> WatchTree(const std::string& relative) {
        const std::string absolute = relative.empty() ? root_ : root_ + "/" + relative;
        const int descriptor = ::inotify_add_watch(inotify_, absolute.c_str(), kDirectoryMask);
        if (descriptor < 0) {
            const int error = errno;
            if (!relative.empty() && (error == ENOENT || error == ENOTDIR)) return {};
            return Base::Err(FromErrno(error, "cannot watch a directory with inotify"));
        }
        directories_[descriptor] = relative;
        std::error_code walkError;
        std::filesystem::directory_iterator it(absolute, std::filesystem::directory_options::skip_permission_denied, walkError);
        if (walkError) return {};
        for (const std::filesystem::directory_iterator end; it != end; it.increment(walkError)) {
            if (walkError) {
                queue_->Rescan();
                break;
            }
            std::error_code kindError;
            if (!it->is_directory(kindError) || kindError || it->is_symlink(kindError)) continue;
            auto name = Files::PathToUtf8(it->path().filename());
            if (!name) continue;
            if (auto watched = WatchTree(relative.empty() ? *name : relative + "/" + *name); !watched) return watched;
        }
        return {};
    }

    void Start() {
        thread_ = std::thread([this] { Run(); });
    }

private:
    void Run() noexcept {
        try {
            alignas(inotify_event) char buffer[64 * 1024];
            pollfd waits[2] = {{inotify_, POLLIN, 0}, {stop_, POLLIN, 0}};
            for (;;) {
                if (::poll(waits, 2, -1) < 0) {
                    if (errno == EINTR) continue;
                    queue_->Fail(FromErrno(errno, "cannot wait for inotify"));
                    return;
                }
                if (waits[1].revents != 0) return;
                const ssize_t read = ::read(inotify_, buffer, sizeof buffer);
                if (read < 0) {
                    if (errno == EINTR || errno == EAGAIN) continue;
                    queue_->Fail(FromErrno(errno, "cannot read inotify events"));
                    return;
                }
                for (ssize_t at = 0; at < read;) {
                    const auto* event = reinterpret_cast<const inotify_event*>(buffer + at);
                    if (!Handle(*event)) return;
                    at += static_cast<ssize_t>(sizeof(inotify_event) + event->len);
                }
            }
        } catch (...) {
            queue_->Rescan();
        }
    }

    // False when the watch has stopped.
    bool Handle(const inotify_event& event) {
        if ((event.mask & IN_Q_OVERFLOW) != 0) {
            queue_->Rescan();
            return true;
        }
        const auto found = directories_.find(event.wd);
        if (found == directories_.end()) return true;
        const std::string directory = found->second;
        if ((event.mask & IN_IGNORED) != 0) {
            directories_.erase(found);
            if (directory.empty()) {
                queue_->Fail(MakeOSError(OSErrorCode::NotFound, "the watched root is gone", {NativeErrorDomain::Errno, ENOENT}));
                return false;
            }
            return true;
        }
        if ((event.mask & (IN_DELETE_SELF | IN_MOVE_SELF)) != 0) {
            if (directory.empty()) {
                queue_->Fail(MakeOSError(OSErrorCode::NotFound, "the watched root is gone", {NativeErrorDomain::Errno, ENOENT}));
                return false;
            }
            return true;
        }
        if (event.len == 0) return true;
        const std::string name(event.name);
        const std::string path = directory.empty() ? name : directory + "/" + name;
        const bool isDirectory = (event.mask & IN_ISDIR) != 0;
        if (isDirectory) {
            if ((event.mask & (IN_CREATE | IN_MOVED_TO)) != 0) {
                if (auto watched = WatchTree(path); !watched) {
                    // A part of the tree can no longer be watched: the watch stops.
                    queue_->Fail(std::move(watched.error()));
                    return false;
                }
                ReportFilesUnder(std::filesystem::path(root_), path, *queue_);
            }
            // A directory moved away: its files are not reported one by one (a
            // rescan), and its watches go, so none reports under its old path.
            // A deleted one's watches end with IN_IGNORED.
            if ((event.mask & IN_MOVED_FROM) != 0) {
                ForgetTree(path);
                queue_->Rescan();
            }
            return true;
        }
        if ((event.mask & (IN_CLOSE_WRITE | IN_MOVED_TO)) != 0) {
            queue_->Changed(path);
        } else if ((event.mask & (IN_DELETE | IN_MOVED_FROM)) != 0) {
            queue_->Removed(path);
        }
        return true;
    }

    // Removes the watches of relative and every directory under it.
    void ForgetTree(const std::string& relative) {
        for (auto it = directories_.begin(); it != directories_.end();) {
            const std::string& path = it->second;
            if (path == relative || (path.size() > relative.size() && path.compare(0, relative.size(), relative) == 0 &&
                                     path[relative.size()] == '/')) {
                ::inotify_rm_watch(inotify_, it->first);
                it = directories_.erase(it);
            } else {
                ++it;
            }
        }
    }

    int inotify_;
    int stop_;
    std::string root_;
    std::shared_ptr<FileWatchQueue> queue_;
    std::map<int, std::string> directories_;
    std::thread thread_;
};

} // namespace

Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenNativeWatch(const std::string& root,
                                                                         std::shared_ptr<FileWatchQueue> queue) {
    const int inotify = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (inotify < 0) return Base::Err(FromErrno(errno, "cannot create an inotify instance"));
    const int stop = ::eventfd(0, EFD_CLOEXEC);
    if (stop < 0) {
        const int error = errno;
        ::close(inotify);
        return Base::Err(FromErrno(error, "cannot create the watch's stop event"));
    }
    auto runner = std::make_unique<InotifyRunner>(inotify, stop, root, std::move(queue));
    if (auto watched = runner->WatchTree(""); !watched) return Base::Err(std::move(watched.error()));
    runner->Start();
    std::unique_ptr<FileWatchRunner> result = std::move(runner);
    return result;
}

bool RootNeedsPolling(const std::string& root) noexcept {
    struct statfs status {};
    if (::statfs(root.c_str(), &status) != 0) return false;
    return LinuxFileSystemNeedsPolling(static_cast<std::int64_t>(status.f_type));
}

} // namespace GYO::Engine::OS::Detail
