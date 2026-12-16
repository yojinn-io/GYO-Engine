#if GYO_UI_EDITOR_GUI
#include "ui_editor/Gui.hpp"
#endif
#include "ui_editor/Editor.hpp"
#include "ui_editor/Operations.hpp"

#include "FileAccess.hpp"

#include "engine/json/Document.hpp"
#include "engine/os/Console.hpp"
#include "engine/shell/CommandLine.hpp"

#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace {

using namespace ui_editor;
namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
#if GYO_UI_EDITOR_GUI
    "  gyo_ui_editor [<document.ui_source.json> | <game.gyo.ui>]\n"
#endif
    "  gyo_ui_editor info <document.ui_source.json | game.gyo.ui>\n"
    "  gyo_ui_editor validate <document.ui_source.json | game.gyo.ui>\n"
    "  gyo_ui_editor roundtrip <document.ui_source.json>\n"
    "  gyo_ui_editor --help\n"
    "\n"
#if GYO_UI_EDITOR_GUI
    "Without a command the editor opens its window, with the document or game's gyo.ui\n"
    "given. The commands below need no window.\n"
#endif
    "A document (gyo.ui_source) holds a game's screens: a gyo.ui document whose fonts\n"
    "and images are named by paths relative to the document's folder. Whether they\n"
    "are content the game can load is AssetBuilder's to check. A game's gyo.ui is\n"
    "told by its schema member; the editor imports it and saves it as a document.\n"
    "info describes a document or a game's gyo.ui (fonts, canvases, elements, broken\n"
    "references, files not there). validate checks it as the editor opens it (the\n"
    "outer object, the gyo.ui document by the ui Module's codec, its paths).\n"
    "roundtrip reads a document and writes it again in memory; it fails (4) when the\n"
    "text does not come back byte for byte. Files are only read.\n"
    "Exit status: 0 done, 2 usage, 3 a file could not be read or written,\n"
    "4 an invalid document or path.\n";

int ExitCode(const Error& error) {
    switch (error.code) {
    case ErrorCode::ReadFailed:
    case ErrorCode::WriteFailed: return 3;
    case ErrorCode::InvalidDocument:
    case ErrorCode::InvalidReference:
    case ErrorCode::ChangedOnDisk:
    case ErrorCode::UnknownElement:
    case ErrorCode::InvalidValue: return 4;
    }
    return 4;
}

int Fail(const Error& error) {
    std::cerr << "error: " << Base::Describe(error) << '\n';
    return ExitCode(error);
}

int Usage(const std::string_view message) {
    std::cerr << "error: " << message << "\n\n" << kHelp;
    return 2;
}

// A command: its words through the operation's parameters, then the call. Usage (2) when the words do not fit; the
// operation's own error by ExitCode; its text on stdout.
int Command(const std::string_view operation, const std::span<const std::string> words) {
    const OperationTable table = MakeOperationTable();
    const GYO::Engine::Shell::OperationInfo* info = table.Find(operation);
    if (info == nullptr) return Usage("no such command");
    auto arguments = GYO::Engine::Shell::ArgumentsFromCommandLine(*info, words);
    if (!arguments) return Usage(Base::Describe(arguments.error()));
    // The commands read files only: the editor they are given is never shown.
    Editor editor;
    auto called = table.CallText(editor, operation, *arguments);
    if (!called) return Usage(Base::Describe(called.error()));
    if (!*called) return Fail(called->error());
    std::cout << (*called)->text;
    return 0;
}

#if GYO_UI_EDITOR_GUI
// The window's words, read as an operation's (the commands' parser): a document or a game's gyo.ui, or nothing.
// Usage (2) when they do not fit.
int Window(const std::span<const std::string> words) {
    namespace Shell = GYO::Engine::Shell;
    namespace Json = GYO::Engine::Json;
    Shell::Parameter file = Shell::Positional(std::string(key::kFile), "The document or the game's gyo.ui to open");
    file.required = false;
    const Shell::OperationInfo info{
        .name = "window",
        .description = "The editor's window.",
        .parameters = {std::move(file)}};
    auto text = Shell::ArgumentsFromCommandLine(info, words);
    if (!text) return Usage(Base::Describe(text.error()));
    const auto document = Json::Parse(*text);
    if (!document) return Usage(Base::Describe(document.error()));
    const auto member = [&](const std::string_view name) -> std::string {
        const auto object = document->Root().AsObject();
        if (!object) return {};
        const auto value = object->Find(name);
        if (!value) return {};
        const auto string = value->AsString();
        return string ? std::string(*string) : std::string();
    };
    const std::string path = member(key::kFile);
    // Both a document and a game's gyo.ui are JSON files; which one it is, is told by its schema when it is opened.
    if (!path.empty() && !ui_editor::detail::EndsWith(path, ".json")) return Usage("unknown command or file " + path);
    return RunEditorWindow(path);
}
#endif

int Run(const std::span<const std::string> arguments) {
    const std::string_view command = arguments.size() < 2 ? std::string_view() : std::string_view(arguments[1]);
    if (command == "--help") {
        std::cout << kHelp;
        return 0;
    }
    if (const std::string_view operation = OperationForCommand(command); !operation.empty()) {
        return Command(operation, arguments.subspan(2));
    }
#if GYO_UI_EDITOR_GUI
    // No command: the window. The commands are dispatched before anything touches a window or a device, so they run
    // where there is no display.
    return Window(arguments.subspan(1));
#else
    if (command.empty()) return Usage("no command");
    return Usage("unknown command " + std::string(command));
#endif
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
