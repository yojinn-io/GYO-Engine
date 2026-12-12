#include "audio_editor/Operations.hpp"

#include "audio_editor/Edit.hpp"
#include "audio_editor/SoundExport.hpp"
#include "audio_editor/Wav.hpp"

#include "FileAccess.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"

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

Shell::Parameter Required(std::string name, ValueShape shape, std::string description) {
    return {.name = std::move(name), .shape = std::move(shape), .description = std::move(description),
            .required = true, .positional = false};
}

Shell::Parameter Optional(std::string name, ValueShape shape, std::string description) {
    return {.name = std::move(name), .shape = std::move(shape), .description = std::move(description),
            .required = false, .positional = false};
}

Shell::Parameter Positional(std::string name, std::string description) {
    return {.name = std::move(name), .shape = ValueShape::String(), .description = std::move(description),
            .required = true, .positional = true};
}

std::string Fixed3(const double value) {
    std::array<char, 64> text{};
    std::snprintf(text.data(), text.size(), "%.3f", value);
    return text.data();
}

// The reply: the text, and the members write writes into the data object.
template <class Write>
Reply Answer(std::string text, Write&& write) {
    std::string data;
    Json::Writer writer(data);
    writer.BeginObject();
    std::forward<Write>(write)(writer);
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the reply's data could not be written",
                                     Base::CauseDetail(finished.error())));
    }
    return Shell::Reply{.text = std::move(text), .data = std::move(data)};
}

void OptionalString(Json::Writer& writer, const std::string_view key, const std::optional<std::string>& value) {
    writer.Key(key);
    if (value) {
        writer.String(*value);
    } else {
        writer.Null();
    }
}

void WriteReport(Json::Writer& writer, const ExportReport& report) {
    writer.Key("output_path");
    writer.String(report.outputPath);
    writer.Key("catalog");
    writer.String(report.catalog);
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
    writer.Key("added");
    writer.Bool(report.added);
    OptionalString(writer, "previous_path", report.previousPath);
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
    request.contentRoot = arguments.String("content");
    request.id = arguments.String("id");
    request.path = arguments.String("path");
    if (arguments.Has("catalog")) request.catalog = std::string(arguments.String("catalog"));
    auto exported = ExportSound(request);
    if (!exported) return Base::Err(std::move(exported).error());
    const ExportReport& report = *exported;
    std::string text = request.sourcePath + " -> " + report.outputPath + ": " + std::to_string(report.sourceRate) +
                       " Hz " + std::to_string(report.sourceBits) + "-bit " + std::to_string(report.channels) +
                       " ch -> " + std::to_string(report.outputRate) + " Hz 16-bit, " + std::to_string(report.frames) +
                       " frames, saturated " + std::to_string(report.saturated) + "\n";
    text += std::string(report.added ? "added " : "updated ") + request.id + " in " + report.catalog + "\n";
    if (report.previousPath) {
        text += "warning: " + *report.previousPath + " is no longer registered; remove it if nothing else uses it\n";
    }
    return Answer(std::move(text), [&](Json::Writer& writer) { WriteReport(writer, report); });
}

// ---- the editor

Reply Open(Editor& editor, const Shell::Arguments& arguments) {
    if (auto opened = editor.Open(std::string(arguments.String("path"))); !opened) {
        return Base::Err(std::move(opened).error());
    }
    return Answer(editor.Status(), [&](Json::Writer& writer) {
        writer.Key("source_open");
        writer.Bool(editor.Source().has_value());
    });
}

Reply SaveProject(Editor& editor, const Shell::Arguments& arguments) {
    if (auto saved = editor.SaveProjectTo(std::string(arguments.String("path"))); !saved) {
        return Base::Err(std::move(saved).error());
    }
    return Answer(editor.Status(), [](Json::Writer&) {});
}

Reply Export(Editor& editor, const Shell::Arguments&) {
    auto exported = editor.Export();
    if (!exported) return Base::Err(std::move(exported).error());
    return Answer(editor.Status(), [&](Json::Writer& writer) { WriteReport(writer, *exported); });
}

Reply SetContentRoot(Editor& editor, const Shell::Arguments& arguments) {
    const std::string path(arguments.String("path"));
    const bool named = editor.Project().request.catalog.has_value();
    if (auto set = editor.SetContentRoot(path); !set) return Base::Err(std::move(set).error());
    // The catalog named was dropped: the Editor's Status() says why.
    const bool dropped = named && !editor.Project().request.catalog;
    return Answer("Content root " + path + (dropped ? ". " + editor.Status() : ""), [&](Json::Writer& writer) {
        writer.Key("catalogs");
        writer.BeginArray();
        for (const std::string& catalog : editor.Catalogs()) writer.String(catalog);
        writer.EndArray();
        writer.Key("catalog_dropped");
        writer.Bool(dropped);
    });
}

