#include "ui_editor/Editor.hpp"
#include "ui_editor/Operations.hpp"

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
    "  gyo_ui_editor info <document.ui_source.json | game.gyo.ui>\n"
    "  gyo_ui_editor validate <document.ui_source.json | game.gyo.ui>\n"
    "  gyo_ui_editor roundtrip <document.ui_source.json>\n"
    "  gyo_ui_editor --help\n"
    "\n"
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

int Run(const std::span<const std::string> arguments) {
    const std::string_view command = arguments.size() < 2 ? std::string_view() : std::string_view(arguments[1]);
    if (command == "--help") {
        std::cout << kHelp;
        return 0;
    }
    if (const std::string_view operation = OperationForCommand(command); !operation.empty()) {
        return Command(operation, arguments.subspan(2));
    }
    // The gui variant opens its window here; this build has none, so a command is needed.
    if (command.empty()) return Usage("no command");
    return Usage("unknown command " + std::string(command));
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
