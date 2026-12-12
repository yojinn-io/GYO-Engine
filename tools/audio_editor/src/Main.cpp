#if GYO_AUDIO_EDITOR_GUI
#include "audio_editor/Gui.hpp"
#endif
#include "audio_editor/Editor.hpp"
#include "audio_editor/Operations.hpp"

#include "engine/os/Console.hpp"
#include "engine/shell/CommandLine.hpp"

#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace {

using namespace audio_editor;
namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
#if GYO_AUDIO_EDITOR_GUI
    "  gyo_audio_editor [<project.json> | <source.wav>]\n"
#endif
    "  gyo_audio_editor info <source.wav>\n"
    "  gyo_audio_editor convert <source.wav> --content <content root> --id <asset id>\n"
    "                            --path <content path> [--catalog <catalog>]\n"
    "  gyo_audio_editor --help\n"
    "\n"
#if GYO_AUDIO_EDITOR_GUI
    "Without a command the editor opens its window, with the project or source WAV given\n"
    "(a path ending in .json is a project). The commands below need no window.\n"
#endif
    "info prints a WAV's rate, sample format, channels, length and peak.\n"
    "convert writes the source as a clip the audio Module plays (48000 Hz PCM16, the\n"
    "same dither for the same id) at <content path> under the content root, and adds\n"
    "or updates its \"sound\" entry. An id already registered keeps its catalog and\n"
    "only its path changes; a new id goes to --catalog (a catalog content.json lists)\n"
    "or to the first one listed. Every other byte of the catalog stays as it was.\n"
    "The id takes a-z, 0-9, '.', '_' and '-'; the path ends in .wav. The source is\n"
    "only read.\n"
    "Exit status: 0 done, 2 usage, 3 a file could not be read or written,\n"
    "4 an invalid WAV, content root or registration.\n";

int ExitCode(const Error& error) {
    switch (error.code) {
    case ErrorCode::ReadFailed:
    case ErrorCode::WriteFailed: return 3;
    default: return 4;
    }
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
    auto arguments = GYO::Engine::Shell::ArgumentsFromCommandLine(*info, words);
    if (!arguments) return Usage(Base::Describe(arguments.error()));
    // The commands read and write files only: the editor they are given is never shown.
    Editor editor(PreviewPlayer(std::nullopt, nullptr));
    auto called = table.CallText(editor, operation, *arguments);
    if (!called) return Usage(Base::Describe(called.error()));
    if (!*called) return Fail(called->error());
    std::cout << (*called)->text;
    return 0;
}

int Run(const std::span<const std::string> arguments) {
#if GYO_AUDIO_EDITOR_GUI
    // No command, or one source or project: the window. The commands are dispatched before anything touches a window
    // or a device, so they run where there is no display.
    if (arguments.size() < 2) return RunEditorWindow({});
    if (arguments.size() == 2 && ClassifyPath(arguments[1]) != PathKind::Unknown) return RunEditorWindow(arguments[1]);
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
