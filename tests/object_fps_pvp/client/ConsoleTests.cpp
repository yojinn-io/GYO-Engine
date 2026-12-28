// The developer console's command line (client/Console.hpp): running a line, completing a name, the line typed, the lines
// before and the lines printed. Pure.
#include <doctest/doctest.h>

#include "object_fps_pvp/client/Console.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace {
namespace PC = object_fps_pvp::client;

struct Console final {
    PC::ConsoleRegistry registry = PC::DeveloperRegistry();
    PC::DeveloperRights rights;
    PC::ClientSettings settings;
    PC::ConsoleLog log;
    std::vector<PC::AskedCheck> asked;

    // The last line printed by it.
    std::string Run(const std::string_view line) {
        PC::RunConsoleLine(line, {registry, rights, settings, log, asked});
        return log.View(1);
    }
};
} // namespace

TEST_CASE("client: console: a name alone prints its variable, with a value sets it, whatever its case") {
    Console console;
    CHECK_MESSAGE(console.Run("show_hitboxes").starts_with("show_hitboxes = 0（既定 0）"), "[pvp-console-print] " << console.log.View(1));
    CHECK_MESSAGE(!console.settings.showHitShapes, "[pvp-console-print] printing sets nothing");
    CHECK(console.Run("  SHOW_Hitboxes   1 ") == "show_hitboxes = 1");
    CHECK_MESSAGE(console.settings.showHitShapes, "[pvp-console-set]");
    CHECK_MESSAGE(!console.settings.showInteractables, "[pvp-console-set] that one only");
    CHECK(console.Run("show_hitboxes 0") == "show_hitboxes = 0");
    CHECK_FALSE(console.settings.showHitShapes);
    console.Run("show_usables 1");
    CHECK_MESSAGE(console.settings.showInteractables, "[pvp-console-set]");
    console.Run("developer 1");
    CHECK_MESSAGE(console.settings.developerMode, "[pvp-console-set]");
}

TEST_CASE("client: console: a check set to 1 is asked for, once, and no other line asks for one") {
    Console console;
    for (int again = 0; again < 2; ++again) {
        console.Run("show_usables 1");
        REQUIRE_MESSAGE(console.asked.size() == 1, "[pvp-console-turned-on] set to 1, though it may have been 1: " << console.asked.size());
        CHECK_MESSAGE((console.asked.front().value == &PC::ClientSettings::showInteractables), "[pvp-console-turned-on] that one");
        if (again == 1) console.asked.clear();
    }
    for (const std::string_view line : {"show_usables", "show_usables 0", "show_usables 2", "help", "no_such_name", ""}) {
        CAPTURE(line);
        console.Run(line);
        CHECK_MESSAGE(console.asked.empty(), "[pvp-console-turned-on]");
    }
    console.rights.checks = false;
    console.Run("show_usables 1");
    CHECK_MESSAGE(console.asked.empty(), "[pvp-console-turned-on] refused");
}

TEST_CASE("client: console: a value that is none, a name that is none and an empty line change nothing") {
    Console console;
    console.settings.showHitShapes = true;
    const PC::ClientSettings before = console.settings;
    for (const std::string_view line : {"show_hitboxes 2", "show_hitboxes on", "show_hitboxes 0 0"}) {
        CAPTURE(line);
        CHECK_MESSAGE(console.Run(line) == "show_hitboxes の値は 0 か 1 です", "[pvp-console-wrong-value]");
    }
    CHECK_MESSAGE(console.Run("show_hitbox 0").starts_with("ありません: show_hitbox"), "[pvp-console-unknown]");
    CHECK(console.settings == before);
    const std::string shown = console.log.View(100);
    console.Run("   ");
    CHECK_MESSAGE(console.log.View(100) == shown, "[pvp-console-empty]");
}

