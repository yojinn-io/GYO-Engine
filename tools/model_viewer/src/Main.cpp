#if GYO_MODEL_VIEWER_GUI
#include "model_viewer/Gui.hpp"
#endif
#include "model_viewer/Files.hpp"
#include "model_viewer/Operations.hpp"
#include "model_viewer/Viewer.hpp"

#include "engine/json/Document.hpp"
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
// The window's words, read as an operation's (the commands' parser): a document or model, and --content, the content
// root it is under. Usage (2) when they do not fit; a file needs its content root.
int Window(const std::span<const std::string> words) {
    namespace Shell = GYO::Engine::Shell;
    namespace Json = GYO::Engine::Json;
    Shell::Parameter file = Shell::Positional(std::string(key::kFile), "The document or model to open");
    file.required = false;
    const Shell::OperationInfo info{
        .name = "window",
        .description = "The viewer's window.",
        .parameters = {std::move(file), Shell::Optional(std::string(key::kContent), Shell::ValueShape::String(),
                                                        "The content root the files are under")}};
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
    const std::string contentRoot = member(key::kContent);
    if (!path.empty() && ClassifyPath(path) == PathKind::Unknown) return Usage("unknown command or file " + path);
    if (!path.empty() && contentRoot.empty()) return Usage("a document or model is opened under --content <content root>");
    return RunViewerWindow(contentRoot, path);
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
#if GYO_MODEL_VIEWER_GUI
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
