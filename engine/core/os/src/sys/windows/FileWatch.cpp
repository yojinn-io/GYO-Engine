#include "../../common/FileSystemPolling.hpp"
#include "../../common/FileWatchQueue.hpp"
#include "Wide.hpp"

#include "engine/os/Files.hpp"

#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <windows.h>

// FileWatch's native backend on Windows: ReadDirectoryChangesW on the root with
// the whole subtree, overlapped, on this watch's own thread. A buffer the OS
// could not fill (0 bytes, or ERROR_NOTIFY_ENUM_DIR) means changes were lost:
// a rescan. A directory added or renamed in is walked once; changes to a
// directory itself (its write time) are not reported.

namespace GYO::Engine::OS::Detail {

namespace {

constexpr DWORD kFilter = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE |
                          FILE_NOTIFY_CHANGE_SIZE;
constexpr DWORD kBufferBytes = 64 * 1024;

OSError FromWin32(const DWORD error, std::string message) {
    OSErrorCode code = OSErrorCode::IOFailed;
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) code = OSErrorCode::NotFound;
    if (error == ERROR_ACCESS_DENIED) code = OSErrorCode::AccessDenied;
    return MakeOSError(code, std::move(message), {NativeErrorDomain::Win32, static_cast<std::int64_t>(error)});
}

std::wstring NativeForm(std::wstring path) {
    for (wchar_t& c : path) {
        if (c == L'/') c = L'\\';
    }
    return path;
}

class DirectoryChangesRunner final : public FileWatchRunner {
public:
    DirectoryChangesRunner(HANDLE directory, HANDLE ready, HANDLE stop, std::string root, std::shared_ptr<FileWatchQueue> queue)
        : directory_(directory), ready_(ready), stop_(stop), root_(std::move(root)), queue_(std::move(queue)),
          buffer_(kBufferBytes / sizeof(DWORD)) {}

    ~DirectoryChangesRunner() override {
        ::SetEvent(stop_);
        if (thread_.joinable()) thread_.join();
        ::CloseHandle(directory_);
        ::CloseHandle(ready_);
        ::CloseHandle(stop_);
    }

    // Issues the first read before Open returns, so a change made right after
    // Open is seen.
    Base::Result<void, OSError> Arm() {
        if (!Issue()) return Base::Err(FromWin32(::GetLastError(), "cannot watch the root with ReadDirectoryChangesW"));
        thread_ = std::thread([this] { Run(); });
        return {};
    }

private:
    bool Issue() noexcept {
        overlapped_ = OVERLAPPED{};
        overlapped_.hEvent = ready_;
        return ::ReadDirectoryChangesW(directory_, buffer_.data(), kBufferBytes, TRUE, kFilter, nullptr, &overlapped_,
                                       nullptr) != FALSE;
    }

    void Run() noexcept {
        try {
            const HANDLE waits[2] = {ready_, stop_};
            for (;;) {
                const DWORD woken = ::WaitForMultipleObjects(2, waits, FALSE, INFINITE);
                if (woken != WAIT_OBJECT_0) {
                    ::CancelIoEx(directory_, &overlapped_);
                    DWORD ignored = 0;
                    ::GetOverlappedResult(directory_, &overlapped_, &ignored, TRUE);
                    return;
                }
                DWORD bytes = 0;
                if (!::GetOverlappedResult(directory_, &overlapped_, &bytes, FALSE)) {
                    const DWORD error = ::GetLastError();
                    if (error == ERROR_NOTIFY_ENUM_DIR) {
                        queue_->Rescan();
                    } else {
                        queue_->Fail(FromWin32(error, "the ReadDirectoryChangesW watch stopped"));
                        return;
                    }
                } else if (bytes == 0) {
                    queue_->Rescan();
                } else {
                    Report(bytes);
                }
                if (!Issue()) {
                    queue_->Fail(FromWin32(::GetLastError(), "the ReadDirectoryChangesW watch stopped"));
                    return;
                }
            }
        } catch (...) {
            queue_->Rescan();
        }
    }

