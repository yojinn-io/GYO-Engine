// Process facts on Windows.
#include "engine/os/Process.hpp"

#include "engine/os/Files.hpp"

#include "../../common/Calendar.hpp"
#include "../../common/Paths.hpp"
#include "Wide.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// After windows.h: psapi.h needs its types. GetProcessMemoryInfo is kernel32's K32GetProcessMemoryInfo (PSAPI_VERSION 2,
// Windows 7 on), so no psapi library is linked.
#include <psapi.h>

namespace GYO::Engine::OS::Process {

namespace {

// GetModuleFileNameW gives up beyond the longest path Windows has.
constexpr std::size_t kMaximumModulePath = 32768;

OSError FromWin32(const OSErrorCode code, const DWORD error, std::string message) {
    return MakeOSError(code, std::move(message), {NativeErrorDomain::Win32, static_cast<std::int64_t>(error)});
}

// FILETIME counts 100 ns intervals.
std::chrono::nanoseconds FromFileTime(const FILETIME& time) noexcept {
    ULARGE_INTEGER value{};
    value.LowPart = time.dwLowDateTime;
    value.HighPart = time.dwHighDateTime;
    return std::chrono::nanoseconds{static_cast<std::int64_t>(value.QuadPart) * 100};
}

// A long-path form is never returned (Design Invariant 5): \\?\C:\x becomes
// C:\x and \\?\UNC\server\share becomes \\server\share.
std::wstring WithoutLongPathPrefix(std::wstring path) {
    constexpr std::wstring_view unc = L"\\\\?\\UNC\\";
    constexpr std::wstring_view local = L"\\\\?\\";
    if (std::wstring_view(path).starts_with(unc)) return L"\\\\" + path.substr(unc.size());
    if (std::wstring_view(path).starts_with(local)) return path.substr(local.size());
    return path;
}

std::mutex& StartLock() {
    static std::mutex lock;
    return lock;
}

// A handle closed when it goes out of scope.
class OwnedHandle final {
public:
    OwnedHandle() noexcept = default;
    explicit OwnedHandle(const HANDLE handle) noexcept : handle_(handle) {}
    OwnedHandle(const OwnedHandle&) = delete;
    OwnedHandle& operator=(const OwnedHandle&) = delete;
    ~OwnedHandle() { Close(); }

    [[nodiscard]] HANDLE Get() const noexcept { return handle_; }
    [[nodiscard]] HANDLE* Out() noexcept { return &handle_; }
    void Close() noexcept {
        if (handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE) ::CloseHandle(handle_);
        handle_ = nullptr;
    }

private:
    HANDLE handle_ = nullptr;
};

// The thread attribute list that names the handles a child inherits.
class InheritedHandles final {
public:
    InheritedHandles() = default;
    InheritedHandles(const InheritedHandles&) = delete;
    InheritedHandles& operator=(const InheritedHandles&) = delete;
    ~InheritedHandles() {
        if (ready_) ::DeleteProcThreadAttributeList(List());
    }

