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
    "  gyo_model_viewer [<document.model_events.json> | <model.fbx>]\n"
#endif
    "  gyo_model_viewer info <document.model_events.json | model.fbx>\n"
    "  gyo_model_viewer roundtrip <document.model_events.json>\n"
    "  gyo_model_viewer --help\n"
    "\n"
#if GYO_MODEL_VIEWER_GUI
    "Without a command the viewer opens its window, with the document or model given.\n"
    "The commands below need no window.\n"
#endif
    "A document (gyo.model_events) holds the events of animation clips and the sounds\n"
    "they play; it names the model and sound files by paths relative to itself.\n"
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

int Run(const std::span<const std::string> arguments) {
#if GYO_MODEL_VIEWER_GUI
    // No command, or one document or model: the window. The commands are dispatched before anything touches a window
    // or a device, so they run where there is no display.
    if (arguments.size() < 2) return RunViewerWindow({});
    if (arguments.size() == 2 && ClassifyPath(arguments[1]) != PathKind::Unknown) return RunViewerWindow(arguments[1]);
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