Reply SetCatalog(Editor& editor, const Shell::Arguments& arguments) {
    std::optional<std::string> catalog;
    if (arguments.Has("catalog")) catalog = std::string(arguments.String("catalog"));
    editor.SetCatalog(catalog);
    return Answer(catalog ? "Catalog " + *catalog : std::string("Catalog: the first content.json lists"),
                  [](Json::Writer&) {});
}

Reply SetId(Editor& editor, const Shell::Arguments& arguments) {
    editor.SetId(std::string(arguments.String("id")));
    return Answer("Id " + editor.Project().request.id, [](Json::Writer&) {});
}

Reply SetPath(Editor& editor, const Shell::Arguments& arguments) {
    editor.SetPath(std::string(arguments.String("path")));
    return Answer("Path " + editor.Project().request.path, [](Json::Writer&) {});
}

Reply SetTrim(Editor& editor, const Shell::Arguments& arguments) {
    if (!editor.Source() || editor.Source()->Frames() == 0) {
        return Base::Err(Error::Make(ErrorCode::InvalidSettings, "no source to trim"));
    }
    // Kept within the source (the window's sliders do the same): the reply says what applies.
    editor.SetTrim(static_cast<std::uint64_t>(arguments.Integer("start")),
                   static_cast<std::uint64_t>(arguments.Integer("end")));
    return Answer("Trim " + std::to_string(editor.TrimStart()) + ".." + std::to_string(editor.TrimEnd()),
                  [&](Json::Writer& writer) {
                      writer.Key("start");
                      writer.Uint(editor.TrimStart());
                      writer.Key("end");
                      writer.Uint(editor.TrimEnd());
                  });
}

Reply SetGain(Editor& editor, const Shell::Arguments& arguments) {
    editor.SetGain(arguments.Number("gain_db"));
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
        writer.Key("content_root");
        writer.String(request.contentRoot);
        OptionalString(writer, "catalog", request.catalog);
        writer.Key("catalogs");
        writer.BeginArray();
        for (const std::string& catalog : editor.Catalogs()) writer.String(catalog);
        writer.EndArray();
        writer.Key("id");
        writer.String(request.id);
        writer.Key("path");
        writer.String(request.path);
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
               .description = "Write a WAV as a clip the audio Module plays (48000 Hz PCM16) into a content root and "
                              "add or update its sound entry.",
               .parameters = {Positional("source", "The WAV to convert; only read"),
                              Required("content", ValueShape::String(), "The content root (the folder of content.json)"),
                              Required("id", ValueShape::String(), "The asset id (a-z, 0-9, '.', '_', '-')"),
                              Required("path", ValueShape::String(), "The clip's path in the content root, ending in .wav"),
                              Optional("catalog", ValueShape::String(),
                                       "The catalog a new id goes to (default: the first content.json lists)")},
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
               .description = "Write the project's clip into its content root and register it.",
               .effect = Effect::WritesOutside},
              &handlers::Export);
    table.Add({.name = "audio.set_content_root",
               .description = "Set the content root the clip goes into.",
               .parameters = {Required("path", ValueShape::String(), "The folder of content.json")},
               .effect = Effect::ChangesState},
              &handlers::SetContentRoot);
    table.Add({.name = "audio.set_catalog",
               .description = "Set the catalog a new id goes to.",
               .parameters = {Optional("catalog", ValueShape::String(),
                                       "A catalog content.json lists (default: the first one)")},
               .effect = Effect::ChangesState},
              &handlers::SetCatalog);
    table.Add({.name = "audio.set_id",
               .description = "Set the asset id the clip is registered as.",
               .parameters = {Required("id", ValueShape::String(), "The asset id")},
               .effect = Effect::ChangesState},
              &handlers::SetId);
    table.Add({.name = "audio.set_path",
               .description = "Set the clip's path in the content root.",
               .parameters = {Required("path", ValueShape::String(), "The path, ending in .wav")},
               .effect = Effect::ChangesState},
              &handlers::SetPath);
    table.Add({.name = "audio.set_trim",
               .description = "Keep the source's frames from start to end (kept within the source).",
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
               .description = "The project: source, content root, registration, trim, gain and whether it is unsaved.",
               .effect = Effect::ReadOnly},
              &handlers::Inspect);
}

OperationTable MakeOperationTable() {
    OperationTable table;
    AddOperations(table);
    return table;
}

std::string_view OperationForCommand(const std::string_view command) {
    if (command == "info") return "audio.info";
    if (command == "convert") return "audio.convert";
    return {};
}

} // namespace audio_editor
