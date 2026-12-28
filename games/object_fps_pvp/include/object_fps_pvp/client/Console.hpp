#pragma once

// The developer console's command line (client/DeveloperConsole.hpp is its page): the commands it knows, the running of a line,
// the line being typed, the lines typed before and the lines printed. No World and no input: the page gives it both.
//
// All it knows is commands: a line is a name and its arguments, and what they do is the command's own. A setting of 0 or
// 1 is a command too (SwitchCommand): "name" prints it, "name value" sets it, as in Doom 3's console (neo/framework:
// CVarSystem, CmdSystem, Console, EditField). Names are found whatever their case.

#include "object_fps_pvp/client/Settings.hpp"
#include "object_fps_pvp/present/UiLines.hpp"

#include <cstddef>
#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// What the game being played lets a player's developer tools do. Everything now, in a multiplayer game too (the user's
// decision, 2026-12-23); when a Match is to say, whoever hears it writes this. A Resource of the Frame World.
struct DeveloperRights final {
    static constexpr bool kInSummary = false;
    // The checks that show what a player does not see (ConsoleAccess::WhenAllowed).
    bool checks = true;
};

// Whether a check is shown: asked for, in the developer mode, and allowed. The values are kept in the settings file, so
// refusing to set them is not enough: one set in another game is not shown here either.
[[nodiscard]] constexpr bool ShowsCheck(const ClientSettings& settings, const DeveloperRights& rights, bool ClientSettings::*const check) noexcept {
    return settings.developerMode && settings.*check && rights.checks;
}

enum class ConsoleAccess : std::uint8_t {
    Always,
    WhenAllowed,  // set only while DeveloperRights::checks (Source's FCVAR_CHEAT, Doom 3's CVAR_CHEAT)
};

// The lines printed, the newest last; the oldest go past kLines.
class ConsoleLog final {
public:
    static constexpr std::size_t kLines = 200;

    void Print(std::string line);
    void Clear();
    // The rows in view, one per line: the newest, or `back` lines before them.
    [[nodiscard]] std::string View(std::size_t rows) const;
    // Moves the view back (positive) or on by lines, within what there is. A line printed brings it to the newest.
    void Scroll(int lines, std::size_t rows);

private:
    std::deque<std::string> lines_;
    std::size_t back_ = 0;
};

// Whether the game has anything now for each check to outline (none: not known, as while the check is not shown). A
// Resource of the Frame World.
struct CheckTargets final {
    static constexpr bool kInSummary = false;
    std::optional<bool> hitShapes;
    std::optional<bool> interactables;
};
// A check that outlines things of the game: turned on where there are none, it says so (it would look broken).
struct ConsoleCheck final {
    std::optional<bool> CheckTargets::*there = nullptr;
    present::UiLine nothing{};
    friend bool operator==(const ConsoleCheck&, const ConsoleCheck&) = default;
};
// A check turned on, not answered yet whether there is anything to outline.
struct AskedCheck final {
    bool ClientSettings::*value = nullptr;
    ConsoleCheck check;
    friend bool operator==(const AskedCheck&, const AskedCheck&) = default;
};

class ConsoleRegistry;

// What a command is run with.
struct ConsoleCall final {
    const ConsoleRegistry& registry;
    const DeveloperRights& rights;
    ClientSettings& settings;
    ConsoleLog& log;
    std::vector<AskedCheck>& asked;
    std::span<const std::string_view> arguments{};  // the line's, past the name: RunConsoleLine's to give
};

// A function and not a class of its own for each: a command keeps nothing between two lines.
struct ConsoleCommand final {
    std::string_view name;
    std::string_view help;
    std::function<void(const ConsoleCall&)> run;
};

// The command of a setting of 0 or 1: alone it prints the setting, with a value it sets it. With a check, one set to 1
// is asked for.
[[nodiscard]] ConsoleCommand SwitchCommand(std::string_view name, std::string_view help, bool ClientSettings::*value, ConsoleAccess access,
                                           std::optional<ConsoleCheck> check = std::nullopt);

class ConsoleRegistry final {
public:
    // A name is one command's (a second one of it is a programmer's error).
    void Add(ConsoleCommand command);
    [[nodiscard]] const ConsoleCommand* Find(std::string_view name) const;
    // In the order added.
    [[nodiscard]] std::span<const ConsoleCommand> Commands() const noexcept { return commands_; }

private:
    std::vector<ConsoleCommand> commands_;
};

// The console's own: show_hitboxes, show_usables, show_performance, developer, help, clear.
[[nodiscard]] ConsoleRegistry DeveloperRegistry();

// Runs the command one line names and prints what comes of it, after the line itself. An empty line does nothing.
void RunConsoleLine(std::string_view line, ConsoleCall call);

// The text with its name completed as far as every command that begins with it agrees, a space after the only one; the
// commands are printed when there are several. A text that is not the beginning of a name stays as it is.
[[nodiscard]] std::string CompleteConsoleName(const ConsoleRegistry& registry, std::string_view text, ConsoleLog& log);

// The line being typed: the printable ASCII, save the console's own key's characters (` and ~: they open and close it).
class ConsoleLine final {
public:
    static constexpr std::size_t kLength = 120;

    void Insert(std::string_view text);
    void Backspace();
    void Delete();
    void Left() { cursor_ -= cursor_ > 0 ? 1 : 0; }
    void Right() { cursor_ += cursor_ < text_.size() ? 1 : 0; }
    void Home() { cursor_ = 0; }
    void End() { cursor_ = text_.size(); }
    // The cursor goes to its end.
    void Set(std::string text);
    [[nodiscard]] const std::string& Text() const noexcept { return text_; }
    // As the page shows it: the prompt, the text and the cursor in it, before the cursor what an input method composes
    // (shown only: it is typed once it is committed).
    [[nodiscard]] std::string Shown(std::string_view composition = {}) const;

private:
    std::string text_;
    std::size_t cursor_ = 0;
};

// The lines run before, the newest last.
class ConsoleHistory final {
public:
    static constexpr std::size_t kLines = 64;

    // One run again at once is kept once.
    void Add(std::string line);
    // The line before the one shown, or none at the oldest.
    [[nodiscard]] std::optional<std::string> Previous();
    // The line after it; past the newest, an empty one.
    [[nodiscard]] std::optional<std::string> Next();

private:
    std::deque<std::string> lines_;
    std::size_t at_ = 0;  // the line shown; lines_.size(): none
};

} // namespace object_fps_pvp::client
