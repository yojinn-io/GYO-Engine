#pragma once

#include "editor/foundation/Saving.hpp"
#include "editor/level/Level.hpp"

#include "engine/shell/OperationTable.hpp"

#include <array>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>

// What can be done to a map, by name: the window, the command line and the tests all call these.
namespace editor::level {

namespace op {
inline constexpr std::string_view kList = "level.list";
inline constexpr std::string_view kGet = "level.get";
inline constexpr std::string_view kAdd = "level.add";
inline constexpr std::string_view kSet = "level.set";
inline constexpr std::string_view kMove = "level.move";
inline constexpr std::string_view kRemove = "level.remove";
inline constexpr std::string_view kCopy = "level.copy";
inline constexpr std::string_view kConnect = "level.connect";
inline constexpr std::string_view kDisconnect = "level.disconnect";
inline constexpr std::string_view kCheck = "project.check";
inline constexpr std::string_view kSave = "project.save";
} // namespace op

// Their parameters.
namespace arg {
inline constexpr std::string_view kId = "id";
inline constexpr std::string_view kKind = "kind";
inline constexpr std::string_view kField = "field";
inline constexpr std::string_view kValue = "value";
inline constexpr std::string_view kYaw = "yaw";
inline constexpr std::string_view kTo = "to";
inline constexpr std::string_view kEvent = "event";
inline constexpr std::string_view kAction = "action";
inline constexpr std::string_view kLink = "link";
inline constexpr std::array<std::string_view, 3> kAt{"x", "y", "z"};
} // namespace arg

// A map and what is asked of the game about it. A check and a save end later than their operations: Poll takes how.
struct Session final {
    using Clock = PendingSave::Clock;

    Level level;
    PendingSave::Ask ask;
    // None in a window, which saves and checks everything that is open together.
    std::optional<SharedSave> save{};
    GameCheck check{};
    // What the game last answered to a check, an error when it did not; about the step of that number.
    std::optional<Result<CheckAnswer>> answer{};
    std::uint64_t checked = 0;
    // The step the save took.
    std::uint64_t saving = 0;
    // How the last save ended, for this map and for all that went with it.
    std::optional<Result<SaveOutcome>> saved{};
    PendingSave::Outcomes all{};

    void Poll(Clock::time_point now);
    [[nodiscard]] bool Waiting() const noexcept { return check.Going() || (save && save->Going()); }
};

[[nodiscard]] Result<Session> OpenSession(const std::string& gameFolder, std::string_view map, const std::string& userFolder,
                                          PendingSave::Plan plan);

using OperationTable = GYO::Engine::Shell::OperationTable<Session, Error>;
[[nodiscard]] const OperationTable& Operations();

// What the command line takes, for the program's help.
[[nodiscard]] std::string CommandsHelp();
// <operation> <game folder> <map> [its words]: opens the map, does the one thing, saves what it changed and waits for
// the game. The exit status: 0 done, 2 usage, 3 the map cannot be opened, 4 it cannot be done or written, 5 the game
// did not take it: a check found errors, or the save is a draft.
[[nodiscard]] int RunCommand(std::span<const std::string> words, const std::string& userFolder, PendingSave::Plan plan, std::ostream& out,
                             std::ostream& err);

} // namespace editor::level
