#pragma once

#include "editor/data/Documents.hpp"

#include "engine/shell/OperationTable.hpp"

#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// What can be done to a game's data, by name: the window, the command line and the tests all call these.
namespace editor::data {

namespace op {
inline constexpr std::string_view kList = "data.list";
inline constexpr std::string_view kGet = "data.get";
inline constexpr std::string_view kChances = "data.chances";
inline constexpr std::string_view kSet = "data.set";
inline constexpr std::string_view kAddRow = "data.add_row";
inline constexpr std::string_view kRemoveRow = "data.remove_row";
inline constexpr std::string_view kSetChance = "data.set_chance";
inline constexpr std::string_view kCopy = "data.copy";
inline constexpr std::string_view kRemove = "data.remove";
inline constexpr std::string_view kCheck = "data.check";
inline constexpr std::string_view kSave = "data.save";
} // namespace op

// Their parameters.
namespace arg {
inline constexpr std::string_view kKind = "kind";
inline constexpr std::string_view kRecord = "record";
inline constexpr std::string_view kField = "field";
inline constexpr std::string_view kList = "list";
inline constexpr std::string_view kRow = "row";
inline constexpr std::string_view kValue = "value";
inline constexpr std::string_view kChance = "chance";
inline constexpr std::string_view kPayer = "payer";
inline constexpr std::string_view kNewId = "new_id";
} // namespace arg

// The data and what is asked of the game about it. A check and a save end later than their operations: Poll takes how.
struct Session final {
    using Clock = PendingSave::Clock;

    Documents documents;
    PendingSave::Ask ask;
    // None in a window, which saves and checks everything that is open together.
    std::optional<SharedSave> save{};
    GameCheck check{};
    // What the game last answered to a check; an error when it did not.
    std::optional<Result<CheckAnswer>> answer{};
    // How the last save ended.
    std::optional<PendingSave::Outcomes> saved{};
    // The file of the last change, also of one that left it as it was.
    std::string changed{};

    void Poll(Clock::time_point now);
    [[nodiscard]] bool Waiting() const noexcept { return check.Going() || (save && save->Going()); }
};

[[nodiscard]] Result<Session> OpenSession(const std::string& gameFolder, const std::string& userFolder, PendingSave::Plan plan);

using OperationTable = GYO::Engine::Shell::OperationTable<Session, Error>;
[[nodiscard]] const OperationTable& Operations();

// What the command line takes, for the program's help.
[[nodiscard]] std::string CommandsHelp();
// <operation> <game folder> [its words]: opens the data, does the one thing, saves what it changed and waits for the
// game. The exit status is as level::RunCommand's.
[[nodiscard]] int RunCommand(std::span<const std::string> words, const std::string& userFolder, PendingSave::Plan plan, std::ostream& out,
                             std::ostream& err);

} // namespace editor::data
