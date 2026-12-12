#include "audio_editor/Operations.hpp"

#include "audio_editor/Edit.hpp"
#include "audio_editor/SoundExport.hpp"
#include "audio_editor/Wav.hpp"

#include "FileAccess.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include <array>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>

namespace audio_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Effect;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

using Shell::Optional;
using Shell::Positional;
using Shell::Required;

std::string Fixed3(const double value) {
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), "%.3f", value);
    return text.data();
}

// The reply: the text, and the members write writes into the data object.
template <class Write>
Reply Answer(std::string text, Write&& write) {
    auto data = Shell::ObjectText(std::forward<Write>(write));
    if (!data) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the reply's data could not be written",
                                     Base::Describe(data.error())));
    }
    return Shell::Reply{.text = std::move(text), .data = std::move(data).value()};
}

void WriteReport(Json::Writer& writer, const ExportReport& report) {
    writer.Key("output_path");
    writer.String(report.outputPath);
    writer.Key("source_rate");
    writer.Uint(report.sourceRate);
    writer.Key("source_bits");
    writer.Uint(report.sourceBits);
    writer.Key("channels");
    writer.Uint(report.channels);
    writer.Key("output_rate");
    writer.Uint(report.outputRate);
    writer.Key("frames");
    writer.Uint(report.frames);
    writer.Key("saturated");
    writer.Uint(report.saturated);
}

} // namespace

// The handlers, named apart from the core's functions of the same name.
namespace handlers {
namespace {

// ---- the command line's commands

Reply Info(Editor&, const Shell::Arguments& arguments) {
    const std::string path(arguments.String("source"));
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto decoded = DecodeWav(*bytes);
    if (!decoded) {
        Error error = std::move(decoded).error();
        error.detail = path + (error.detail.empty() ? "" : ": " + error.detail);
        return Base::Err(std::move(error));
    }
    const DecodedWav& wav = *decoded;
    const double seconds = static_cast<double>(wav.Frames()) / wav.sampleRate;
    const double peak = Peak(wav);
    const char* format = wav.format == SampleFormat::Float ? "float" : "integer";
    std::string text = path + ": " + std::to_string(wav.sampleRate) + " Hz, " + std::to_string(wav.bits) + "-bit " +
                       format + ", " + std::to_string(wav.planes.size()) + " ch, " + std::to_string(wav.Frames()) +
                       " frames (" + Fixed3(seconds) + " s), peak " + Fixed3(peak) + "\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("sample_rate");
        writer.Uint(wav.sampleRate);
        writer.Key("format");
        writer.String(format);
        writer.Key("bits");
        writer.Uint(wav.bits);
        writer.Key("channels");
        writer.Uint(wav.planes.size());
        writer.Key("frames");
        writer.Uint(wav.Frames());
        writer.Key("seconds");
        writer.Double(seconds);
        writer.Key("peak");
        writer.Double(peak);
    });
}

Reply Convert(Editor&, const Shell::Arguments& arguments) {
    ExportRequest request;
    request.sourcePath = arguments.String("source");
    request.outputPath = arguments.String("output");
    auto exported = ExportSound(request);
    if (!exported) return Base::Err(std::move(exported).error());
    const ExportReport& report = *exported;
    std::string text = request.sourcePath + " -> " + report.outputPath + ": " + std::to_string(report.sourceRate) +
                       " Hz " + std::to_string(report.sourceBits) + "-bit " + std::to_string(report.channels) +
                       " ch -> " + std::to_string(report.outputRate) + " Hz 16-bit, " + std::to_string(report.frames) +
                       " frames, saturated " + std::to_string(report.saturated) + "\n";
    return Answer(std::move(text), [&](Json::Writer& writer) { WriteReport(writer, report); });
}

// ---- the editor

Reply Open(Editor& editor, const Shell::Arguments& arguments) {
    auto opened = editor.Open(std::string(arguments.String("path")));
    if (!opened) return Base::Err(std::move(opened).error());
    return Answer(std::move(opened).value(), [&](Json::Writer& writer) {
        writer.Key("source_open");
        writer.Bool(editor.Source().has_value());
    });
}

Reply SaveProject(Editor& editor, const Shell::Arguments& arguments) {
    const std::string path(arguments.String("path"));
    if (auto saved = editor.SaveProjectTo(path); !saved) return Base::Err(std::move(saved).error());
    return Answer("Saved project " + path, [](Json::Writer&) {});
}

Reply Export(Editor& editor, const Shell::Arguments& arguments) {
    // A path given becomes the project's output once the clip is written there; a failed export keeps the old one.
    std::optional<std::string> previous;
    if (arguments.Has("path")) {
        previous = editor.Project().request.outputPath;
        editor.SetOutput(std::string(arguments.String("path")));
    }
    auto exported = editor.Export();
    if (!exported) {
        if (previous) editor.SetOutput(std::move(*previous));
        return Base::Err(std::move(exported).error());
    }
    const ExportReport& report = *exported;
    return Answer("Wrote " + report.outputPath + ": " + std::to_string(report.frames) + " frames, saturated " +
                      std::to_string(report.saturated) + ". AssetBuilder's import brings it into a game's content.",
                  [&](Json::Writer& writer) { WriteReport(writer, report); });
}

