#include "asset_builder/Operations.hpp"

#include "asset_builder/Bake.hpp"
#include "asset_builder/Build.hpp"
#include "asset_builder/Import.hpp"
#include "asset_builder/OutputRecord.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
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
using Shell::Positional;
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
    for (const ImportedReference& reference : report.references) {
        text += std::string(reference.added ? "added " : "kept ") + reference.id + " (" + reference.type + ") at " +
                reference.path + (reference.copied ? ", copied" : "") + "\n";
    }
    for (const UnresolvedReference& reference : report.unresolved) {
        text += "not imported: " + reference.written + ": " + reference.reason + "\n";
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
        writer.Key("references");
        writer.BeginArray();
        for (const ImportedReference& reference : report.references) {
            writer.BeginObject();
            writer.Key("id");
            writer.String(reference.id);
            writer.Key("type");
            writer.String(reference.type);
            writer.Key("path");
            writer.String(reference.path);
            writer.Key("copied");
            writer.Bool(reference.copied);
            writer.Key("added");
            writer.Bool(reference.added);
            writer.EndObject();
        }
        writer.EndArray();
        writer.Key("unresolved");
        writer.BeginArray();
        for (const UnresolvedReference& reference : report.unresolved) {
            writer.BeginObject();
            writer.Key("written");
            writer.String(reference.written);
            writer.Key("reason");
            writer.String(reference.reason);
            writer.EndObject();
        }
        writer.EndArray();
    });
}

Reply BuildContent(Session&, const Shell::Arguments& arguments) {
    auto built = Build(BuildRequestOf(arguments));
    if (!built) return Base::Err(std::move(built).error());
    const BuildReport& report = *built;
    std::string text = Lines("wrote", report.written) + Lines("unchanged", report.unchanged) +
                       Lines("registered", report.registered) + Lines("removed", report.removed) +
                       Lines("deregistered", report.deregistered);
    return Answer(std::move(text), [&](Json::Writer& writer) {
        Strings(writer, "written", report.written);
        Strings(writer, "unchanged", report.unchanged);
        Strings(writer, "registered", report.registered);
        Strings(writer, "removed", report.removed);
        Strings(writer, "deregistered", report.deregistered);
    });
}

Reply CheckContent(Session&, const Shell::Arguments& arguments) {
    auto checked = Check(BuildRequestOf(arguments));
    if (!checked) return Base::Err(std::move(checked).error());
    const CheckReport& report = *checked;
    std::string text = "up to date\n";
    if (!report.UpToDate()) {
        text = Lines("missing", report.missing) + Lines("differs", report.different) +
               Lines("unregistered", report.unregistered) + Lines("would remove", report.stale) +
               Lines("would deregister", report.staleEntries);
        if (report.recordOutdated) text += "record " + std::string(kOutputRecordName) + " is not what a build writes\n";
    }
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("up_to_date");
        writer.Bool(report.UpToDate());
        Strings(writer, "missing", report.missing);
        Strings(writer, "different", report.different);
        Strings(writer, "unregistered", report.unregistered);
        Strings(writer, "stale", report.stale);
        Strings(writer, "stale_entries", report.staleEntries);
        writer.Key("record_outdated");
        writer.Bool(report.recordOutdated);
    });
}

// One line per processed, cached or kept file, the results in a column as wide as the longest word, then how many
// were copied as they are.
constexpr std::size_t kResultColumn = std::string_view("processed").size();

std::string ResultColumn(const BakeResult result) {
    std::string word = ToString(result);
    word.resize(std::max(word.size(), kResultColumn), ' ');
    return word;
}

std::string BakeText(const BakeReport& report) {
    std::string text;
    std::size_t copied = 0;
    for (const BakeEntry& entry : report.entries) {
        if (entry.result == BakeResult::Copied) {
            ++copied;
            continue;
        }
        std::string line = ResultColumn(entry.result) + " " + entry.path + " (";
        for (std::size_t i = 0; i < entry.ids.size(); ++i) line += (i == 0 ? "" : ", ") + entry.ids[i];
        line += ")";
        if (entry.processor && entry.result != BakeResult::Cached) line += " with " + *entry.processor;
        text += line + "\n";
    }
    if (copied > 0) text += ResultColumn(BakeResult::Copied) + " " + std::to_string(copied) + (copied == 1 ? " file" : " files") + " without a processor\n";
    return text;
}

Reply BakeContent(Session&, const Shell::Arguments& arguments) {
    BakeRequest request;
    request.buildDirectory = arguments.String("build_dir");
    if (arguments.Has("product")) request.product = std::string(arguments.String("product"));
    auto baked = Bake(request);
    if (!baked) return Base::Err(std::move(baked).error());
    const BakeReport& report = *baked;
    return Answer(BakeText(report), [&](Json::Writer& writer) {
        writer.Key("product");
        writer.String(report.product);
        writer.Key("entries");
        writer.BeginArray();
        for (const BakeEntry& entry : report.entries) {
            writer.BeginObject();
            writer.Key("path");
            writer.String(entry.path);
            Strings(writer, "ids", entry.ids);
            writer.Key("result");
            writer.String(ToString(entry.result));
            writer.Key("processor");
            if (entry.processor) {
                writer.String(*entry.processor);
            } else {
                writer.Null();
            }
            writer.Key("cached");
            if (entry.cached) {
                writer.Bool(*entry.cached);
            } else {
                writer.Null();
            }
            writer.EndObject();
        }
        writer.EndArray();
        writer.Key("output");
        writer.String(report.output);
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
    table.Add({.name = "asset.bake",
               .description = "Bring a product's content up to date in a configured build directory, and tell what "
                              "became of each file: processed, cached, kept or copied.",
               .parameters = {Positional("build_dir", "The configured build directory"),
                              Optional("product", ValueShape::String(),
                                       "The product whose content to bring up to date (default: the one the build "
                                       "directory has)")},
               .effect = Effect::WritesOutside},
              &handlers::BakeContent);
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
    if (command == "bake") return "asset.bake";
    return {};
}

} // namespace asset_builder
