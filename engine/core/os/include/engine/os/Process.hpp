#pragma once

#include "engine/base/Result.hpp"
#include "engine/os/OSError.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Facts of the running process (docs/architecture/os.md). Every query asks the
// OS again; nothing is cached. How the answers are printed is the caller's.

namespace GYO::Engine::OS::Process {

// The running executable image as an absolute UTF-8 path: the module path on
// Windows, /proc/self/exe on Linux, the image path with links resolved on
// macOS. Not the same fact as an application's resource directory (a macOS
// app bundle keeps its resources apart from the executable). Unsupported on
// other platforms; InvalidEncoding when the path has no UTF-8 form.
[[nodiscard]] Base::Result<std::string, OSError> ExecutablePath();

// User plus kernel CPU time used so far by the whole process, and by the
// calling thread only. Windows counts in scheduler ticks (about 15.6 ms).
// Unsupported when the platform refuses the query.
[[nodiscard]] Base::Result<std::chrono::nanoseconds, OSError> ProcessCpuTime();
[[nodiscard]] Base::Result<std::chrono::nanoseconds, OSError> CurrentThreadCpuTime();

// The bytes of the process's memory now resident in physical memory: the
// resident size on macOS (task_info MACH_TASK_BASIC_INFO), the resident pages
// of /proc/self/statm on Linux, the working set on Windows
// (GetProcessMemoryInfo). As Bevy's process memory diagnostic reads it
// (sysinfo's Process::memory). Not the footprint Activity Monitor and Xcode
// show on macOS (phys_footprint), so the figures differ. IOFailed when the
// platform's query fails.
[[nodiscard]] Base::Result<std::uint64_t, OSError> ResidentMemoryBytes();

// The ANSI code page the process runs with (GetACP): UTF-8 (65001) where the
// executable declares it in its manifest (Design Invariant 11), the system's
// setting otherwise (Windows before 10 1903, or an executable built elsewhere).
// For diagnostics, such as a start line; engine/os never converts through it.
// Unsupported on platforms that have none (POSIX narrow text is bytes).
[[nodiscard]] Base::Result<std::uint32_t, OSError> AnsiCodePage();

// A time point in the C runtime's local time zone: the calendar fields and the
// offset from UTC at that instant (local minus UTC: +09:00 is 32400 s).
struct LocalTime final {
    int year;   // 2026
    int month;  // 1-12
    int day;    // 1-31
    int hour;   // 0-23
    int minute; // 0-59
    int second; // 0-60
    std::chrono::seconds utcOffset;
};

// Converts the whole seconds of time (system_clock::to_time_t) as
// localtime_r / localtime_s do, with the time zone the C runtime last read
// (TZ or the system setting). Unsupported, with the native error, for a time
// point the platform cannot convert (on Windows, after the year 3000).
[[nodiscard]] Base::Result<LocalTime, OSError> ToLocalTime(std::chrono::system_clock::time_point time);

// How a program Run started ended: its exit status when it exited, or on POSIX
// the signal that ended it.
struct RunExit final {
    std::optional<int> code;
    std::optional<int> signal;
};

// Runs a program and waits for it to end. command[0] is the program, a path or
// a name the OS looks up on PATH (posix_spawnp; CreateProcessW's search, which
// adds .exe to a name without an extension); the rest are its arguments, which
// reach it as written (on Windows, quoted by the MSVC runtime's rules). The
// program inherits the environment and the working directory, reads the null
// device, and writes its standard output and standard error to one pipe, which
// output is handed as it arrives, in the order written, as the bytes the
// program wrote. A program that exits with a status other than 0 is not an
// error: its exit is the answer. InvalidPath for an empty command, InvalidEncoding
// for an argument that is not UTF-8 and InvalidPath for one with a NUL;
// NotFound when there is no such program, AccessDenied when it may not be run,
// IOFailed when the OS cannot start it or the pipe fails. As Godot's
// OS::execute (core/os/os.h) and SDL3's SDL_CreateProcess, without a shell.
[[nodiscard]] Base::Result<RunExit, OSError> Run(std::span<const std::string> command,
                                                  const std::function<void(std::string_view)>& output);

} // namespace GYO::Engine::OS::Process
