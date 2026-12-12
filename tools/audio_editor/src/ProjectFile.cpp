#include "audio_editor/ProjectFile.hpp"

#include "FileAccess.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <array>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace audio_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// Every field of each version read, in the order the file has them.
constexpr std::array<std::string_view, 7> kFields{"format", "version", "source", "output", "trim_start", "trim_end", "gain_db"};
constexpr std::array<std::string_view, 10> kVersion2Fields{
    "format", "version", "source", "content", "catalog", "id", "path", "trim_start", "trim_end", "gain_db"};

Error Invalid(std::string message) { return Error::Make(ErrorCode::InvalidProject, std::move(message)); }

std::optional<std::string> TextOf(const Json::Value value) {
    auto text = value.AsString();
    if (!text) return std::nullopt;
    return std::string(*text);
}

bool IsNull(const Json::Value value) { return value.GetKind() == Json::Kind::Null; }

template <std::size_t N>
Result<void> CheckFields(const Json::ObjectView object, const std::array<std::string_view, N>& fields,
                         const std::uint64_t version) {
    const std::string name = "the fields of version " + std::to_string(version);
    if (object.Size() != fields.size()) return Base::Err(Invalid("not " + name));
    for (const std::string_view field : fields) {
        if (!object.Find(field)) return Base::Err(Invalid("no field " + std::string(field) + " of " + name));
    }
    return {};
}

} // namespace

bool operator==(const AudioProject& left, const AudioProject& right) {
    const ExportRequest& a = left.request;
    const ExportRequest& b = right.request;
    return a.sourcePath == b.sourcePath && a.outputPath == b.outputPath && a.settings == b.settings;
}

std::string ProjectText(const AudioProject& project) {
    const ExportRequest& request = project.request;
    std::string text;
    Json::Writer writer(text, {.indent = 2});
    writer.BeginObject();
    writer.Key("format");
    writer.String(kProjectFormat);
    writer.Key("version");
    writer.Uint(kProjectVersion);
    writer.Key("source");
    writer.String(request.sourcePath);
    writer.Key("output");
    writer.String(request.outputPath);
    writer.Key("trim_start");
    writer.Uint(request.settings.trimStart);
    writer.Key("trim_end");
    if (request.settings.trimEnd) {
        writer.Uint(*request.settings.trimEnd);
    } else {
        writer.Null();
    }
    writer.Key("gain_db");
    writer.Double(request.settings.gainDb);
    writer.EndObject();
    // Only a non-finite gain or text that is not UTF-8 fails; the project then has no text.
    if (!writer.Finish()) return {};
    return text + "\n";
}

Result<ProjectFile> ParseProject(const std::string_view text) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(Invalid("not JSON"));
    const auto object = document->Root().AsObject();
    if (!object) return Base::Err(Invalid("not a JSON object"));
    const auto field = [&object](const std::string_view name) { return object->Find(name); };
    if (const auto format = field("format"); !format || TextOf(*format) != std::string(kProjectFormat)) {
        return Base::Err(Invalid("not an audio editor project"));
    }
    std::optional<std::uint64_t> version;
    if (const auto value = field("version")) {
        if (const auto number = value->AsUint64()) version = *number;
    }
    if (!version || (*version != kProjectVersion && *version != 2)) {
        return Base::Err(Invalid("a project version this editor does not read"));
    }

    ProjectFile file;
    file.version = *version;
    ExportRequest& request = file.project.request;
    if (file.version == kProjectVersion) {
        if (auto checked = CheckFields(*object, kFields, file.version); !checked) return Base::Err(std::move(checked).error());
        const auto output = TextOf(*field("output"));
        if (!output) return Base::Err(Invalid("the output is not a string"));
        request.outputPath = *output;
    } else {
        if (auto checked = CheckFields(*object, kVersion2Fields, file.version); !checked) {
            return Base::Err(std::move(checked).error());
        }
        const auto content = TextOf(*field("content"));
        const auto id = TextOf(*field("id"));
        const auto path = TextOf(*field("path"));
        const Json::Value catalog = *field("catalog");
        if (!content || !id || !path || (!TextOf(catalog) && !IsNull(catalog))) {
            return Base::Err(Invalid("a path, the catalog or the id is not a string"));
        }
        // Where version 2 put the clip; the registration it named is AssetBuilder's now.
        if (!content->empty() && !path->empty()) request.outputPath = GYO::Engine::Asset::JoinContentRoot(*content, *path);
    }
    const auto source = TextOf(*field("source"));
    if (!source) return Base::Err(Invalid("the source is not a string"));
    request.sourcePath = *source;

    const auto start = field("trim_start")->AsUint64();
    const Json::Value end = *field("trim_end");
    const auto endValue = end.AsUint64();
    const auto gain = field("gain_db")->AsDouble();
    if (!start || (!endValue && !IsNull(end)) || !gain) {
        return Base::Err(Invalid("the trim or the gain is not a number"));
    }
    request.settings.trimStart = static_cast<std::size_t>(*start);
    if (endValue) request.settings.trimEnd = static_cast<std::size_t>(*endValue);
    request.settings.gainDb = *gain;
    return file;
}

Result<void> SaveProject(const std::string& path, const AudioProject& project) {
    const std::string text = ProjectText(project);
    if (text.empty()) return Base::Err(Invalid("the gain is not a finite number, or a text is not UTF-8"));
    return detail::WriteFileReplacing(path, std::as_bytes(std::span(text.data(), text.size())));
}

Result<ProjectFile> LoadProject(const std::string& path) {
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto project = ParseProject(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()));
    if (!project) {
        Error error = std::move(project).error();
        error.detail = path;
        return Base::Err(std::move(error));
    }
    return project;
}

} // namespace audio_editor