    // 0, or the Win32 error that stopped it.
    DWORD Set(std::span<HANDLE> handles) {
        SIZE_T size = 0;
        ::InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        storage_.resize(size);
        if (::InitializeProcThreadAttributeList(List(), 1, 0, &size) == FALSE) return ::GetLastError();
        ready_ = true;
        if (::UpdateProcThreadAttribute(List(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles.data(),
                                        handles.size_bytes(), nullptr, nullptr) == FALSE) {
            return ::GetLastError();
        }
        return 0;
    }
    [[nodiscard]] LPPROC_THREAD_ATTRIBUTE_LIST List() noexcept {
        return reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage_.data());
    }

private:
    std::vector<std::byte> storage_;
    bool ready_ = false;
};

bool IsBatchFile(const std::string_view program) {
    if (program.size() < 4) return false;
    std::string extension(program.substr(program.size() - 4));
    for (char& c : extension) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    return extension == ".bat" || extension == ".cmd";
}

// One command line from the arguments, so that the MSVC runtime's parsing gives them back as written: an argument
// that is empty or holds white space is quoted; a run of backslashes is doubled where a quote follows it (one inside
// the argument, which is escaped too, or the closing one). Rust's std (sys/args/windows.rs, append_arg) and libuv's
// quote_cmd_arg do the same; SDL3's join_arguments doubles only the last backslash of such a run.
// Taken as ported from Rust's std (append_arg, 1.80.0), modified. MIT License: licenses/Rust-LICENSE-MIT.txt.
std::string CommandLine(const std::span<const std::string> command) {
    std::string line;
    for (const std::string& argument : command) {
        if (!line.empty()) line += ' ';
        const bool quoted = argument.empty() || argument.find_first_of(" \t\n\r\v") != std::string::npos;
        if (quoted) line += '"';
        std::size_t backslashes = 0;
        for (const char c : argument) {
            if (c == '\\') {
                ++backslashes;
            } else {
                if (c == '"') line.append(backslashes + 1, '\\');
                backslashes = 0;
            }
            line += c;
        }
        if (quoted) {
            line.append(backslashes, '\\');
            line += '"';
        }
    }
    return line;
}

OSError StartFailure(const DWORD error, const std::string& program) {
    const OSErrorCode code = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? OSErrorCode::NotFound
                             : error == ERROR_ACCESS_DENIED                                    ? OSErrorCode::AccessDenied
                                                                                               : OSErrorCode::IOFailed;
    return MakeOSError(code, "cannot start the program", {NativeErrorDomain::Win32, static_cast<std::int64_t>(error)},
                       program.size());
}

} // namespace

Base::Result<RunExit, OSError> Run(const std::span<const std::string> command,
                                   const std::function<void(std::string_view)>& output) {
    if (auto checked = Detail::CheckCommand(command); !checked) return Base::Err(std::move(checked).error());
    // CreateProcessW runs a batch file through cmd, which reads the line by its own rules (% expansion, ^): no quoting
    // makes every argument arrive as written, so one is not started (as Rust refuses arguments it cannot quote for one).
    if (IsBatchFile(command.front())) {
        return Base::Err(Detail::RefusedArgument(OSErrorCode::Unsupported,
                                                 "a batch file is run by cmd; start cmd /c with the line it should read",
                                                 command.front().size()));
    }
    auto line = Detail::Utf8ToWide(CommandLine(command));
    if (!line) return Base::Err(std::move(line).error());
    std::wstring commandLine = std::move(line).value();

    // One Run makes its inheritable handles and starts its program at a time, so another Run's program does not
    // inherit this write end (the handle list already keeps it from ours; this keeps the window to one start).
    std::unique_lock starting(StartLock());
    SECURITY_ATTRIBUTES inheritable{};
    inheritable.nLength = sizeof(inheritable);
    inheritable.bInheritHandle = TRUE;
    OwnedHandle reader;
    OwnedHandle writer;
    if (::CreatePipe(reader.Out(), writer.Out(), &inheritable, 0) == FALSE ||
        ::SetHandleInformation(reader.Get(), HANDLE_FLAG_INHERIT, 0) == FALSE) {
        return Base::Err(FromWin32(OSErrorCode::IOFailed, ::GetLastError(), "cannot open a pipe for the program's output"));
    }
    OwnedHandle input(::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (input.Get() == INVALID_HANDLE_VALUE) {
        return Base::Err(FromWin32(OSErrorCode::IOFailed, ::GetLastError(), "cannot open the null device"));
    }
    // Only these two handles reach the child, not every inheritable handle another thread holds meanwhile.
    std::array<HANDLE, 2> handed{writer.Get(), input.Get()};
    InheritedHandles inherited;
    if (const DWORD error = inherited.Set(handed); error != 0) {
        return Base::Err(FromWin32(OSErrorCode::IOFailed, error, "cannot prepare to start the program"));
    }
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input.Get();
    startup.StartupInfo.hStdOutput = writer.Get();
    startup.StartupInfo.hStdError = writer.Get();
    startup.lpAttributeList = inherited.List();
    PROCESS_INFORMATION started{};
    if (::CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, TRUE,
                         EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, nullptr, nullptr,
                         &startup.StartupInfo, &started) == FALSE) {
        return Base::Err(StartFailure(::GetLastError(), command.front()));
    }
    OwnedHandle process(started.hProcess);
    OwnedHandle thread(started.hThread);
    // The parent's copies: closed, so the reader sees the end of the output when the child is done.
    writer.Close();
    input.Close();
    starting.unlock();

    // If output throws, the read end is closed first (the child's next write fails), then the child is waited for.
    struct Waiter final {
        OwnedHandle& reader;
        HANDLE process;
        bool done = false;
        ~Waiter() {
            if (done) return;
            reader.Close();
            ::WaitForSingleObject(process, INFINITE);
        }
    } waiter{reader, process.Get()};
    // Everything is read before waiting: a child that fills the pipe would otherwise never end.
    std::array<char, 65536> buffer{};
    std::optional<DWORD> readError;
    for (;;) {
        DWORD got = 0;
        if (::ReadFile(reader.Get(), buffer.data(), static_cast<DWORD>(buffer.size()), &got, nullptr) == FALSE) {
            const DWORD error = ::GetLastError();
            if (error != ERROR_BROKEN_PIPE) readError = error;
            break;
        }
        if (got == 0) break;
        output(std::string_view(buffer.data(), got));
    }
    reader.Close();
    ::WaitForSingleObject(process.Get(), INFINITE);
    waiter.done = true;
    if (readError) return Base::Err(FromWin32(OSErrorCode::IOFailed, *readError, "cannot read the program's output"));
    DWORD code = 0;
    if (::GetExitCodeProcess(process.Get(), &code) == FALSE) {
        return Base::Err(FromWin32(OSErrorCode::IOFailed, ::GetLastError(), "cannot read the program's exit status"));
    }
    RunExit ended;
    ended.code = static_cast<int>(code);
    return ended;
}

Base::Result<std::string, OSError> ExecutablePath() {
    std::wstring buffer(256, L'\0');
    for (;;) {
        const DWORD length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            const DWORD error = ::GetLastError();
            return Base::Err(FromWin32(OSErrorCode::IOFailed, error, "cannot locate the executable"));
        }
        if (length < buffer.size()) {
            buffer.resize(length);
            return Files::PathToUtf8(std::filesystem::path(WithoutLongPathPrefix(std::move(buffer))));
        }
        if (buffer.size() >= kMaximumModulePath) {
            return Base::Err(OSError::Make(OSErrorCode::TooLarge, "executable path is too long"));
        }
        buffer.resize(buffer.size() * 2);
    }
}