Reply SetTrim(Editor& editor, const Shell::Arguments& arguments) {
    if (auto trimmed = editor.SetTrim(static_cast<std::uint64_t>(arguments.Integer("start")),
                                      static_cast<std::uint64_t>(arguments.Integer("end")));
        !trimmed) {
        return Base::Err(std::move(trimmed).error());
    }
    return Answer("Trim " + std::to_string(editor.TrimStart()) + ".." + std::to_string(editor.TrimEnd()),
                  [&](Json::Writer& writer) {
                      writer.Key("start");
                      writer.Uint(editor.TrimStart());
                      writer.Key("end");
                      writer.Uint(editor.TrimEnd());
                  });
}

Reply SetGain(Editor& editor, const Shell::Arguments& arguments) {
    if (auto set = editor.SetGain(arguments.Number("gain_db")); !set) return Base::Err(std::move(set).error());
    const double gain = editor.Project().request.settings.gainDb;
    return Answer("Gain " + Fixed3(gain) + " dB", [&](Json::Writer& writer) {
        writer.Key("gain_db");
        writer.Double(gain);
    });
}

Reply Inspect(Editor& editor, const Shell::Arguments&) {
    const ExportRequest& request = editor.Project().request;
    const auto& source = editor.Source();
    std::string text = "Source " + (request.sourcePath.empty() ? std::string("(none)") : request.sourcePath) +
                       (source ? ", " + std::to_string(source->Frames()) + " frames" : std::string(", not open")) +
                       "; trim " + std::to_string(editor.TrimStart()) + ".." + std::to_string(editor.TrimEnd()) +
                       "; gain " + Fixed3(request.settings.gainDb) + " dB" + (editor.Unsaved() ? "; unsaved" : "");
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("project_path");
        writer.String(editor.ProjectPath());
        writer.Key("source_path");
        writer.String(request.sourcePath);
        writer.Key("source_open");
        writer.Bool(source.has_value());
        writer.Key("frames");
        writer.Uint(source ? source->Frames() : 0);
        writer.Key("output_path");
        writer.String(request.outputPath);
        writer.Key("trim_start");
        writer.Uint(editor.TrimStart());
        writer.Key("trim_end");
        writer.Uint(editor.TrimEnd());
        writer.Key("gain_db");
        writer.Double(request.settings.gainDb);
        writer.Key("unsaved");
        writer.Bool(editor.Unsaved());
    });
}

} // namespace
} // namespace handlers

void AddOperations(OperationTable& table) {
    table.Add({.name = "audio.info",
               .description = "Read a WAV: its rate, sample format, channels, length and peak.",
               .parameters = {Positional("source", "The WAV to read")},
               .effect = Effect::ReadOnly},
              &handlers::Info);
    table.Add({.name = "audio.convert",
               .description = "Write a WAV as a clip the audio Module plays (48000 Hz PCM16) to a file.",
               .parameters = {Positional("source", "The WAV to convert; only read"),
                              Required("output", ValueShape::String(), "The clip's file")},
               .effect = Effect::WritesOutside},
              &handlers::Convert);
    table.Add({.name = "audio.open",
               .description = "Open a project (.json) or a source WAV (.wav, .wave).",
               .parameters = {Required("path", ValueShape::String(), "The project or WAV")},
               .effect = Effect::ChangesState},
              &handlers::Open);
    table.Add({.name = "audio.save_project",
               .description = "Save the project to a file; it is then the saved one.",
               .parameters = {Required("path", ValueShape::String(), "The project file")},
               .effect = Effect::WritesOutside},
              &handlers::SaveProject);
    table.Add({.name = "audio.export",
               .description = "Write the project's clip to its output file.",
               .parameters = {Optional("path", ValueShape::String(), "The output file (default: the project's)")},
               .effect = Effect::WritesOutside},
              &handlers::Export);
    table.Add({.name = "audio.set_trim",
               .description = "Keep the source's frames from start to end (end at most the source's frames).",
               .parameters = {Required("start", ValueShape::Integer(0), "The first frame kept"),
                              Required("end", ValueShape::Integer(0), "One past the last frame kept")},
               .effect = Effect::ChangesState},
              &handlers::SetTrim);
    table.Add({.name = "audio.set_gain",
               .description = "Set the gain applied before resampling.",
               .parameters = {Required("gain_db", ValueShape::Number(kMinGainDb, kMaxGainDb), "The gain in dB")},
               .effect = Effect::ChangesState},
              &handlers::SetGain);
    table.Add({.name = "audio.inspect",
               .description = "The project: source, output, trim, gain and whether it is unsaved.",
               .parameters = {},
               .effect = Effect::ReadOnly},
              &handlers::Inspect);
}

OperationTable MakeOperationTable() {
    OperationTable table;
    AddOperations(table);
    return table;
}

std::string_view OperationForDialog(const DialogPurpose purpose) {
    switch (purpose) {
    case DialogPurpose::OpenSource:
    case DialogPurpose::OpenProject: return "audio.open";
    case DialogPurpose::SaveProject: return "audio.save_project";
    case DialogPurpose::Output: return "audio.export";
    }
    return "audio.open";
}

std::string_view OperationForCommand(const std::string_view command) {
    if (command == "info") return "audio.info";
    if (command == "convert") return "audio.convert";
    return {};
}

} // namespace audio_editor
