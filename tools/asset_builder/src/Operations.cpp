#include "asset_builder/Operations.hpp"

#include "asset_builder/Build.hpp"
#include "asset_builder/Import.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace asset_builder {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Effect;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

using Shell::Optional;
using Shell::Required;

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

void Strings(Json::Writer& writer, const std::string_view key, const std::vector<std::string>& values) {
    writer.Key(key);
    writer.BeginArray();
    for (const std::string& value : values) writer.String(value);
    writer.EndArray();
}

std::string Lines(const std::string_view label, const std::vector<std::string>& values) {
    std::string text;
    for (const std::string& value : values) text += std::string(label) + " " + value + "\n";
    return text;
}

BuildRequest BuildRequestOf(const Shell::Arguments& arguments) {
    BuildRequest request;
    request.contentRoot = arguments.String("content");
    if (arguments.Has("source")) request.source = std::string(arguments.String("source"));
    return request;
}

namespace handlers {

Reply Import(Session&, const Shell::Arguments& arguments) {
    ImportRequest request;
    request.contentRoot = arguments.String("content");
    request.file = arguments.String("file");
    request.path = arguments.String("path");
    request.id = arguments.String("id");
    request.type = arguments.String("type");
    if (arguments.Has("catalog")) request.catalog = std::string(arguments.String("catalog"));
    if (arguments.Has("settings")) request.settings = std::string(arguments.String("settings"));
    auto imported = ImportAsset(request);
    if (!imported) return Base::Err(std::move(imported).error());
    const ImportReport& report = *imported;
    std::string text = report.copied ? request.file + " -> " + report.outputPath + "\n"
                                     : report.outputPath + " is already in place\n";
    text += std::string(report.added ? "added " : "updated ") + request.id + " in " + report.catalog + "\n";
    if (report.previousPath) {
        text += "warning: " + *report.previousPath + " is no longer registered; remove it if nothing else uses it\n";
    }
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("output_path");
        writer.String(report.outputPath);
        writer.Key("catalog");
        writer.String(report.catalog);
        writer.Key("copied");
        writer.Bool(report.copied);
        writer.Key("added");
        writer.Bool(report.added);
        writer.Key("previous_path");
        if (report.previousPath) {
            writer.String(*report.previousPath);
        } else {
            writer.Null();
        }
    });
}

Reply BuildContent(Session&, const Shell::Arguments& arguments) {
    auto built = Build(BuildRequestOf(arguments));
    if (!built) return Base::Err(std::move(built).error());
    const BuildReport& report = *built;
    std::string text = Lines("wrote", report.written) + Lines("unchanged", report.unchanged) +
                       Lines("registered", report.registered);
    return Answer(std::move(text), [&](Json::Writer& writer) {
        Strings(writer, "written", report.written);
        Strings(writer, "unchanged", report.unchanged);
        Strings(writer, "registered", report.registered);
    });
}

Reply CheckContent(Session&, const Shell::Arguments& arguments) {
    auto checked = Check(BuildRequestOf(arguments));
    if (!checked) return Base::Err(std::move(checked).error());
    const CheckReport& report = *checked;
    std::string text = report.UpToDate() ? "up to date\n"
                                         : Lines("missing", report.missing) + Lines("differs", report.different) +
                                               Lines("unregistered", report.unregistered);
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("up_to_date");
        writer.Bool(report.UpToDate());
        Strings(writer, "missing", report.missing);
        Strings(writer, "different", report.different);
        Strings(writer, "unregistered", report.unregistered);
    });
}

} // namespace handlers

} // namespace

void AddOperations(OperationTable& table) {
    table.Add({.name = "asset.import",
               .description = "Copy a file into a content root and add or update its catalog entry; a sound or a model "
                              "must load as the game loads it.",
               .parameters = {Required("content", ValueShape::String(), "The content root (the folder of content.json)"),
                              Required("file", ValueShape::String(), "The file to import; only read"),
                              Required("path", ValueShape::String(), "Its path in the content root"),
                              Required("id", ValueShape::String(), "The asset id (a-z, 0-9, '.', '_', '-')"),
                              Required("type", ValueShape::String(), "The asset type, for example sound, model, text"),
                              Optional("catalog", ValueShape::String(),
                                       "The catalog a new id goes to (default: the first content.json lists)"),
                              Optional("settings", ValueShape::String(), "The entry's settings, a JSON object")},
               .effect = Effect::WritesOutside},
              &handlers::Import);
    table.Add({.name = "asset.build",
               .description = "Make the game data the content root's asset_build.json lists, and register what is new.",
               .parameters = {Required("content", ValueShape::String(), "The content root (the folder of content.json)"),
                              Optional("source", ValueShape::String(), "Only the build of this source (a content path)")},
               .effect = Effect::WritesOutside},
              &handlers::BuildContent);
    table.Add({.name = "asset.check",
               .description = "Tell whether a build would change the content root, without writing.",
               .parameters = {Required("content", ValueShape::String(), "The content root (the folder of content.json)"),
                              Optional("source", ValueShape::String(), "Only the build of this source (a content path)")},
               .effect = Effect::ReadOnly},
              &handlers::CheckContent);
}

OperationTable MakeOperationTable() {
    OperationTable table;
    AddOperations(table);
    return table;
}

std::string_view OperationForCommand(const std::string_view command) {
    if (command == "import") return "asset.import";
    if (command == "build") return "asset.build";
    if (command == "check") return "asset.check";
    return {};
}

} // namespace asset_builder
