#include "editor/assets/Operations.hpp"
#include "editor/data/Operations.hpp"
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Settings.hpp"
#include "editor/level/MapCommands.hpp"
#include "editor/level/Operations.hpp"

#include "engine/base/Error.hpp"
#include "engine/os/Console.hpp"
#include "engine/os/Files.hpp"

#ifdef GYO_EDITOR_GUI
#include "Plan.hpp"
#include "gui/EditorWindow.hpp"
#endif

#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace {

namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
    "  gyo_editor                      the window, with the game opened last\n"
    "  gyo_editor open <game folder>   the window, with this game\n"
    "  gyo_editor info <game folder>\n"
    "  gyo_editor --help\n"
    "\n"
    "A game folder is one with editor/description.json, which the game's program writes.\n"
    "info lists the game's maps, what can be placed in them, what a reference can name\n"
    "and what could not be read, and says whether the game is built.\n"
    "\n"
    "On the game's data, on a map by its id, and on the assets; what a command changes it saves:\n";
constexpr std::string_view kHelpEnd =
    "\n"
    "A file is saved into the game's own when the game has read it and found nothing wrong.\n"
    "Anything else is kept as a draft, in _editor/drafts of the game's content folder; the next\n"
    "command goes on from it.\n"
    "An asset is no draft, nor is a new map: it goes in at once, or not at all.\n"
    "Exit status: 0 done, 1 the window did not start or stopped, 2 usage, 3 the game or the\n"
    "map cannot be opened, 4 it cannot be done or written, 5 the game did not take it\n"
    "(errors, or a draft).\n";

void PrintHelp(std::ostream& out) {
    out << kHelp << editor::data::CommandsHelp() << editor::level::CommandsHelp() << editor::level::MapCommandsHelp() << editor::assets::CommandsHelp() << kHelpEnd;
}

int Usage(const std::string_view message) {
    std::cerr << "error: " << message << "\n\n";
    PrintHelp(std::cerr);
    return 2;
}

// Where the settings and the backups are.
std::optional<std::string> UserFolder() {
    auto folder = GYO::Engine::OS::Files::UserDataDirectory("GYO", "editor");
    if (folder) return std::move(*folder);
    std::cerr << "error: " << Base::Describe(folder.error()) << '\n';
    return std::nullopt;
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
    const auto user = UserFolder();
    if (!user) return 3;
    const auto build = editor::BuildToAsk(*project, editor::Workspace(*user, description.product, project->folder, project->content));
    std::cout << "build " << (build ? build->directory : Base::Describe(build.error())) << '\n';
    return 0;
}

int Window([[maybe_unused]] const std::string& game) {
#ifdef GYO_EDITOR_GUI
    const auto user = UserFolder();
    return user ? editor::app::RunEditorWindow({*user, game}) : 3;
#else
    return Usage("this build of the editor has no window");
#endif
}

int Run(const std::span<const std::string> arguments) {
    if (arguments.size() == 1) return Window({});
    if (arguments.size() == 3 && arguments[1] == "open") return Window(arguments[2]);
    if (arguments.size() == 2 && arguments[1] == "--help") {
        PrintHelp(std::cout);
        return 0;
    }
    if (arguments.size() == 3 && arguments[1] == "info") return Info(arguments[2]);
    if (arguments.size() >= 2 && editor::level::Operations().Find(arguments[1]) != nullptr) {
        const auto user = UserFolder();
        if (!user) return 3;
        return editor::level::RunCommand(arguments.subspan(1), *user, &editor::app::PlanChecked, std::cout, std::cerr);
    }
    if (arguments.size() >= 2 && editor::level::MapOperations().Find(arguments[1]) != nullptr) {
        const auto user = UserFolder();
        if (!user) return 3;
        return editor::level::RunMapCommand(arguments.subspan(1), *user, std::cout, std::cerr);
    }
    if (arguments.size() >= 2 && editor::data::Operations().Find(arguments[1]) != nullptr) {
        const auto user = UserFolder();
        if (!user) return 3;
        return editor::data::RunCommand(arguments.subspan(1), *user, &editor::app::PlanChecked, std::cout, std::cerr);
    }
    if (arguments.size() >= 2 && editor::assets::Operations().Find(arguments[1]) != nullptr) {
        const auto user = UserFolder();
        if (!user) return 3;
        return editor::assets::RunCommand(arguments.subspan(1), *user, std::cout, std::cerr);
    }
    return Usage("not a command of the editor");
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