    void Report(const DWORD bytes) {
        const auto* base = reinterpret_cast<const unsigned char*>(buffer_.data());
        for (DWORD at = 0; at < bytes;) {
            const auto* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(base + at);
            const std::wstring_view wide(info->FileName, info->FileNameLength / sizeof(wchar_t));
            auto name = WideToUtf8(wide);
            if (!name) {
                queue_->Rescan();
            } else {
                std::string path = std::move(*name);
                for (char& c : path) {
                    if (c == '\\') c = '/';
                }
                Handle(info->Action, std::move(path));
            }
            if (info->NextEntryOffset == 0) break;
            at += info->NextEntryOffset;
        }
    }

    void Handle(const DWORD action, std::string path) {
        const std::filesystem::path root(root_);
        std::error_code error;
        auto relative = Files::PathFromUtf8(path);
        const bool isDirectory = relative && std::filesystem::is_directory(root / *relative, error) && !error;
        switch (action) {
        case FILE_ACTION_ADDED:
        case FILE_ACTION_RENAMED_NEW_NAME:
            if (isDirectory) {
                ReportFilesUnder(root, path, *queue_);
            } else {
                queue_->Changed(std::move(path));
            }
            break;
        case FILE_ACTION_MODIFIED:
            if (!isDirectory) queue_->Changed(std::move(path));
            break;
        case FILE_ACTION_REMOVED:
        case FILE_ACTION_RENAMED_OLD_NAME:
            // What went cannot be asked any more: if it was a directory, its files are not reported one by one, so
            // every removal is also a rescan.
            queue_->Removed(std::move(path));
            queue_->Rescan();
            break;
        default:
            break;
        }
    }

    HANDLE directory_;
    HANDLE ready_;
    HANDLE stop_;
    std::string root_;
    std::shared_ptr<FileWatchQueue> queue_;
    std::vector<DWORD> buffer_;
    OVERLAPPED overlapped_{};
    std::thread thread_;
};

} // namespace

Base::Result<std::unique_ptr<FileWatchRunner>, OSError> OpenNativeWatch(const std::string& root,
                                                                         std::shared_ptr<FileWatchQueue> queue) {
    auto wide = Utf8ToWide(root);
    if (!wide) return Base::Err(std::move(wide.error()));
    const std::wstring native = NativeForm(std::move(*wide));
    const HANDLE directory = ::CreateFileW(native.c_str(), FILE_LIST_DIRECTORY,
                                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (directory == INVALID_HANDLE_VALUE) return Base::Err(FromWin32(::GetLastError(), "cannot open the watched root"));
    const HANDLE ready = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    const HANDLE stop = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (ready == nullptr || stop == nullptr) {
        const DWORD error = ::GetLastError();
        if (ready != nullptr) ::CloseHandle(ready);
        if (stop != nullptr) ::CloseHandle(stop);
        ::CloseHandle(directory);
        return Base::Err(FromWin32(error, "cannot create the watch's events"));
    }
    auto runner = std::make_unique<DirectoryChangesRunner>(directory, ready, stop, root, std::move(queue));
    if (auto armed = runner->Arm(); !armed) return Base::Err(std::move(armed.error()));
    std::unique_ptr<FileWatchRunner> result = std::move(runner);
    return result;
}

bool RootNeedsPolling(const std::string& root) noexcept {
    // A UNC root (//server/share) is a network share whatever GetDriveTypeW says.
    if (root.size() >= 2 && root[0] == '/' && root[1] == '/') return true;
    if (root.size() < 2 || root[1] != ':') return false;
    const wchar_t volume[] = {static_cast<wchar_t>(static_cast<unsigned char>(root[0])), L':', L'\\', L'\0'};
    return WindowsDriveNeedsPolling(static_cast<std::uint32_t>(::GetDriveTypeW(volume)));
}

} // namespace GYO::Engine::OS::Detail
