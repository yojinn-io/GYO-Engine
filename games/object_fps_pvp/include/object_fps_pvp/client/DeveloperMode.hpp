#pragma once

// What the settings' developer mode records (settings-page declaration section 5), from the next start of the program on:
// everything the program logs, on the console and in a file of its own beside the settings,
//
//   <the settings' directory>/logs/client-dev-<date>-<time>-<4 hex digits>.jsonl
//
// one JSON object a line (engine/logging/JsonLines.hpp). The newest kLogsKept files are kept. While the mode is off
// nothing is written.
//
// A tester sends the file to somebody else, so it does not say where the player's home directory is (the path holds the
// person's name): the file has "~" there. Tokens and names are not logged at all.

#include "object_fps_pvp/client/Settings.hpp"
#include "object_fps_pvp/present/UiLines.hpp"

#include "engine/logging/Logger.hpp"
#include "engine/logging/Sink.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/os/Process.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// Whether a program started with these settings records. Not in a test's run of so many frames (negative: it is none):
// it would leave files in the player's own directory.
[[nodiscard]] bool DeveloperRecords(const ClientSettings& settings, std::int64_t frames);

// ---- The files.

inline constexpr std::size_t kLogsKept = 10;

// The logs' directory, beside the settings file at settingsPath.
[[nodiscard]] std::string DeveloperLogDirectory(std::string_view settingsPath);

// A log's name: by name they stand in the order they were made. tail tells two programs started in one second apart.
[[nodiscard]] std::string DeveloperLogName(const GYO::Engine::OS::Process::LocalTime& at, std::uint16_t tail);

// Of a directory's names, the logs past the newest kept: the oldest. A name DeveloperLogName does not give is no log,
// and is left alone.
[[nodiscard]] std::vector<std::string> LogsToRemove(std::vector<std::string> names, std::size_t kept);

// ---- What the file does not say.

// The home directory the user's data directory of this game is in (engine/os's UserDataDirectory says where in it on each
// platform). nullopt: it is kept somewhere else, which does not tell the home.
[[nodiscard]] std::optional<std::string> HomeOf(std::string_view userDataDirectory);

// text with each of the homes in it written "~", whichever separators it is written with ('/', '\' or JSON's "\\") and
// whatever the case of its letters; and the name after /Users/, /home/ or /media/, anybody's: a file on another disk, or
// the path a program was built at.
[[nodiscard]] std::string HideHomes(std::string_view text, const std::vector<std::string>& homes);

// ---- The file's records.

// The bytes a file takes: a GPU's validation may say something new every frame, and must not push the game's own out.
struct DeveloperLogLimits final {
    std::uint64_t game = 15'000'000;
    std::uint64_t sdl = 5'000'000;  // category "sdl" and "sdl.*"
};

// In front of the file: hides the homes, and stops at the limits. The first record past a limit is told in its place,
// nothing more of its part follows, and the end of the file says how many were left out. A fatal record is always handed on. As every Sink it calls nothing of SDL, which
// may be holding its own lock while it writes here.
class DeveloperLogSink final : public GYO::Engine::Logging::Sink {
public:
    DeveloperLogSink(std::shared_ptr<GYO::Engine::Logging::Sink> file, std::vector<std::string> homes, DeveloperLogLimits limits = {});

    void Write(const GYO::Engine::Logging::Record& record) noexcept override;
    bool WriteFatal(const GYO::Engine::Logging::Record& record, std::string_view jsonLine, std::string_view textLine) noexcept override;
    bool Flush(std::chrono::steady_clock::time_point deadline) noexcept override;
    void Close() noexcept override;

private:
    struct Part final {
        std::string_view name;
        std::uint64_t limit = 0;
        std::uint64_t used = 0;
        std::uint64_t leftOut = 0;
        // The last one left out: the time the end's line has.
        GYO::Engine::Logging::WallTime wall{};
        std::int64_t monoNs = 0;
    };
    void Tell(const Part& part, std::string_view text) noexcept;

    std::shared_ptr<GYO::Engine::Logging::Sink> file_;
    std::vector<std::string> homes_;
    std::mutex mutex_;  // of parts_
    std::array<Part, 2> parts_;
};

// ---- The program's part.

struct DeveloperLog final {
    // Its end closes the file: after every thread that logs, SDL's among them.
    std::optional<GYO::Engine::Logging::LoggerHandle> logger;
    std::string path;
    // Why there is none (logger empty); the program goes on without.
    std::string problem;
};
// Installs the process's Logger, which writes the console and a new file in directory, and removes the oldest logs there.
// Before any other thread starts. userDataDirectory: where HomeOf looks (none: no file, as it could not hide the home).
[[nodiscard]] DeveloperLog StartDeveloperLog(const std::string& directory, const std::optional<std::string>& userDataDirectory);

// The Kernel's diagnostics (dropped Messages, refused spawns) of every World of the product into the log, after each of
// its rounds; and, once the product has run, what no round took: a World that broke keeps its last ones. The first gives
// the Worlds' names, for the second.
[[nodiscard]] std::vector<std::string> ForwardDiagnostics(GYO::Engine::Orchestration::ProductDescription& product);
void TakeLastDiagnostics(GYO::Engine::Orchestration::Product& product, const std::vector<std::string>& worlds);

// What the settings page says once the mode is turned on and saved: from when it records, and where. Empty: the interface's
// texts do not have it, or the settings have no file.
[[nodiscard]] std::string DeveloperModeNote(const present::UiLines& lines, std::string_view settingsPath);

} // namespace object_fps_pvp::client