TEST_CASE("client: console: what needs to be allowed is not set while it is not, and is not shown though it was set before") {
    Console console;
    console.settings.developerMode = true;
    console.settings.showInteractables = true;
    CHECK(PC::ShowsCheck(console.settings, console.rights, &PC::ClientSettings::showInteractables));
    console.rights.checks = false;
    CHECK_MESSAGE(console.Run("show_hitboxes 1") == "show_hitboxes は、このゲームでは変えられません", "[pvp-console-not-allowed]");
    CHECK_MESSAGE(!console.settings.showHitShapes, "[pvp-console-not-allowed]");
    CHECK_MESSAGE(console.Run("show_hitboxes").starts_with("show_hitboxes = 0"), "[pvp-console-not-allowed] it is still printed");
    CHECK_MESSAGE(!PC::ShowsCheck(console.settings, console.rights, &PC::ClientSettings::showInteractables), "[pvp-console-not-shown]");
    console.settings.showHitShapes = true;
    CHECK_MESSAGE(!PC::ShowsCheck(console.settings, console.rights, &PC::ClientSettings::showHitShapes), "[pvp-console-not-shown]");
    // The others are the player's in any game.
    CHECK_MESSAGE(console.Run("show_performance 1") == "show_performance = 1", "[pvp-console-always]");
    CHECK_MESSAGE(console.settings.performanceOverlay, "[pvp-console-always]");
    CHECK_MESSAGE(console.Run("developer 0") == "developer = 0", "[pvp-console-always]");
}

TEST_CASE("client: console: help lists every name or one, clear empties the output") {
    Console console;
    console.Run("help");
    const std::string all = console.log.View(100);
    for (const PC::ConsoleCommand& command : console.registry.Commands()) {
        CHECK_MESSAGE(all.find("\n" + std::string(command.name) + "  -  ") != std::string::npos, "[pvp-console-help] " << command.name);
    }
    CHECK_MESSAGE(console.Run("help clear").starts_with("clear  -  "), "[pvp-console-help]");
    CHECK(console.Run("help nothing") == "ありません: nothing");
    console.Run("clear");
    CHECK_MESSAGE(console.log.View(100).empty(), "[pvp-console-clear]");
}

TEST_CASE("client: console: a command registered is run, helped with and completed, with nothing else told of it") {
    Console console;
    std::vector<std::string> given;
    console.registry.Add({"test_command", "what it does", [&given](const PC::ConsoleCall& call) {
        given.assign(call.arguments.begin(), call.arguments.end());
        call.settings.name = "by the command";
        call.log.Print("done");
    }});
    CHECK_MESSAGE(console.Run("TEST_command one two") == "done", "[pvp-console-registered]");
    CHECK_MESSAGE((given == std::vector<std::string>{"one", "two"}), "[pvp-console-registered] its arguments, without the name");
    CHECK_MESSAGE(console.settings.name == "by the command", "[pvp-console-registered] the settings are the page's");
    CHECK_MESSAGE(console.Run("help") == "test_command  -  what it does", "[pvp-console-registered]");
    CHECK_MESSAGE(console.Run("help test_command") == "test_command  -  what it does", "[pvp-console-registered]");
    CHECK_MESSAGE(PC::CompleteConsoleName(console.registry, "tes", console.log) == "test_command ", "[pvp-console-registered]");
}

TEST_CASE("client: console: a name is completed as far as the names agree") {
    Console console;
    CHECK_MESSAGE(PC::CompleteConsoleName(console.registry, "dev", console.log) == "developer ", "[pvp-console-complete-one]");
    CHECK(PC::CompleteConsoleName(console.registry, "SHOW_H", console.log) == "show_hitboxes ");
    CHECK(console.log.View(100).empty());
    CHECK_MESSAGE(PC::CompleteConsoleName(console.registry, "s", console.log) == "show_", "[pvp-console-complete-common]");
    CHECK_MESSAGE(console.log.View(100) == "  show_hitboxes\n  show_usables\n  show_performance", "[pvp-console-complete-common] and says which");
    for (const std::string_view text : {"", "x", "show_hitboxes 1"}) {
        CHECK_MESSAGE(PC::CompleteConsoleName(console.registry, text, console.log) == text, "[pvp-console-complete-none]");
    }
}