Base::Result<std::chrono::nanoseconds, OSError> ProcessCpuTime() {
    FILETIME creation{}, exited{}, kernel{}, user{};
    if (!::GetProcessTimes(::GetCurrentProcess(), &creation, &exited, &kernel, &user)) {
        const DWORD error = ::GetLastError();
        return Base::Err(FromWin32(OSErrorCode::Unsupported, error, "cannot read the process CPU time"));
    }
    return FromFileTime(kernel) + FromFileTime(user);
}

Base::Result<std::uint64_t, OSError> ResidentMemoryBytes() {
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof counters;
    if (!::GetProcessMemoryInfo(::GetCurrentProcess(), &counters, sizeof counters)) {
        const DWORD error = ::GetLastError();
        return Base::Err(FromWin32(OSErrorCode::IOFailed, error, "cannot read the resident memory"));
    }
    return static_cast<std::uint64_t>(counters.WorkingSetSize);
}

Base::Result<std::chrono::nanoseconds, OSError> CurrentThreadCpuTime() {
    FILETIME creation{}, exited{}, kernel{}, user{};
    if (!::GetThreadTimes(::GetCurrentThread(), &creation, &exited, &kernel, &user)) {
        const DWORD error = ::GetLastError();
        return Base::Err(FromWin32(OSErrorCode::Unsupported, error, "cannot read the thread CPU time"));
    }
    return FromFileTime(kernel) + FromFileTime(user);
}

Base::Result<std::uint32_t, OSError> AnsiCodePage() {
    return static_cast<std::uint32_t>(::GetACP());
}

Base::Result<LocalTime, OSError> ToLocalTime(const std::chrono::system_clock::time_point time) {
    const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
    std::tm local{};
    if (const errno_t error = ::localtime_s(&local, &seconds); error != 0) {
        return Base::Err(MakeOSError(OSErrorCode::Unsupported, "cannot convert the time point to local time",
                                     {NativeErrorDomain::Errno, error}));
    }
    return Detail::LocalTimeFromCalendar(local, seconds);
}

} // namespace GYO::Engine::OS::Process
