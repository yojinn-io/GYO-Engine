#include "audio_editor/ProjectFile.hpp"

#include "FileAccess.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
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

// Every field of version 2, in the order the file has them.
constexpr std::array<std::string_view, 10> kFields{
    "format", "version", "source", "content", "catalog", "id", "path", "trim_start", "trim_end", "gain_db"};

Error Invalid(std::string message) { return Error::Make(ErrorCode::InvalidProject, std::move(message)); }

std::optional<std::string> TextOf(const Json::Value value) {
    auto text = value.AsString();
    if (!text) return std::nullopt;
    return std::string(*text);
}

bool IsNull(const Json::Value value) { return value.GetKind() == Json::Kind::Null; }

} // namespace

bool operator==(const AudioProject& left, const AudioProject& right) {
    const ExportRequest& a = left.request;
    const ExportRequest& b = right.request;
    return a.sourcePath == b.sourcePath && a.contentRoot == b.contentRoot && a.catalog == b.catalog && a.id == b.id &&
           a.path == b.path && a.settings == b.settings;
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
    writer.Key("content");
    writer.String(request.contentRoot);
    writer.Key("catalog");
    if (request.catalog) {
        writer.String(*request.catalog);
    } else {
        writer.Null();
    }
    writer.Key("id");
    writer.String(request.id);
    writer.Key("path");
    writer.String(request.path);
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

Result<AudioProject> ParseProject(const std::string_view text) {
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(Invalid("not JSON"));
    const auto object = document->Root().AsObject();
    if (!object) return Base::Err(Invalid("not a JSON object"));
    const auto field = [&object](const std::string_view name) { return object->Find(name); };
    if (const auto format = field("format"); !format || TextOf(*format) != std::string(kProjectFormat)) {
        return Base::Err(Invalid("not an audio editor project"));
    }
    if (const auto version = field("version"); !version || !version->AsUint64() || *version->AsUint64() != kProjectVersion) {
        return Base::Err(Invalid("a project version this editor does not read"));
    }
    if (object->Size() != kFields.size()) return Base::Err(Invalid("not the fields of version 2"));
    for (const std::string_view name : kFields) {
        if (!field(name)) return Base::Err(Invalid("no field " + std::string(name)));
    }

    AudioProject project;
    ExportRequest& request = project.request;
    const auto source = TextOf(*field("source"));
    const auto content = TextOf(*field("content"));
    const auto id = TextOf(*field("id"));
    const auto path = TextOf(*field("path"));
    const Json::Value catalog = *field("catalog");
    const auto catalogText = TextOf(catalog);
    if (!source || !content || !id || !path || (!catalogText && !IsNull(catalog))) {
        return Base::Err(Invalid("a path, the catalog or the id is not a string"));
    }
    request.sourcePath = *source;
    request.contentRoot = *content;
    request.catalog = catalogText;
    request.id = *id;
    request.path = *path;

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
    return project;
}

Result<void> SaveProject(const std::string& path, const AudioProject& project) {
    if (!project.request.contentRoot.empty()) {
        const auto within = GYO::Engine::IO::FS::IsNativePathWithin(path, project.request.contentRoot);
        if (!within) {
            return Base::Err(Error::Make(ErrorCode::WriteFailed, "cannot compare the project with the content root",
                                         Base::CauseDetail(within.error(), path)));
        }
        if (*within) {
            return Base::Err(Error::Make(ErrorCode::InvalidProject,
                                         "the project file may not be inside the content root, which the game reads",
                                         path));
        }
    }
    const std::string text = ProjectText(project);
    if (text.empty()) return Base::Err(Invalid("the gain is not a finite number, or a text is not UTF-8"));
    return detail::WriteFileReplacing(path, std::as_bytes(std::span(text.data(), text.size())));
}

Result<AudioProject> LoadProject(const std::string& path) {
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
