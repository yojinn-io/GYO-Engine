#include "editor/foundation/Settings.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

constexpr std::string_view kSettingsSchema = "gyo.editor_settings";
constexpr std::string_view kViewSchema = "gyo.editor_view";

std::string SettingsPath(const std::string& userFolder) { return userFolder + "/settings.json"; }
std::string ViewPath(const Workspace& workspace) { return workspace.Folder() + "/view.json"; }

// members writes what follows the schema and the version.
template <class Members>
Result<void> WriteFormat(const std::string& path, const std::string_view schema, Members members) {
    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 2});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(schema);
    writer.Key("version");
    writer.Int(1);
    members(writer);
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "cannot write what is remembered", Base::CauseDetail(finished.error())));
    }
    return WriteTextReplacing(path, text += '\n');
}

} // namespace

void Settings::Opened(const std::string& projectFolder) {
    std::string folder = OneSpelling(projectFolder);
    std::erase(recent, folder);
    recent.insert(recent.begin(), std::move(folder));
    if (recent.size() > kMostRecent) recent.resize(kMostRecent);
}

Result<Settings> ReadSettings(const std::string& userFolder) {
    const std::string path = SettingsPath(userFolder);
    const auto text = ReadTextIfPresent(path);
    if (!text) return Base::Err(text.error());
    Settings settings;
    if (!*text) return settings;
    const auto document = detail::ReadFormat(**text, kSettingsSchema, path);
    if (!document) return Base::Err(document.error());
    const Json::ObjectView root = *document->Root().AsObject();
    const auto language = detail::RequireString(root, "language", path);
    if (!language) return Base::Err(language.error());
    if (*language == "en") settings.language = Language::English;
    const auto recent = detail::RequireArray(root, "recent", path);
    if (!recent) return Base::Err(recent.error());
    for (const Json::Value folder : *recent) {
        if (const auto name = folder.AsString()) settings.recent.emplace_back(*name);
    }
    if (const auto author = root.Find("author")) {
        if (const auto name = author->AsString()) settings.author = std::string(*name);
    }
    return settings;
}

Result<std::string> SetSettingsAside(const std::string& userFolder) {
    const auto text = ReadTextIfPresent(SettingsPath(userFolder));
    if (!text) return Base::Err(text.error());
    std::string aside = userFolder + "/settings.unread.json";
    if (*text) {
        if (auto kept = WriteTextReplacing(aside, **text); !kept) return Base::Err(std::move(kept).error());
    }
    return aside;
}

Result<void> WriteSettings(const std::string& userFolder, const Settings& settings) {
    return WriteFormat(SettingsPath(userFolder), kSettingsSchema, [&](Json::Writer& writer) {
        writer.Key("language");
        writer.String(settings.language == Language::English ? "en" : "ja");
        writer.Key("recent");
        writer.BeginArray();
        for (const std::string& folder : settings.recent) writer.String(folder);
        writer.EndArray();
        if (!settings.author.empty()) {
            writer.Key("author");
            writer.String(settings.author);
        }
    });
}

std::optional<LastView> ReadLastView(const Workspace& workspace) {
    const std::string path = ViewPath(workspace);
    const auto text = ReadTextIfPresent(path);
    if (!text || !*text) return std::nullopt;
    const auto document = detail::ReadFormat(**text, kViewSchema, path);
    if (!document) return std::nullopt;
    const Json::ObjectView root = *document->Root().AsObject();
    // Empty when a build was chosen before any map was looked at.
    const auto map = root.Find("map");
    const auto eye = root.Find("eye");
    const auto at = eye ? detail::ThreeNumbers(*eye) : std::nullopt;
    std::optional<double> yaw;
    std::optional<double> pitch;
    if (!map || !map->AsString() || !at || !detail::Optional(root, "yaw", path, yaw) || !detail::Optional(root, "pitch", path, pitch) || !yaw || !pitch) {
        return std::nullopt;
    }
    LastView view{std::string(*map->AsString()), *at, *yaw, *pitch, {}};
    if (const auto build = root.Find("build")) {
        if (const auto folder = build->AsString()) view.build = std::string(*folder);
    }
    if (const auto data = root.Find("data")) {
        if (const auto file = data->AsString()) view.data = std::string(*file);
    }
    if (const auto asset = root.Find("asset")) {
        if (const auto id = asset->AsString()) view.asset = std::string(*id);
    }
    if (const auto terrains = root.Find("terrains"); terrains && terrains->AsObject()) {
        const Json::ObjectView files = *terrains->AsObject();
        for (const Json::Member one : files) {
            if (const auto file = one.value.AsString()) view.terrains.emplace(one.key, *file);
        }
    }
    return view;
}

Result<void> WriteLastView(const Workspace& workspace, const LastView& view) {
    return WriteFormat(ViewPath(workspace), kViewSchema, [&](Json::Writer& writer) {
        writer.Key("map");
        writer.String(view.map);
        writer.Key("eye");
        writer.BeginArray();
        for (const double number : view.eye) writer.Double(number);
        writer.EndArray();
        writer.Key("yaw");
        writer.Double(view.yaw);
        writer.Key("pitch");
        writer.Double(view.pitch);
        if (view.build) {
            writer.Key("build");
            writer.String(*view.build);
        }
        if (view.data) {
            writer.Key("data");
            writer.String(*view.data);
        }
        if (view.asset) {
            writer.Key("asset");
            writer.String(*view.asset);
        }
        if (!view.terrains.empty()) {
            writer.Key("terrains");
            writer.BeginObject();
            for (const auto& [map, file] : view.terrains) {
                writer.Key(map);
                writer.String(file);
            }
            writer.EndObject();
        }
    });
}

Result<GameBuild> BuildToAsk(const Project& project, const Workspace& workspace) {
    const auto last = ReadLastView(workspace);
    const std::string& product = project.description.product;
    return last && last->build ? ReadBuildToAsk(*last->build, product) : FindBuild(project.folder, product);
}

PendingSave::Ask AskGame(std::shared_ptr<const Project> project, const Workspace& workspace) {
    return [project = std::move(project), workspace](const std::vector<Candidate>& candidates) -> Result<CheckAnswer> {
        const auto build = BuildToAsk(*project, workspace);
        if (!build) return Base::Err(build.error());
        return CheckGame(*build, project->content, candidates, workspace.WorkFolder());
    };
}

} // namespace editor
