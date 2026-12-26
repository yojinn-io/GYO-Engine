#include "editor/foundation/Project.hpp"

#include "editor/foundation/Files.hpp"

#include "JsonRead.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"

#include <string_view>
#include <utility>

namespace editor {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// A content file's JSON object.
Result<Json::Document> ReadObject(const Project& project, const std::string& path) {
    auto text = ReadText(project.PathOf(path));
    if (!text) return Base::Err(std::move(text).error());
    auto document = Json::Parse(*text);
    if (!document) return Base::Err(detail::Invalid("not JSON", Base::CauseDetail(document.error(), path)));
    if (!document->Root().AsObject()) return Base::Err(detail::Invalid("not a JSON object", path));
    return std::move(*document);
}

// The content paths an index's member lists, each relative to the index's own folder.
Result<std::vector<std::string>> IndexedFiles(const Project& project, const std::string& index, const std::string& member) {
    auto document = ReadObject(project, index);
    if (!document) return Base::Err(std::move(document).error());
    const auto names = detail::RequireArray(*document->Root().AsObject(), member, index);
    if (!names) return Base::Err(names.error());
    std::vector<std::string> files;
    for (const Json::Value name : *names) {
        const auto text = name.AsString();
        auto file = text ? Asset::ResolveReferencePath(index, *text) : std::nullopt;
        if (!file) return Base::Err(detail::Invalid("not the name of a file", detail::Join(index, member)));
        files.push_back(std::move(*file));
    }
    return files;
}

Result<std::vector<std::string>> IdsOf(const Project& project, const ListSource& list) {
    std::vector<std::string> ids;
    if (!list.catalogType.empty()) {
        const auto content = Asset::ReadContent(project.content);
        if (!content) {
            return Base::Err(Error::Make(ErrorCode::ReadFailed, "the catalog cannot be read", Base::CauseDetail(content.error())));
        }
        for (const Asset::Catalog& catalog : content->catalogs) {
            for (const Asset::CatalogEntry& entry : catalog.assets) {
                if (entry.type == list.catalogType) ids.push_back(entry.id.Text());
            }
        }
        return ids;
    }
    const auto files = IndexedFiles(project, list.index, list.member);
    if (!files) return Base::Err(files.error());
    for (const std::string& file : *files) {
        const auto document = ReadObject(project, file);
        if (!document) return Base::Err(document.error());
        auto id = detail::RequireString(*document->Root().AsObject(), "id", file);
        if (!id) return Base::Err(std::move(id).error());
        ids.push_back(std::move(*id));
    }
    return ids;
}

Result<MapEntry> ReadMap(const Project& project, const std::string& file) {
    const auto document = ReadObject(project, file);
    if (!document) return Base::Err(document.error());
    const Json::ObjectView object = *document->Root().AsObject();
    auto id = detail::RequireString(object, "id", file);
    if (!id) return Base::Err(std::move(id).error());
    auto map = detail::RequireString(object, "map", file);
    if (!map) return Base::Err(std::move(map).error());
    auto scene = detail::StringOf(object, "scene");
    if (scene && !Asset::IsRelativeContentPath(*scene)) {
        return Base::Err(detail::Invalid("not a path under the content root", detail::Join(file, "scene")));
    }
    return MapEntry{std::move(*id), file, std::move(*map), std::move(scene)};
}

// The number at a member, '.' walking into an object.
std::optional<double> NumberAt(Json::ObjectView object, std::string_view member) {
    for (std::size_t dot = member.find('.'); dot != std::string_view::npos; dot = member.find('.')) {
        const auto inner = object.Find(member.substr(0, dot));
        if (!inner || !inner->AsObject()) return std::nullopt;
        object = *inner->AsObject();
        member.remove_prefix(dot + 1);
    }
    return detail::NumberOf(object, member);
}

Result<PlayerSize> ReadPlayer(const Project& project) {
    const PlayerSource& source = project.description.player;
    const auto document = ReadObject(project, source.file);
    if (!document) return Base::Err(document.error());
    const auto height = NumberAt(*document->Root().AsObject(), source.height);
    const auto radius = NumberAt(*document->Root().AsObject(), source.radius);
    if (!height || !radius) return Base::Err(detail::Invalid("no height or radius there", source.file));
    return PlayerSize{*height, *radius};
}

Problem Unread(std::string path, Phrase message, const Error& error) {
    return {.severity = Severity::Warning, .path = std::move(path), .message = std::move(message), .detail = Base::Describe(error)};
}

} // namespace

std::string Project::PathOf(const std::string& contentPath) const {
    return Asset::JoinContentRoot(content, contentPath);
}

std::string DescriptionPath(const std::string& folder) {
    return folder + "/editor/description.json";
}

Result<Project> OpenProject(const std::string& folder) {
    Project project;
    auto absolute = GYO::Engine::IO::FS::AbsoluteNativePath(folder);
    if (!absolute) return Base::Err(Error::Make(ErrorCode::ReadFailed, "not a folder", Base::CauseDetail(absolute.error(), folder)));
    project.folder = std::move(*absolute);
    const std::string path = DescriptionPath(project.folder);
    const auto text = ReadTextIfPresent(path);
    if (!text) return Base::Err(text.error());
    if (!*text) return Base::Err(Error::Make(ErrorCode::NotAProject, "the folder has no description of a game", path));
    auto description = ParseDescription(**text);
    if (!description) return Base::Err(std::move(description).error());
    project.description = std::move(*description);
    auto content = GYO::Engine::IO::FS::AbsoluteNativePath(project.folder + "/" + project.description.content);
    if (!content) return Base::Err(detail::Invalid("content names no folder", Base::CauseDetail(content.error(), project.description.content)));
    project.content = std::move(*content);

    for (const std::string& where : project.description.untranslated) {
        project.problems.push_back({.severity = Severity::Warning, .message = Phrase{"project.language", {{"where", where}}}});
    }
    const auto maps = IndexedFiles(project, project.description.maps, "arenas");
    if (!maps) return Base::Err(maps.error());
    for (const std::string& file : *maps) {
        auto map = ReadMap(project, file);
        if (map) {
            project.maps.push_back(std::move(*map));
        } else {
            project.problems.push_back(Unread(file, {"project.map", {{"file", file}}}, map.error()));
        }
    }
    for (const ListSource& list : project.description.lists) {
        auto ids = IdsOf(project, list);
        if (ids) {
            project.lists.emplace(list.name, std::move(*ids));
        } else {
            project.problems.push_back(Unread(list.index, {"project.list", {{"list", list.name}}}, ids.error()));
        }
    }
    if (const auto player = ReadPlayer(project)) {
        project.player = *player;
    } else {
        project.problems.push_back(Unread(project.description.player.file, {"project.player", {}}, player.error()));
    }
    return project;
}

} // namespace editor
