#include "audio_editor/SoundExport.hpp"
#if GYO_AUDIO_EDITOR_GUI
#include "audio_editor/Gui.hpp"
#endif
#include "audio_editor/Wav.hpp"

#include "FileAccess.hpp"

#include "engine/os/Console.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <iostream>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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

int Info(const std::string& path) {
    const auto bytes = detail::ReadFile(path);
    if (!bytes) return Fail(bytes.error());
    const auto decoded = DecodeWav(*bytes);
    if (!decoded) {
        std::cerr << path << ": ";
        return Fail(decoded.error());
    }
    double peak = 0.0;
    for (const auto& plane : decoded->planes) {
        for (const double sample : plane) peak = std::max(peak, sample < 0 ? -sample : sample);
    }
    std::array<char, 64> seconds{};
    std::snprintf(seconds.data(), seconds.size(), "%.3f", static_cast<double>(decoded->Frames()) / decoded->sampleRate);
    std::array<char, 32> peakText{};
    std::snprintf(peakText.data(), peakText.size(), "%.3f", peak);
    std::cout << path << ": " << decoded->sampleRate << " Hz, " << decoded->bits << "-bit "
              << (decoded->format == SampleFormat::Float ? "float" : "integer") << ", " << decoded->planes.size() << " ch, "
              << decoded->Frames() << " frames (" << seconds.data() << " s), peak " << peakText.data() << '\n';
    return 0;
}

// The arguments after "convert".
int Convert(const std::span<const std::string> arguments) {
    std::optional<std::string> source;
    std::map<std::string, std::optional<std::string>, std::less<>> options{
        {"--content", {}}, {"--id", {}}, {"--path", {}}, {"--catalog", {}}};
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string& argument = arguments[index];
        const auto option = options.find(argument);
        if (option != options.end()) {
            if (index + 1 >= arguments.size() || option->second || arguments[index + 1].starts_with("--")) {
                return Usage(argument + " needs one value");
            }
            option->second = arguments[++index];
        } else if (!source && !argument.starts_with("--")) {
            source = argument;
        } else {
            return Usage("unexpected argument " + argument);
        }
    }
    if (!source) return Usage("convert needs a source WAV");
    for (const std::string_view required : {"--content", "--id", "--path"}) {
        if (!options.find(required)->second) return Usage("convert needs " + std::string(required));
    }
    ExportRequest request;
    request.sourcePath = *source;
    request.contentRoot = *options["--content"];
    request.id = *options["--id"];
    request.path = *options["--path"];
    request.catalog = options["--catalog"];
    const auto exported = ExportSound(request);
    if (!exported) return Fail(exported.error());
    std::cout << request.sourcePath << " -> " << exported->outputPath << ": " << exported->sourceRate << " Hz "
              << exported->sourceBits << "-bit " << exported->channels << " ch -> " << exported->outputRate
              << " Hz 16-bit, " << exported->frames << " frames, saturated " << exported->saturated << '\n';
    std::cout << (exported->added ? "added " : "updated ") << request.id << " in " << exported->catalog << '\n';
    if (exported->previousPath) {
        std::cout << "warning: " << *exported->previousPath
                  << " is no longer registered; remove it if nothing else uses it\n";
    }
    return 0;
}

#if GYO_AUDIO_EDITOR_GUI
// A file the window opens: a source WAV or a project, by its extension in any case.
bool OpensInWindow(const std::string_view argument) {
    const std::size_t dot = argument.rfind('.');
    if (dot == std::string_view::npos) return false;
    std::string extension(argument.substr(dot + 1));
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](const unsigned char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c); });
    return extension == "wav" || extension == "wave" || extension == "json";
}
#endif

int Run(const std::span<const std::string> arguments) {
#if GYO_AUDIO_EDITOR_GUI
    // No command, or one source or project: the window. The commands are dispatched before anything touches a window
    // or a device, so they run where there is no display.
    if (arguments.size() < 2) return RunEditorWindow({});
    if (arguments.size() == 2 && OpensInWindow(arguments[1])) return RunEditorWindow(arguments[1]);
#endif
    if (arguments.size() < 2) return Usage("no command");
    const std::string_view command = arguments[1];
    if (command == "--help") {
        std::cout << kHelp;
        return 0;
    }
    if (command == "info") {
        if (arguments.size() != 3) return Usage("info needs one source WAV");
        return Info(arguments[2]);
    }
    if (command == "convert") return Convert(arguments.subspan(2));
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
