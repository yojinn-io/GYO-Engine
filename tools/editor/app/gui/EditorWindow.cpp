#include "EditorWindow.hpp"

#include "editor/foundation/gui/Look.hpp"

#include "engine/base/Error.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <algorithm>
#include <utility>

namespace editor::app {
namespace {

namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace W = GYO::Engine::Window;
namespace color = editor::gui::color;

constexpr float kBarHeight = 52;
constexpr float kHintsHeight = 40;
constexpr float kListWidth = 310;
constexpr float kPropertiesWidth = 350;

} // namespace

EditorWindow::EditorWindow(EditorPaths paths) : paths_(std::move(paths)) {
    if (auto settings = ReadSettings(paths_.userFolder)) settings_ = std::move(*settings);
    else settingsError_ = Base::Describe(settings.error());
    if (!paths_.game.empty()) OpenGame(paths_.game);
    else if (!settings_.recent.empty()) OpenGame(std::string(settings_.recent.front()));
}

// ---- what is open

void EditorWindow::OpenGame(const std::string& folder) {
    found_.reset();
    refused_.reset();
    auto project = OpenProject(folder);
    if (!project) {
        const bool isNoGame = project.error().code == ErrorCode::NotAProject;
        refused_ = Refused{isNoGame, isNoGame ? DescriptionPath(folder) : Base::Describe(project.error())};
        if (isNoGame) found_ = ProjectAbove(folder);
        return;
    }
    Remember();
    map_.reset();
    wanted_.reset();
    mapError_.clear();
    project_ = std::make_shared<const Project>(std::move(*project));
    workspace_.emplace(paths_.userFolder, project_->description.product, project_->folder);
    settings_.Opened(project_->folder);
    KeepSettings();
    const auto last = ReadLastView(*workspace_);
    const auto canOpen = [&](const MapEntry& map) { return map.scene.has_value() && (!last || map.id == last->map); };
    auto map = std::ranges::find_if(project_->maps, canOpen);
    if (map == project_->maps.end()) map = std::ranges::find_if(project_->maps, [](const MapEntry& any) { return any.scene.has_value(); });
    if (map != project_->maps.end()) OpenMap(map->id);
}

void EditorWindow::OpenMap(std::string id) {
    wanted_ = Wanted{std::move(id)};
}

void EditorWindow::ReadWanted(level::gui::Picture& picture) {
    if (!wanted_ || !wanted_->said) return;
    const std::string id = std::move(wanted_->map);
    wanted_.reset();
    Remember();
    map_.reset();
    picture.Clear();
    auto map = level::gui::LevelWindow::Open(project_, *workspace_, id);
    if (!map) {
        mapError_ = level::AllWords().Text(Phrase{"level.not_opened", {{"map", id}}}, settings_.language) + "\n" + Base::Describe(map.error());
        return;
    }
    mapError_.clear();
    map_ = std::move(*map);
    if (const auto last = ReadLastView(*workspace_)) map_->LookFrom(*last);
}

void EditorWindow::Remember() {
    if (!map_) return;
    LastView last = ReadLastView(*workspace_).value_or(LastView{});
    map_->WriteView(last);
    // Not kept, the next time begins with the whole map: nothing of the game's is lost.
    static_cast<void>(WriteLastView(*workspace_, last));
}

void EditorWindow::KeepSettings() {
    const auto kept = WriteSettings(paths_.userFolder, settings_);
    settingsError_ = kept ? std::string() : Base::Describe(kept.error());
}

void EditorWindow::Speak(const Language language) {
    settings_.language = language;
    KeepSettings();
}

void EditorWindow::AskFolder(Frame& frame) {
    W::ShowFileDialog request;
    request.kind = W::FileDialogKind::OpenFolder;
    frame.dialogs.Send(dialogs_.Ask(frame.tags, Purpose::GameFolder, std::move(request)));
}

void EditorWindow::Answer(const W::FileDialogResult& result) {
    const auto answer = dialogs_.Take(result);
    if (!answer) return;
    dialogError_ = answer->outcome == W::FileDialogOutcome::Failed ? answer->error + " " : std::string();
    if (answer->outcome == W::FileDialogOutcome::Chosen) OpenGame(answer->path);
}

// ---- the window

void EditorWindow::Draw(Frame& frame) {
    if (!std::exchange(looks_, true)) gui::ApplyLook();
    ReadWanted(frame.picture);
    frame.picture.eye.reset();
    const gui::Speech speech{level::AllWords(), settings_.language};
    const ImGuiViewport& all = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(all.WorkPos);
    ImGui::SetNextWindowSize(all.WorkSize);
    constexpr ImGuiWindowFlags kWhole = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
    const bool drawn = ImGui::Begin("editor", nullptr, kWhole);
    ImGui::PopStyleVar(2);
    if (drawn) {
        // A folder that is no game is said over what is open, until the next one or a click on the game's own name.
        if (project_ && !refused_) {
            DrawBar(speech, frame);
            DrawPlaces(speech, frame);
        } else {
            DrawStart(speech, frame);
        }
    }
    ImGui::End();
}

void EditorWindow::DrawStart(const gui::Speech& speech, Frame& frame) {
    constexpr float kWidth = 620;
    const ImVec2 space = ImGui::GetContentRegionAvail();
    ImGui::SetCursorPos({std::max((space.x - kWidth) / 2, 0.0F), space.y / 5});
    ImGui::BeginChild("start", {std::min(kWidth, space.x), space.y * 4 / 5}, ImGuiChildFlags_AlwaysUseWindowPadding);
    if (refused_) {
        gui::Title(speech(refused_->isNoGame ? "start.missing" : "start.failed"));
        gui::ColoredWrapped(color::kMuted, refused_->isNoGame ? speech("start.missing_what", {{"file", refused_->detail}}) : refused_->detail);
        if (found_) {
            const std::string& game = found_->description.title;
            ImGui::TextUnformatted(speech("start.found", {{"game", game}}).c_str());
            if (ImGui::Button(speech("start.open_found", {{"game", game}}).c_str())) {
                OpenGame(std::string(found_->folder));
                ImGui::EndChild();
                return;
            }
        }
        if (project_ && ImGui::Button((speech("start.stop") + "###back").c_str())) refused_.reset();
    } else {
        gui::Title(speech("start.title"));
        gui::ColoredWrapped(color::kMuted, speech("start.what"));
    }
    if (ImGui::Button(speech("start.choose").c_str())) AskFolder(frame);
    static_cast<void>(TW::DrawDialogWaiting(dialogs_, speech("start.waiting").c_str(), speech("start.stop").c_str()));
    if (!dialogError_.empty()) gui::ColoredWrapped(color::kError, speech("start.dialog_failed", {{"why", dialogError_}}));
    if (!settingsError_.empty()) gui::ColoredWrapped(color::kWarning, speech("window.settings", {{"why", settingsError_}}));
    if (!settings_.recent.empty()) {
        ImGui::Separator();
        gui::Colored(color::kMuted, speech("start.recent"));
        for (const std::string& folder : std::vector(settings_.recent)) {
            if (ImGui::Selectable(folder.c_str())) OpenGame(folder);
        }
    }
    ImGui::Separator();
    DrawLanguages();
    ImGui::EndChild();
}

void EditorWindow::DrawLanguages() {
    // Each in its own language, whichever is shown.
    for (const auto& [language, name] : {std::pair{Language::Japanese, "日本語"}, std::pair{Language::English, "English"}}) {
        if (ImGui::MenuItem(name, nullptr, settings_.language == language)) Speak(language);
    }
}

void EditorWindow::DrawBar(const gui::Speech& speech, Frame& frame) {
    ImGui::BeginChild("bar", {0, kBarHeight}, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetNextItemWidth(220);
    if (ImGui::BeginCombo("##game", project_->description.title.c_str(), ImGuiComboFlags_HeightLargest)) {
        DrawGameMenu(speech, frame);
        ImGui::EndCombo();
    }
    ImGui::SameLine(0, 18);
    ImGui::AlignTextToFramePadding();
    gui::Colored(color::kGreen, speech("window.map"));
    if (!settingsError_.empty()) {
        ImGui::SameLine(0, 18);
        gui::Colored(color::kWarning, speech("window.settings", {{"why", settingsError_}}));
    }
    if (map_) {
        const std::size_t wrong = map_->Wrong().size() + project_->problems.size();
        const std::string problems = wrong == 0 ? speech("window.no_problems") : speech("window.problems", {{"count", std::to_string(wrong)}});
        const level::KeptIn kept = map_->Document().WhereKept();
        const std::string where = speech(kept == level::KeptIn::File ? "save.done" : kept == level::KeptIn::Draft ? "window.draft" : "window.unsaved");
        constexpr float kApart = 24;
        const float width = ImGui::CalcTextSize(problems.c_str()).x + kApart + ImGui::CalcTextSize(where.c_str()).x;
        ImGui::SameLine(ImGui::GetWindowWidth() - width - ImGui::GetStyle().WindowPadding.x);
        gui::Colored(wrong == 0 ? color::kGreen : color::kError, problems);
        ImGui::SameLine(0, kApart);
        gui::Colored(kept == level::KeptIn::File ? color::kMuted : color::kWarning, where);
    }
    ImGui::EndChild();
}

void EditorWindow::DrawGameMenu(const gui::Speech& speech, Frame& frame) {
    gui::Colored(color::kMuted, speech("start.recent"));
    for (const std::string& folder : std::vector(settings_.recent)) {
        if (ImGui::Selectable(folder.c_str(), folder == project_->folder) && folder != project_->folder) OpenGame(folder);
    }
    if (ImGui::Selectable(speech("window.open_other").c_str())) AskFolder(frame);
    ImGui::Separator();
    // Found by one who reads neither.
    gui::Colored(color::kMuted, "言語 / Language");
    DrawLanguages();
}

void EditorWindow::DrawMaps(const gui::Speech& speech) {
    const std::string open = wanted_ ? wanted_->map : map_ ? map_->Document().Map().id : speech("level.no_map");
    ImGui::SetNextItemWidth(-1);
    if (!ImGui::BeginCombo("##map", open.c_str())) return;
    for (const MapEntry& map : project_->maps) {
        // Nothing can be placed in one without a scene file.
        ImGui::BeginDisabled(!map.scene);
        if (ImGui::Selectable(map.id.c_str(), map.id == open) && map.id != open) OpenMap(map.id);
        ImGui::EndDisabled();
    }
    ImGui::EndCombo();
}

void EditorWindow::DrawPlaces(const gui::Speech& speech, Frame& frame) {
    const float height = ImGui::GetContentRegionAvail().y - kHintsHeight;
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuterH;
    if (ImGui::BeginTable("places", 3, kFlags, {0, height})) {
        ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthFixed, kListWidth);
        ImGui::TableSetupColumn("view", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("properties", ImGuiTableColumnFlags_WidthFixed, kPropertiesWidth);
        ImGui::TableNextColumn();
        ImGui::BeginChild("list", {0, height}, ImGuiChildFlags_AlwaysUseWindowPadding);
        DrawMaps(speech);
        if (map_) map_->DrawList(speech);
        ImGui::EndChild();
        ImGui::TableNextColumn();
        ImGui::BeginChild("view", {0, height}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        if (wanted_) {
            ImGui::TextUnformatted(speech("level.loading").c_str());
            wanted_->said = true;
        } else if (map_) {
            map_->DrawView(speech, frame.picture);
        } else {
            gui::ColoredWrapped(color::kError, mapError_);
        }
        ImGui::EndChild();
        ImGui::TableNextColumn();
        ImGui::BeginChild("properties", {0, height}, ImGuiChildFlags_AlwaysUseWindowPadding);
        if (map_) map_->DrawProperties(speech);
        ImGui::EndChild();
        ImGui::EndTable();
    }
    ImGui::SetCursorPos({0, ImGui::GetCursorPosY() + 9});
    ImGui::Dummy({0, 0});
    if (map_) map_->DrawHints(speech);
}

// ---- the Product

namespace {

K::SystemResult DrawWindow(K::ResMut<EditorState> state, K::ResMut<level::gui::Picture> picture, K::MessageReader<W::FileDialogResult> answers,
                           K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags) {
    EditorWindow& window = *state.Get().window;
    for (const W::FileDialogResult* answer : answers.Read()) window.Answer(*answer);
    EditorWindow::Frame frame{dialogs, tags.Get(), picture.Get()};
    window.Draw(frame);
    return {};
}

} // namespace

O::ProductDescription DescribeEditor(const EditorPaths& paths, const bool windowed) {
    TW::ToolProductOptions options;
    options.name = "editor";
    options.title = "GYO Editor";
    options.size = {1440, 900};
    options.settingsApplication = "editor";
    // mesh_render reads the document World's assets.
    options.documentUnits = {"world_asset"};
    options.renderUnits = {"mesh_render"};
    if (windowed) {
        options.documentBackend = {"sdl_window"};
        options.renderBackend = {"sdl_gpu"};
    }
    options.documentBuild = [paths](O::WorldSetup& setup) {
        K::Registrar& registrar = setup.Registrar();
        registrar.Resource<EditorState>({.name = "editor.State"});
        K::SystemOptions window;
        window.name = std::string(level::gui::WindowSystem::kName);
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        mount.before = {TW::ClosePromptSystem{}};
        window.mounts.push_back(std::move(mount));
        registrar.AddSystem<&DrawWindow>(std::move(window));
        level::gui::AddPicture(setup);
        setup.Prepare([paths](K::World& world) -> Base::Result<void, O::OrchestrationError> {
            world.SetResource(EditorState{std::make_unique<EditorWindow>(paths)});
            return {};
        });
    };
    return TW::DescribeToolProduct(options);
}

} // namespace editor::app
