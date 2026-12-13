// Process facts on macOS and Linux; the steps that differ between them are
// the platform's (Platform.hpp).
#include "engine/os/Process.hpp"

#include "Platform.hpp"
#include "../common/Calendar.hpp"
#include "../common/Paths.hpp"

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char** environ; // NOLINT: POSIX names it so; posix_spawnp passes it on.

namespace GYO::Engine::OS::Process {

namespace {

OSError FromErrno(const OSErrorCode code, const int error, std::string message) {
    return MakeOSError(code, std::move(message), {NativeErrorDomain::Errno, error});
}

std::chrono::nanoseconds FromTimeval(const timeval& time) noexcept {
    return std::chrono::seconds{time.tv_sec} + std::chrono::microseconds{time.tv_usec};
}

Base::Result<std::string, OSError> Utf8Only(std::string path) {
    if (!Detail::IsValidUtf8(path)) {
        return Base::Err(
            Detail::RefusedArgument(OSErrorCode::InvalidEncoding, "executable path is not valid UTF-8", path.size()));
    }
    return path;
}

// One end of the pipe, closed when it goes out of scope.
class PipeEnd final {
public:
    explicit PipeEnd(const int descriptor) noexcept : descriptor_(descriptor) {}
    PipeEnd(const PipeEnd&) = delete;
    PipeEnd& operator=(const PipeEnd&) = delete;
    ~PipeEnd() { Close(); }

