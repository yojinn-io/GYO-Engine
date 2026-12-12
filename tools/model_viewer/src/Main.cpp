#if GYO_MODEL_VIEWER_GUI
#include "model_viewer/Gui.hpp"
#endif
#include "model_viewer/Files.hpp"
#include "model_viewer/Operations.hpp"
#include "model_viewer/Viewer.hpp"

#include "engine/os/Console.hpp"
#include "engine/shell/CommandLine.hpp"

#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace {

using namespace model_viewer;
namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
#if GYO_MODEL_VIEWER_GUI
    "  gyo_model_viewer [--content <content root>] [<document.model_events.json> | <model.fbx>]\n"
#endif
    "  gyo_model_viewer info <model.fbx>\n"
    "  gyo_model_viewer info <document.model_events.json> --content <content root>\n"
    "  gyo_model_viewer roundtrip <document.model_events.json> --content <content root>\n"
    "  gyo_model_viewer --help\n"
    "\n"
#if GYO_MODEL_VIEWER_GUI
    "Without a command the viewer opens its window, with the content root, document or\n"
    "model given. The commands below need no window.\n"
#endif
    "A document (gyo.model_events) holds the events of animation clips and the sounds\n"
    "they play; it names the model and sound files by paths relative to itself. The\n"
    "files are under a content root (the folder AssetBuilder's --content names), and\n"
    "a reference does not leave it.\n"
    "info describes a model (nodes, meshes, materials, clips), or a document (its clips\n"
    "checked against their models, its sounds, the files it names that are not there).\n"
    "roundtrip reads a document and writes it again in memory; it fails (4) when the\n"
    "text does not come back byte for byte. Files are only read.\n"
    "Exit status: 0 done, 2 usage, 3 a file could not be read or written,\n"
    "4 an invalid document, model or path.\n";

int ExitCode(const Error& error) {
    switch (error.code) {
    case ErrorCode::ReadFailed:
    case ErrorCode::WriteFailed: return 3;
    case ErrorCode::InvalidDocument:
    case ErrorCode::InvalidModel:
    case ErrorCode::InvalidSound:
    case ErrorCode::InvalidReference:
    case ErrorCode::ChangedOnDisk:
    case ErrorCode::UnknownFileKind: return 4;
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
    // The commands read files only: the viewer they are given is never shown.
    Viewer viewer{PreviewSounds(std::nullopt)};
    auto called = table.CallText(viewer, operation, *arguments);
    if (!called) return Usage(Base::Describe(called.error()));
    if (!*called) return Fail(called->error());
    std::cout << (*called)->text;
    return 0;
}

#if GYO_MODEL_VIEWER_GUI
struct WindowArguments final {
    std::string contentRoot;
    std::string file;
};

// The window's words, "[--content <root>] [<document or model>]"; nullopt for anything else (a command).
std::optional<WindowArguments> WindowWords(std::span<const std::string> words) {
    WindowArguments window;
    if (words.size() >= 2 && words[0] == "--content") {
        window.contentRoot = words[1];
        words = words.subspan(2);
    }
    if (words.size() > 1) return std::nullopt;
    if (words.size() == 1) {
        if (ClassifyPath(words[0]) == PathKind::Unknown) return std::nullopt;
        window.file = words[0];
    }
    return window;
}
#endif

int Run(const std::span<const std::string> arguments) {
#if GYO_MODEL_VIEWER_GUI
    // No command: the window, with "--content <root>" and one document or model when given. The commands are
    // dispatched before anything touches a window or a device, so they run where there is no display.
    if (const auto window = WindowWords(arguments.subspan(1))) return RunViewerWindow(window->contentRoot, window->file);
#endif
    if (arguments.size() < 2) return Usage("no command");
    const std::string_view command = arguments[1];
    if (command == "--help") {
        std::cout << kHelp;
        return 0;
    }
    if (const std::string_view operation = OperationForCommand(command); !operation.empty()) {
        return Command(operation, arguments.subspan(2));
    }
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
