#pragma once

// The developer console's command line (client/DeveloperConsole.hpp is its page): the variables and commands it knows,
// the running of a line, the line being typed, the lines typed before and the lines printed. No World and no input: the
// page gives it both.
//
// As Doom 3's console (neo/framework: CVarSystem, CmdSystem, Console, EditField): "name" prints a variable, "name value"
// sets it, "name arguments" runs a command; names are found whatever their case.

#include "object_fps_pvp/client/Settings.hpp"

#include <cstddef>
#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

// What the game being played lets a player's developer tools do. Everything now, in a multiplayer game too (the user's
// decision, 2026-12-23); when a Match is to say, whoever hears it writes this. A Resource of the Frame World.
struct DeveloperRights final {
    static constexpr bool kInSummary = false;
    // The checks that show what a player does not see (ConsoleAccess::WhenAllowed).
    bool checks = true;
};

// The outlines to draw: asked for, in the developer mode, and allowed. The values are kept in the settings file, so
// refusing to set them is not enough: one set in another game is not shown here either.
[[nodiscard]] constexpr bool ShowsHitShapes(const ClientSettings& settings, const DeveloperRights& rights) noexcept {
    return settings.developerMode && settings.showHitShapes && rights.checks;
}
[[nodiscard]] constexpr bool ShowsReachables(const ClientSettings& settings, const DeveloperRights& rights) noexcept {
    return settings.developerMode && settings.showReachables && rights.checks;
}

enum class ConsoleAccess : std::uint8_t {
    Always,
    WhenAllowed,  // set or run only while DeveloperRights::checks (Source's FCVAR_CHEAT, Doom 3's CVAR_CHEAT)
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

class ConsoleRegistry;

struct ConsoleCall final {
    std::span<const std::string_view> arguments;
    const ConsoleRegistry& registry;
    ConsoleLog& log;
};

// A setting the console reads and sets: 0 or 1.
struct ConsoleVariable final {
    std::string_view name;
    std::string_view help;
    ConsoleAccess access = ConsoleAccess::Always;
    bool ClientSettings::*value = nullptr;
};
struct ConsoleCommand final {
    std::string_view name;
    std::string_view help;
    ConsoleAccess access = ConsoleAccess::Always;
    std::function<void(const ConsoleCall&)> run;
};
using ConsoleEntry = std::variant<ConsoleVariable, ConsoleCommand>;

[[nodiscard]] std::string_view NameOf(const ConsoleEntry& entry);

class ConsoleRegistry final {
public:
    static constexpr bool kInSummary = false;

    // A name is one entry's (a second one of it is a programmer's error).
    void Add(ConsoleEntry entry);
    [[nodiscard]] const ConsoleEntry* Find(std::string_view name) const;
    // In the order added.
    [[nodiscard]] std::span<const ConsoleEntry> Entries() const noexcept { return entries_; }

private:
    std::vector<ConsoleEntry> entries_;
};

// The console's own: show_hitboxes, show_usables, developer, help, clear.
[[nodiscard]] ConsoleRegistry DeveloperRegistry();

// Runs one line and prints what comes of it, after the line itself. An empty line does nothing.
void RunConsoleLine(const ConsoleRegistry& registry, const DeveloperRights& rights, std::string_view line, ClientSettings& settings, ConsoleLog& log);

// The text with its name completed as far as every entry that begins with it agrees, a space after the only one; the
// entries are printed when there are several. A text that is not the beginning of a name stays as it is.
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
