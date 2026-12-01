#include "engine/os/FileWatch.hpp"

#include "FileWatchQueue.hpp"
#include "Paths.hpp"
#include "engine/os/Files.hpp"

#include <system_error>
#include <utility>

// The one interface over the native and polling backends (docs/architecture/os.md,
// Design Invariant 12). Built with GYO_FILE_WATCH on; FileWatchUnavailable.cpp
// replaces this file when it is off.

namespace GYO::Engine::OS {

namespace Detail {

void FileWatchQueue::Changed(std::string path) {
    std::lock_guard lock(mutex_);
    if (failure_) return;
    changes_.insert_or_assign(std::move(path), FileChangeKind::Changed);
}

void FileWatchQueue::Removed(std::string path) {
    std::lock_guard lock(mutex_);
    if (failure_) return;
    changes_.insert_or_assign(std::move(path), FileChangeKind::Removed);
}

void FileWatchQueue::Fail(OSError failure) {
    std::lock_guard lock(mutex_);
    if (!failure_) failure_ = std::move(failure);
}

FileWatchDrain FileWatchQueue::Take() {
    FileWatchDrain drain;
    std::map<std::string, FileChangeKind> taken;
    {
        std::lock_guard lock(mutex_);
        taken.swap(changes_);
        drain.failure = failure_;
    }
    drain.rescan = rescan_.exchange(false, std::memory_order_acq_rel);
    drain.changes.reserve(taken.size());
    for (auto& [path, kind] : taken) drain.changes.push_back(FileChange{path, kind});
    return drain;
}

void ReportFilesUnder(const std::filesystem::path& root, const std::string_view relativeDirectory, FileWatchQueue& queue) noexcept {
    try {
        auto directory = Files::PathFromUtf8(relativeDirectory);
        if (!directory) {
            queue.Rescan();
            return;
        }
        const std::filesystem::path start = root / *directory;
        std::error_code error;
        std::filesystem::recursive_directory_iterator it(start, std::filesystem::directory_options::skip_permission_denied, error);
        if (error) {
            // Gone again before the walk: its files were reported removed or never seen.
            if (error != std::errc::no_such_file_or_directory) queue.Rescan();
            return;
        }
        for (const std::filesystem::recursive_directory_iterator end; it != end; it.increment(error)) {
            if (error) {
                queue.Rescan();
                return;
            }
            std::error_code kindError;
            if (!it->is_regular_file(kindError) || kindError) continue;
            auto relative = Files::PathToUtf8(it->path().lexically_relative(root));
            if (!relative) {
                queue.Rescan();
                continue;
            }
            queue.Changed(std::move(*relative));
        }
    } catch (...) {
        queue.Rescan();
    }
}

std::optional<std::string> RelativeTo(const std::string_view root, const std::string_view path) {
    if (path.size() <= root.size() + 1 || path.substr(0, root.size()) != root || path[root.size()] != '/') return std::nullopt;
    return std::string(path.substr(root.size() + 1));
}

} // namespace Detail

struct FileWatch::Impl {
    std::shared_ptr<Detail::FileWatchQueue> queue;
    std::unique_ptr<Detail::FileWatchRunner> runner;
    FileWatchBackend backend = FileWatchBackend::Native;
};

namespace {

// The native backend cannot serve this root (none on the platform, out of
// watches or handles, a stream refused), which Auto answers by polling. A root
// that is missing, not a directory or not readable is the caller's.
bool NativeBackendUnavailable(const OSError& error) noexcept {
    return error.code == OSErrorCode::Unsupported || error.code == OSErrorCode::IOFailed;
}

} // namespace

Base::Result<FileWatch, OSError> FileWatch::Open(const std::string_view utf8Root, const FileWatchOptions options) {
    if (auto checked = Detail::CheckPath(utf8Root); !checked) return Base::Err(std::move(checked.error()));
    auto status = Files::Stat(utf8Root);
    if (!status) return Base::Err(std::move(status.error()));
    if (status->kind != Files::FileKind::Directory) {
        return Base::Err(Detail::RefusedArgument(OSErrorCode::InvalidPath, "the watched root is not a directory", utf8Root.size()));
    }
    // FSEvents reports paths with symbolic links resolved; every backend
    // works from the resolved root so relative paths come out alike.
    auto resolved = Files::ResolvedPath(utf8Root);
    if (!resolved) return Base::Err(std::move(resolved.error()));
    std::string root(Detail::WithoutTrailingSlashes(*resolved));
    if (root.empty()) root = *resolved;

    auto impl = std::make_unique<Impl>();
    impl->queue = std::make_shared<Detail::FileWatchQueue>();
    const auto openPolling = [&]() -> Base::Result<void, OSError> {
        auto runner = Detail::OpenPollingWatch(root, options.pollInterval, impl->queue);
        if (!runner) return Base::Err(std::move(runner.error()));
        impl->runner = std::move(*runner);
        impl->backend = FileWatchBackend::Polling;
        return {};
    };
    const auto openNative = [&]() -> Base::Result<void, OSError> {
        auto runner = Detail::OpenNativeWatch(root, impl->queue);
        if (!runner) return Base::Err(std::move(runner.error()));
        impl->runner = std::move(*runner);
        impl->backend = FileWatchBackend::Native;
        return {};
    };

    Base::Result<void, OSError> opened;
    switch (options.backend) {
    case FileWatchBackend::Polling:
        opened = openPolling();
        break;
    case FileWatchBackend::Native:
        opened = openNative();
        break;
    case FileWatchBackend::Auto:
        if (Detail::RootNeedsPolling(root)) {
            opened = openPolling();
        } else {
            opened = openNative();
            if (!opened && NativeBackendUnavailable(opened.error())) opened = openPolling();
        }
        break;
    }
    if (!opened) return Base::Err(std::move(opened.error()));
    return FileWatch(std::move(impl));
}

FileWatch::FileWatch(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
FileWatch::FileWatch(FileWatch&& other) noexcept = default;
FileWatch& FileWatch::operator=(FileWatch&& other) noexcept = default;
FileWatch::~FileWatch() = default;

FileWatchDrain FileWatch::Drain() {
    if (!impl_) return {};
    return impl_->queue->Take();
}

FileWatchBackend FileWatch::Backend() const noexcept {
    return impl_ ? impl_->backend : FileWatchBackend::Native;
}

} // namespace GYO::Engine::OS