    [[nodiscard]] int Get() const noexcept { return descriptor_; }
    void Close() noexcept {
        if (descriptor_ >= 0) ::close(descriptor_);
        descriptor_ = -1;
    }

private:
    int descriptor_;
};

// posix_spawn's file actions and attributes, destroyed when they go out of scope.
struct SpawnSetup final {
    posix_spawn_file_actions_t actions{};
    bool ready = false;
    SpawnSetup() noexcept { ready = ::posix_spawn_file_actions_init(&actions) == 0; }
    SpawnSetup(const SpawnSetup&) = delete;
    SpawnSetup& operator=(const SpawnSetup&) = delete;
    ~SpawnSetup() {
        if (ready) ::posix_spawn_file_actions_destroy(&actions);
    }
};

OSError StartFailure(const int error, const std::string& program) {
    const OSErrorCode code = error == ENOENT || error == ENOTDIR ? OSErrorCode::NotFound
                             : error == EACCES || error == EPERM  ? OSErrorCode::AccessDenied
                                                                  : OSErrorCode::IOFailed;
    return MakeOSError(code, "cannot start the program", {NativeErrorDomain::Errno, error}, program.size());
}

// Waits for the child whatever happens to the caller: a child is never left unreaped.
RunExit Reap(const pid_t child) {
    int status = 0;
    while (::waitpid(child, &status, 0) < 0 && errno == EINTR) {}
    RunExit ended;
    if (WIFEXITED(status)) ended.code = WEXITSTATUS(status);
    if (WIFSIGNALED(status)) ended.signal = WTERMSIG(status);
    return ended;
}

} // namespace

Base::Result<RunExit, OSError> Run(const std::span<const std::string> command,
                                   const std::function<void(std::string_view)>& output) {
    if (auto checked = Detail::CheckCommand(command); !checked) return Base::Err(std::move(checked).error());
    std::vector<char*> arguments;
    arguments.reserve(command.size() + 1);
    for (const std::string& argument : command) arguments.push_back(const_cast<char*>(argument.c_str()));
    arguments.push_back(nullptr);

    int ends[2] = {-1, -1};
    if (const int error = Detail::CurrentPlatform().OpenPipe(ends); error != 0) {
        return Base::Err(FromErrno(OSErrorCode::IOFailed, error, "cannot open a pipe for the program's output"));
    }
    PipeEnd reader(ends[0]);
    PipeEnd writer(ends[1]);
    SpawnSetup setup;
    if (!setup.ready) return Base::Err(FromErrno(OSErrorCode::IOFailed, ENOMEM, "cannot prepare to start the program"));
    // Standard output and standard error into the one pipe, standard input from the null device. dup2 clears the
    // close-on-exec flag on 1 and 2 only; both ends themselves close on exec.
    if (::posix_spawn_file_actions_adddup2(&setup.actions, writer.Get(), STDOUT_FILENO) != 0 ||
        ::posix_spawn_file_actions_adddup2(&setup.actions, writer.Get(), STDERR_FILENO) != 0 ||
        ::posix_spawn_file_actions_addopen(&setup.actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0) != 0) {
        return Base::Err(FromErrno(OSErrorCode::IOFailed, ENOMEM, "cannot prepare to start the program"));
    }
    pid_t child = -1;
    if (const int error = ::posix_spawnp(&child, arguments.front(), &setup.actions, nullptr, arguments.data(), environ);
        error != 0) {
        return Base::Err(StartFailure(error, command.front()));
    }
    // The parent's copy of the write end: closed, so the reader sees the end of the output when the child is done.
    writer.Close();

    // If output throws, the read end is closed first (the child's next write fails and it ends), then the child is
    // reaped.
    struct Reaper final {
        PipeEnd& reader;
        pid_t child;
        std::optional<RunExit> ended;
        ~Reaper() {
            if (ended) return;
            reader.Close();
            (void)Reap(child);
        }
    } reaper{reader, child, std::nullopt};
    // Everything is read before waiting: a child that fills the pipe would otherwise never end.
    std::array<char, 65536> buffer{};
    std::optional<int> readError;
    for (;;) {
        const ssize_t got = ::read(reader.Get(), buffer.data(), buffer.size());
        if (got > 0) {
            output(std::string_view(buffer.data(), static_cast<std::size_t>(got)));
            continue;
        }
        if (got == 0) break;
        if (errno == EINTR) continue;
        readError = errno;
        break;
    }
    reader.Close();
    reaper.ended = Reap(child);
    if (readError) {
        return Base::Err(FromErrno(OSErrorCode::IOFailed, *readError, "cannot read the program's output"));
    }
    return *reaper.ended;
}

Base::Result<std::string, OSError> ExecutablePath() {
    auto path = Detail::CurrentPlatform().NativeExecutablePath();
    if (!path) return Base::Err(std::move(path).error());
    return Utf8Only(std::move(path).value());
}

Base::Result<std::chrono::nanoseconds, OSError> ProcessCpuTime() {
    rusage usage{};
    if (::getrusage(RUSAGE_SELF, &usage) != 0) {
        const int error = errno;
        return Base::Err(FromErrno(OSErrorCode::Unsupported, error, "cannot read the process CPU time"));
    }
    return FromTimeval(usage.ru_utime) + FromTimeval(usage.ru_stime);
}

Base::Result<std::chrono::nanoseconds, OSError> CurrentThreadCpuTime() {
    timespec time{};
    if (::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time) != 0) {
        const int error = errno;
        return Base::Err(FromErrno(OSErrorCode::Unsupported, error, "cannot read the thread CPU time"));
    }
    return std::chrono::seconds{time.tv_sec} + std::chrono::nanoseconds{time.tv_nsec};
}

Base::Result<std::uint64_t, OSError> ResidentMemoryBytes() { return Detail::CurrentPlatform().ResidentMemoryBytes(); }

Base::Result<std::uint32_t, OSError> AnsiCodePage() {
    return Base::Err(OSError::Make(OSErrorCode::Unsupported, "this platform has no ANSI code page"));
}

Base::Result<LocalTime, OSError> ToLocalTime(const std::chrono::system_clock::time_point time) {
    const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
    std::tm local{};
    if (::localtime_r(&seconds, &local) == nullptr) {
        const int error = errno;
        return Base::Err(FromErrno(OSErrorCode::Unsupported, error, "cannot convert the time point to local time"));
    }
    return Detail::LocalTimeFromCalendar(local, seconds);
}

} // namespace GYO::Engine::OS::Process
