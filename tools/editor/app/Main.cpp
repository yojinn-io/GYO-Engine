#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/level/Operations.hpp"

#include "engine/base/Error.hpp"
#include "engine/os/Console.hpp"
#include "engine/os/Files.hpp"

#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace {

namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
    "  gyo_editor info <game folder>\n"
    "  gyo_editor --help\n"
    "\n"
    "A game folder is one with editor/description.json, which the game's program writes.\n"
    "info lists the game's maps, what can be placed in them, what a reference can name\n"
    "and what could not be read, and says whether the game is built.\n"
    "\n"
    "On a map, by its id; what a command changes it saves:\n";
constexpr std::string_view kHelpEnd =
    "\n"
    "A map is saved into the game's file when the game has read it and found nothing wrong.\n"
    "Anything else is kept as a draft in your user folder; the next command goes on from it.\n"
    "Exit status: 0 done, 2 usage, 3 the game or the map cannot be opened, 4 it cannot be\n"
    "done or written, 5 the game did not take it (errors, or a draft).\n";

void PrintHelp(std::ostream& out) {
    out << kHelp << editor::level::CommandsHelp() << kHelpEnd;
}

int Usage(const std::string_view message) {
    std::cerr << "error: " << message << "\n\n";
    PrintHelp(std::cerr);
    return 2;
}

int Info(const std::string& folder) {
    const auto project = editor::OpenProject(folder);
    if (!project) {
        std::cerr << "error: " << Base::Describe(project.error()) << '\n';
        return 3;
    }
    const editor::Description& description = project->description;
    std::cout << description.title << " (" << description.product << ")\ncontent " << project->content << '\n';
    for (const editor::MapEntry& map : project->maps) {
        std::cout << "map " << map.id << ' ' << map.scene.value_or("(no scene)") << '\n';
    }
    for (const editor::Kind& kind : description.kinds) {
        std::cout << "kind " << kind.kind << " \"" << kind.label.In(editor::Language::English) << "\" from " << kind.firstId << '\n';
    }
    for (const auto& [name, ids] : project->lists) std::cout << "list " << name << ' ' << ids.size() << '\n';
    for (const editor::Problem& problem : project->problems) {
        std::cout << "problem " << problem.Message(editor::Words::Foundation(), editor::Language::English);
        if (!problem.detail.empty()) std::cout << ": " << problem.detail;
        std::cout << '\n';
    }
    const auto build = editor::FindBuild(project->folder, description.product);
    std::cout << "build " << (build ? build->directory : Base::Describe(build.error())) << '\n';
    return 0;
}

int Run(const std::span<const std::string> arguments) {
    if (arguments.size() == 2 && arguments[1] == "--help") {
        PrintHelp(std::cout);
        return 0;
    }
    if (arguments.size() == 3 && arguments[1] == "info") return Info(arguments[2]);
    if (arguments.size() >= 2 && editor::level::Operations().Find(arguments[1]) != nullptr) {
        const auto user = GYO::Engine::OS::Files::UserDataDirectory("GYO", "editor");
        if (!user) {
            std::cerr << "error: " << Base::Describe(user.error()) << '\n';
            return 3;
        }
        return editor::level::RunCommand(arguments.subspan(1), *user, std::cout, std::cerr);
    }
    return Usage(arguments.size() < 2 ? "no command" : "not a command of the editor");
}

} // namespace

int main(int argc, char* argv[]) {
    namespace Console = GYO::Engine::OS::Console;
    const auto output = Console::Utf8ConsoleOutput::Enable();
    auto arguments = Console::CommandLineUtf8(argc, argv);
    if (!arguments) {
        std::cerr << "error: " << Base::Describe(arguments.error()) << '\n';
        return 2;
    }
    return Run(*arguments);
}