TEST_CASE("client: console: the line typed takes printable ASCII without its own key's characters, at its cursor") {
    PC::ConsoleLine line;
    line.Insert("a`b~\tc\nあd");
    CHECK_MESSAGE(line.Text() == "abcd", "[pvp-console-characters] " << line.Text());
    line.Left();
    line.Left();
    line.Insert("X");
    CHECK_MESSAGE(line.Shown() == "] abX|cd", "[pvp-console-cursor] " << line.Shown());
    CHECK_MESSAGE(line.Shown("ni") == "] abX[ni]|cd", "[pvp-console-composition] " << line.Shown("ni"));
    CHECK_MESSAGE(line.Text() == "abXcd", "[pvp-console-composition] shown only");
    line.Backspace();
    line.Delete();
    CHECK_MESSAGE(line.Shown() == "] ab|d", "[pvp-console-cursor] " << line.Shown());
    line.Home();
    line.Backspace();
    line.Left();
    CHECK(line.Shown() == "] |abd");
    line.End();
    line.Delete();
    line.Right();
    CHECK(line.Shown() == "] abd|");
    line.Insert(std::string(500, 'x'));
    CHECK_MESSAGE(line.Text().size() == PC::ConsoleLine::kLength, "[pvp-console-length]");
}

TEST_CASE("client: console: the lines run before come back in order, the oldest gone past the most kept") {
    PC::ConsoleHistory history;
    CHECK_FALSE(history.Previous().has_value());
    CHECK_FALSE(history.Next().has_value());
    history.Add("one");
    history.Add("two");
    history.Add("two");
    CHECK_MESSAGE(history.Previous() == "two", "[pvp-console-recall]");
    CHECK_MESSAGE(history.Previous() == "one", "[pvp-console-recall] one run again is kept once");
    CHECK_FALSE(history.Previous().has_value());
    CHECK(history.Next() == "two");
    CHECK_MESSAGE(history.Next() == "", "[pvp-console-recall] past the newest: an empty line");
    CHECK_FALSE(history.Next().has_value());
    for (std::size_t i = 0; i < PC::ConsoleHistory::kLines; ++i) history.Add("line " + std::to_string(i));
    std::string oldest;
    while (const auto line = history.Previous()) oldest = *line;
    CHECK_MESSAGE(oldest == "line 0", "[pvp-console-recall-limit]");
}

TEST_CASE("client: console: the output shows its newest rows, scrolls within what there is, and comes back as a line is printed") {
    PC::ConsoleLog log;
    log.Print("0");
    CHECK(log.View(3) == "0");
    log.Scroll(5, 3);
    CHECK_MESSAGE(log.View(3) == "0", "[pvp-console-scroll] nothing before it");
    for (int i = 1; i < 10; ++i) log.Print(std::to_string(i));
    CHECK_MESSAGE(log.View(3) == "7\n8\n9", "[pvp-console-view]");
    log.Scroll(2, 3);
    CHECK_MESSAGE(log.View(3) == "5\n6\n7", "[pvp-console-scroll]");
    log.Scroll(100, 3);
    CHECK_MESSAGE(log.View(3) == "0\n1\n2", "[pvp-console-scroll] to the oldest");
    log.Scroll(-1, 3);
    CHECK(log.View(3) == "1\n2\n3");
    log.Print("10");
    CHECK_MESSAGE(log.View(3) == "8\n9\n10", "[pvp-console-scroll-print]");
    log.Scroll(-5, 3);
    CHECK(log.View(3) == "8\n9\n10");
    for (std::size_t i = 0; i < PC::ConsoleLog::kLines; ++i) log.Print("more");
    CHECK_MESSAGE(log.View(1000).find("10") == std::string::npos, "[pvp-console-log-limit]");
}
