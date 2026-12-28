#include "EditorWindow.hpp"

#include "editor/data/SaveAll.hpp"
#include "editor/foundation/gui/Icons.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/base/Error.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace editor::app {
namespace {

namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace W = GYO::Engine::Window;
namespace color = editor::gui::color;

constexpr float kBarHeight = 54; // of one line
constexpr float kHintsHeight = 40; // of one line of them
constexpr float kStateApart = 24; // what the bar has at its right
constexpr float kProblemsHeight = 180;
constexpr float kListWidth = 310;
constexpr float kPropertiesWidth = 350;

} // namespace

EditorWindow::EditorWindow(EditorPaths paths) : paths_(std::move(paths)) {
    if (auto settings = ReadSettings(paths_.userFolder)) settings_ = std::move(*settings);
    else settingsError_ = settingsUnread_ = Base::Describe(settings.error());
    if (!paths_.game.empty()) OpenGame(paths_.game);
    else if (!settings_.recent.empty()) OpenGame(std::string(settings_.recent.front()));
}

// ---- what is open

void EditorWindow::OpenGame(const std::string& folder) {
    found_.reset();
    refused_.reset();
    std::vector<SeenFile> sources;
    auto project = OpenProject(folder, &sources);
    if (!project) {
        const bool isNoGame = project.error().code == ErrorCode::NotAProject;
        refused_ = Refused{isNoGame, isNoGame ? DescriptionPath(folder) : Base::Describe(project.error())};
        if (isNoGame) found_ = ProjectAbove(folder);
        return;
    }
    CloseMap();
    wanted_.reset();
    notOpened_.reset();
    project_ = std::make_shared<const Project>(std::move(*project));
    workspace_.emplace(paths_.userFolder, project_->description.product, project_->folder);
    CleanWork(workspace_->WorkFolder(), std::chrono::system_clock::now());
    dialogError_.reset();
    sources_.emplace(std::move(sources));
    rereads_ = false;
    notReread_.reset();
    notABuild_.reset();
    notOfBuild_.reset();
    describes_.reset(); // the other game's
    buildFiles_.clear();
    settings_.Opened(project_->folder);
    KeepSettings();
    const auto last = ReadLastView(*workspace_);
    chosenBuild_ = last ? last->build : std::nullopt;
    LookAtBuild();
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
    const bool byItself = wanted_->byItself;
    wanted_.reset();
    if (byItself && !(map_ && map_->IsToReopen())) return; // changed since
    Remember();
    Closed();
    auto map = level::gui::LevelWindow::Open(project_, *workspace_, id, &data::PlanSave);
    if (!map && byItself) {
        map_->NotReopened(Base::Describe(map.error()));
        return;
    }
    map_.reset();
    picture.Clear();
    if (!map) {
        notOpened_ = NotOpened{id, Base::Describe(map.error())};
        return;
    }
    notOpened_.reset();
    map_ = std::move(*map);
    if (const auto last = ReadLastView(*workspace_)) map_->LookFrom(*last);
}

void EditorWindow::Remember() {
    if (!map_) return;
    LastView last = ReadLastView(*workspace_).value_or(LastView{});
    if (!map_->WriteView(last)) return;
    // Not kept, the next time begins with the whole map: nothing of the game's is lost.
    static_cast<void>(WriteLastView(*workspace_, last));
}

void EditorWindow::Closed() {
    if (map_) map_->GiveUp();
}

void EditorWindow::CloseMap() {
    Remember();
    Closed();
    map_.reset();
}

void EditorWindow::KeepSettings() {
    if (!settingsUnread_.empty() && !settingsAside_) {
        auto aside = SetSettingsAside(paths_.userFolder);
        if (!aside) {
            settingsError_ = Base::Describe(aside.error());
            return;
        }
        settingsAside_ = std::move(*aside);
    }
    const auto kept = WriteSettings(paths_.userFolder, settings_);
    settingsError_ = kept ? settingsUnread_ : Base::Describe(kept.error());
}

void EditorWindow::Speak(const Language language) {
    settings_.language = language;
    KeepSettings();
}

// ---- what others change, and the game's build

void EditorWindow::LookOutside(const Watch::Clock::time_point now) {
    if (!project_) return;
    if (!buildLooked_ || now - *buildLooked_ >= Watch::kEvery) {
        buildLooked_ = now;
        LookAtBuild();
    }
    rereads_ |= sources_->Look(now);
    if (map_ && !wanted_ && map_->IsToReopen()) wanted_ = Wanted{.map = map_->Document().Map().id, .byItself = true};
    if (!rereads_ || (map_ && map_->IsBusy())) return;
    rereads_ = false;
    notReread_.reset();
    std::vector<SeenFile> sources;
    auto project = OpenProject(project_->folder, &sources);
    sources_.emplace(std::move(sources));
    if (!project) {
        // Half written, or not finished: what was read before stays until it changes again.
        notReread_ = Problem{.severity = Severity::Warning, .message = Phrase{"start.failed", {}}, .detail = Base::Describe(project.error())};
        return;
    }
    project_ = std::make_shared<const Project>(std::move(*project));
    workspace_.emplace(paths_.userFolder, project_->description.product, project_->folder);
    CompareDescription();
    if (map_) map_->Follow(project_);
    else if (notOpened_) OpenMap(notOpened_->map);
}

void EditorWindow::ChooseBuild(const std::optional<std::string>& folder) {
    notABuild_.reset();
    if (folder) {
        if (const auto build = ReadBuildToAsk(*folder, project_->description.product); !build) {
            notABuild_ = *folder + "\n" + Base::Describe(build.error());
            return;
        }
    }
    LastView last = ReadLastView(*workspace_).value_or(LastView{});
    last.build = folder;
    if (const auto kept = WriteLastView(*workspace_, last); !kept) {
        settingsError_ = Base::Describe(kept.error());
        return;
    }
    chosenBuild_ = folder;
    LookAtBuild();
}

void EditorWindow::LookAtBuild() {
    auto build = BuildToAsk(*project_, *workspace_);
    noBuild_ = build ? std::string() : Base::Describe(build.error());
    build_ = build ? std::optional(std::move(*build)) : std::nullopt;
    std::vector<SeenFile> files;
    if (build_) files = {See(BakePath(build_->directory, project_->description.product)), See(*build_->Inspect())};
    if (std::exchange(buildFiles_, files) == files) return;
    CompareDescription();
    if (map_) map_->AskAgain();
}

void EditorWindow::CompareDescription() {
    describesAgain_ = describes_ && describes_->Running();
    if (describesAgain_) return;
    describes_.emplace([project = project_, workspace = *workspace_]() -> Result<std::string> {
        const auto build = BuildToAsk(*project, workspace);
        if (!build) return Base::Err(build.error());
        return DescribeGame(*build, workspace.WorkFolder());
    }, kCheckLimit, Background<std::string>::Clock::now());
}

void EditorWindow::HearDescription(const Background<std::string>::Clock::time_point now) {
    const auto said = describes_ ? describes_->Poll(now) : std::nullopt;
    if (describesAgain_ && !describes_->Running()) return CompareDescription(); // what is said of before does not count
    if (!said) return;
    notOfBuild_.reset();
    Problem problem{.severity = Severity::Warning};
    if (!*said) {
        // Without a build there is nothing to compare, and it is said where the game is asked.
        if (said->error().code == ErrorCode::NotBuilt) return;
        problem.message = Phrase{"project.not_compared", {}};
        problem.detail = Base::Describe(said->error());
    } else {
        const auto here = ReadText(DescriptionPath(project_->folder));
        if (here && *here == **said) return;
        problem.message = Phrase{here ? "project.stale_build" : "project.not_compared", {}};
    }
    notOfBuild_ = std::move(problem);
}

Problems EditorWindow::GameProblems() const {
    Problems all = project_->problems;
    for (const auto& one : {notReread_, notOfBuild_}) {
        if (one) all.push_back(*one);
    }
    return all;
}

void EditorWindow::AskFolder(Frame& frame, const Purpose purpose) {
    W::ShowFileDialog request;
    request.kind = W::FileDialogKind::OpenFolder;
    dialogError_.reset();
    notABuild_.reset();
    frame.dialogs.Send(dialogs_.Ask(frame.tags, purpose, std::move(request)));
}

void EditorWindow::Answer(const W::FileDialogResult& result) {
    const auto answer = dialogs_.Take(result);
    if (!answer) return;
    dialogError_ = answer->outcome == W::FileDialogOutcome::Failed ? std::optional(answer->error) : std::nullopt;
    if (answer->outcome != W::FileDialogOutcome::Chosen) return;
    if (answer->purpose == Purpose::GameFolder) leaving_ = Leaving{Leaving::To::Game, answer->path};
    else ChooseBuild(OneSpelling(answer->path));
}

// ---- unsaved changes

void EditorWindow::Leave(TW::CloseGuard& guard) {
    // A save that goes on ends first: left, it would stay a draft.
    if (!leaving_ || (map_ && map_->Saving())) return;
    if (leaving_->asked ? !guard.TakeReplace() : !guard.ReplaceRequested()) {
        leaving_->asked = guard.AskingBeforeReplace() || guard.Saving();
        if (!leaving_->asked) leaving_.reset(); // the answer was to stay
        return;
    }
    const Leaving to = *std::exchange(leaving_, std::nullopt);
    if (to.to == Leaving::To::Game) OpenGame(to.name);
    else OpenMap(to.name);
}

void EditorWindow::Guard(const gui::Speech& speech, TW::CloseGuard& guard) {
    // Until a save has ended it is only a draft, which one who pressed save does not expect.
    guard.SetUnsaved(map_ && (map_->Saving() || map_->Document().WhereKept() == level::KeptIn::Nowhere));
    guard.SetText({speech("leave.message"), speech("leave.title"), speech("leave.save"), speech("leave.discard"), speech("leave.stay")});
    guard.OfferSave(true);
    if (!map_) return;
    const bool isInFile = !map_->Saving() && map_->Document().WhereKept() == level::KeptIn::File;
    // Saved by now: what was asked about is no more, and one goes on.
    if (guard.Asking() && isInFile) guard.Answer(TW::CloseAnswer::Discard);
    if (guard.TakeSaveRequest()) map_->Save();
    // A draft is enough for another map to open. The editor does not close on one: why the game has not got it would not
    // be seen. Asked again, it closes.
    if (guard.Saving() && !map_->Saving()) guard.SaveDone(isInFile || (leaving_ && !guard.Unsaved()));
}

void EditorWindow::UseKeys() {
    const ImGuiIO& io = ImGui::GetIO();
    // Not of a map one does not see.
    if (!map_ || refused_ || !(io.KeyCtrl || io.KeySuper)) return;
    const auto pressed = [](const ImGuiKey key) { return ImGui::IsKeyPressed(key, false); };
    if (pressed(ImGuiKey_S)) map_->Save();
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) return; // the text's own
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) return; // it has hold of something
    if (pressed(ImGuiKey_Y) || (io.KeyShift && pressed(ImGuiKey_Z))) map_->Redo();
    else if (pressed(ImGuiKey_Z)) map_->Undo();
}

// ---- the window

void EditorWindow::Draw(Frame& frame) {
    if (!std::exchange(looks_, true)) gui::ApplyLook();
    const gui::Speech speech{level::AllWords(), settings_.language};
    const auto now = Watch::Clock::now();
    LookOutside(now);
    HearDescription(now);
    if (map_) map_->Update(now);
    UseKeys();
    Guard(speech, frame.guard);
    Leave(frame.guard);
    ReadWanted(frame.picture);
    frame.picture.eye.reset();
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
            if (chosenBuild_ && !build_) DrawBuildGone(speech, frame);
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
                leaving_ = Leaving{Leaving::To::Game, found_->folder};
            }
        }
        if (project_ && ImGui::Button((speech("start.stop") + "###back").c_str())) refused_.reset();
    } else {
        gui::Title(speech("start.title"));
        gui::ColoredWrapped(color::kMuted, speech("start.what"));
    }
    if (ImGui::Button(speech("start.choose").c_str())) AskFolder(frame, Purpose::GameFolder);
    static_cast<void>(TW::DrawDialogWaiting(dialogs_, speech("start.waiting").c_str(), speech("start.stop").c_str()));
    if (dialogError_) gui::ColoredWrapped(color::kError, speech("start.dialog_failed", {{"why", *dialogError_}}));
    if (!settingsError_.empty()) gui::ColoredWrapped(color::kWarning, SettingsTrouble(speech));
    if (!settings_.recent.empty()) {
        ImGui::Separator();
        gui::Colored(color::kMuted, speech("start.recent"));
        for (const std::string& folder : settings_.recent) {
            if (gui::WrappedChoice(folder)) leaving_ = Leaving{Leaving::To::Game, folder};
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
    constexpr float kApart = 18;
    ImGui::BeginChild("bar", {0, kBarHeight + (saidBelow_ ? ImGui::GetTextLineHeightWithSpacing() : 0)}, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetNextItemWidth(220);
    if (ImGui::BeginCombo("##game", project_->description.title.c_str(), ImGuiComboFlags_HeightLargest)) {
        DrawGameMenu(speech, frame);
        ImGui::EndCombo();
    }
    ImGui::SameLine(0, kApart);
    ImGui::AlignTextToFramePadding();
    gui::Colored(color::kGreen, speech("window.map"));
    float needed = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + kApart;
    const auto say = [&] {
        bool isFirst = true;
        const auto apart = [&] {
            if (!std::exchange(isFirst, false)) ImGui::SameLine(0, kApart);
        };
        // In short; all of it under the mouse.
        const auto trouble = [&](const char* inShort, const std::string& all) {
            apart();
            gui::Colored(color::kWarning, speech(inShort));
            ImGui::SetItemTooltip("%s", all.c_str());
        };
        ImGui::BeginGroup();
        if (!settingsError_.empty()) trouble("window.settings_short", SettingsTrouble(speech));
        if (notABuild_) trouble("build.not_one", *notABuild_);
        if (dialogError_) trouble("window.dialog_short", speech("start.dialog_failed", {{"why", *dialogError_}}));
        if (dialogs_.Waiting()) apart();
        static_cast<void>(TW::DrawDialogWaiting(dialogs_, speech("start.waiting").c_str(), speech("start.stop").c_str()));
        ImGui::EndGroup();
        needed += ImGui::GetItemRectSize().x;
        return !isFirst;
    };
    const bool isBelow = saidBelow_;
    if (!isBelow) {
        ImGui::SameLine(0, kApart);
        saidBelow_ = say();
    }
    DrawState(speech);
    if (isBelow) saidBelow_ = say();
    saidBelow_ = saidBelow_ && needed + kStateApart + stateWidth_ + ImGui::GetStyle().WindowPadding.x > ImGui::GetWindowWidth();
    ImGui::EndChild();
}

std::string EditorWindow::SettingsTrouble(const gui::Speech& speech) const {
    const std::string trouble = speech("window.settings", {{"why", settingsError_}});
    return settingsAside_ ? trouble + "\n" + speech("window.settings_aside", {{"file", *settingsAside_}}) : trouble;
}

void EditorWindow::DrawState(const gui::Speech& speech) {
    const auto severe = [](const Problems& problems) {
        return std::ranges::any_of(problems, [](const Problem& problem) { return problem.severity == Severity::Error; });
    };
    const Problems game = GameProblems();
    const std::size_t count = game.size() + (map_ ? map_->Wrong().size() : 0);
    const std::string problems = count == 0 ? speech("window.no_problems") : speech("window.problems", {{"count", std::to_string(count)}});
    const level::KeptIn kept = map_ ? map_->Document().WhereKept() : level::KeptIn::File;
    const std::string where = !map_ ? std::string() : speech(map_->Saving() ? "window.saving" : kept == level::KeptIn::File ? "save.done" : kept == level::KeptIn::Draft ? "window.draft" : "window.unsaved");
    // At the right, or after what is said at the left when that reaches so far.
    ImGui::SameLine(0, kStateApart);
    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - stateWidth_ - ImGui::GetStyle().WindowPadding.x));
    ImGui::BeginGroup();
    const bool isSevere = severe(game) || (map_ && severe(map_->Wrong()));
    ImGui::PushStyleColor(ImGuiCol_Text, count == 0 ? color::kGreen : isSevere ? color::kError : color::kWarning);
    const std::string shown = problems + "###problems";
    if (count == 0 ? gui::IconTextButton("check", shown) : ImGui::Button(shown.c_str())) showsProblems_ = !showsProblems_;
    ImGui::PopStyleColor();
    if (map_) {
        ImGui::SameLine(0, kStateApart);
        gui::Colored(kept == level::KeptIn::File ? color::kMuted : color::kWarning, where);
        const auto button = [&](const char* word, const bool can) {
            ImGui::SameLine();
            ImGui::BeginDisabled(!can);
            const bool pressed = ImGui::Button((speech(word) + "###" + word).c_str());
            ImGui::EndDisabled();
            return pressed;
        };
        if (button("window.undo", map_->CanUndo())) map_->Undo();
        if (button("window.redo", map_->Document().CanRedo())) map_->Redo();
        // A draft may have become what the game takes, by a change to another file.
        if (button("window.save", kept != level::KeptIn::File && !map_->Saving())) map_->Save();
    }
    ImGui::EndGroup();
    stateWidth_ = ImGui::GetItemRectSize().x;
}

void EditorWindow::DrawProblems(const gui::Speech& speech) {
    ImGui::BeginChild("problems", {0, kProblemsHeight}, ImGuiChildFlags_AlwaysUseWindowPadding);
    DrawProjectProblems(speech);
    // What is wrong is at the field.
    if (map_ && map_->DrawProblems(speech)) showsProperties_ = true;
    ImGui::EndChild();
}

void EditorWindow::DrawProjectProblems(const gui::Speech& speech) const {
    for (const Problem& problem : GameProblems()) {
        gui::ColoredWrapped(gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
        const std::string more = problem.path + (problem.path.empty() || problem.detail.empty() ? "" : "\n") + problem.detail;
        if (!more.empty()) gui::ColoredWrapped(color::kMuted, more);
    }
}

void EditorWindow::DrawGameMenu(const gui::Speech& speech, Frame& frame) {
    gui::Colored(color::kMuted, speech("start.recent"));
    for (const std::string& folder : settings_.recent) {
        // The open one is the last opened; the project's own folder may be spelled in another way.
        const bool isOpen = folder == settings_.recent.front();
        if (ImGui::Selectable(folder.c_str(), isOpen) && !isOpen) leaving_ = Leaving{Leaving::To::Game, folder};
    }
    if (ImGui::Selectable(speech("window.open_other").c_str())) AskFolder(frame, Purpose::GameFolder);
    ImGui::Separator();
    DrawBuild(speech, frame);
    ImGui::Separator();
    // Found by one who reads neither.
    gui::Colored(color::kMuted, "言語 / Language");
    DrawLanguages();
}

void EditorWindow::DrawBuild(const gui::Speech& speech, Frame& frame) {
    gui::Colored(color::kMuted, speech("build.title"));
    ImGui::SetItemTooltip("%s", speech("build.what").c_str());
    if (ImGui::MenuItem((speech("build.newest") + "###newest").c_str(), nullptr, !chosenBuild_)) ChooseBuild(std::nullopt);
    if (ImGui::MenuItem((speech("build.choose") + "###choose").c_str(), nullptr, chosenBuild_.has_value())) AskFolder(frame, Purpose::BuildFolder);
    gui::Colored(color::kMuted, build_ ? speech("build.in_use", {{"folder", build_->directory}}) : speech("build.none"));
}

void EditorWindow::DrawBuildGone(const gui::Speech& speech, Frame& frame) {
    ImGui::BeginChild("build", {0, kBarHeight}, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::AlignTextToFramePadding();
    gui::Colored(color::kWarning, speech("build.gone"));
    ImGui::SetItemTooltip("%s", (*chosenBuild_ + "\n" + noBuild_).c_str());
    ImGui::SameLine(0, 18);
    const bool newest = ImGui::Button((speech("build.newest") + "###newest").c_str());
    ImGui::SameLine();
    if (ImGui::Button((speech("build.choose") + "###choose").c_str())) AskFolder(frame, Purpose::BuildFolder);
    if (newest) ChooseBuild(std::nullopt);
    ImGui::EndChild();
}

void EditorWindow::DrawMaps(const gui::Speech& speech) {
    const std::string open = wanted_ ? wanted_->map : map_ ? map_->Document().Map().id : notOpened_ ? notOpened_->map : speech("level.no_map");
    ImGui::SetNextItemWidth(-1);
    if (!ImGui::BeginCombo("##map", open.c_str())) return;
    for (const MapEntry& map : project_->maps) {
        // Nothing can be placed in one without a scene file.
        ImGui::BeginDisabled(!map.scene);
        if (ImGui::Selectable(map.id.c_str(), map.id == open) && (map.id != open || notOpened_)) leaving_ = Leaving{Leaving::To::Map, map.id};
        ImGui::EndDisabled();
    }
    ImGui::EndCombo();
}

void EditorWindow::DrawNoMap(const gui::Speech& speech) const {
    if (notOpened_) {
        gui::ColoredWrapped(color::kError, speech("level.not_opened", {{"map", notOpened_->map}}));
        gui::ColoredWrapped(color::kMuted, notOpened_->why);
    } else {
        gui::ColoredWrapped(color::kMuted, speech("level.no_map"));
    }
    // What the game's files lack may be why.
    DrawProjectProblems(speech);
}

void EditorWindow::DrawPlaces(const gui::Speech& speech, Frame& frame) {
    const std::size_t lines = map_ ? level::gui::LevelWindow::HintLines(speech, ImGui::GetContentRegionAvail().x) : 1;
    const float hints = kHintsHeight + static_cast<float>(lines - 1) * ImGui::GetTextLineHeightWithSpacing();
    const float height = ImGui::GetContentRegionAvail().y - hints -
                         (showsProblems_ ? kProblemsHeight + ImGui::GetStyle().ItemSpacing.y : 0);
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_Hideable | ImGuiTableFlags_BordersInnerV |
                                       ImGuiTableFlags_BordersOuterH;
    if (ImGui::BeginTable("places", 3, kFlags, {0, height})) {
        ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthFixed, kListWidth);
        ImGui::TableSetupColumn("view", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("properties", ImGuiTableColumnFlags_WidthFixed, kPropertiesWidth);
        ImGui::TableSetColumnEnabled(0, showsList_);
        ImGui::TableSetColumnEnabled(2, showsProperties_);
        if (ImGui::TableNextColumn()) {
            ImGui::BeginChild("list", {0, height}, ImGuiChildFlags_AlwaysUseWindowPadding);
            DrawMaps(speech);
            if (map_) map_->DrawList(speech);
            ImGui::EndChild();
        }
        ImGui::TableNextColumn();
        // The picture goes to the edges, text does not.
        const ImGuiChildFlags edges = map_ && !wanted_ ? ImGuiChildFlags_None : ImGuiChildFlags_AlwaysUseWindowPadding;
        ImGui::BeginChild("view", {0, height}, edges, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        if (wanted_) {
            ImGui::TextUnformatted(speech("level.loading").c_str());
            wanted_->said = true;
        } else if (map_) {
            map_->DrawView(speech, frame.picture);
        } else {
            DrawNoMap(speech);
        }
        DrawSideButtons(speech);
        ImGui::EndChild();
        if (ImGui::TableNextColumn()) {
            ImGui::BeginChild("properties", {0, height}, ImGuiChildFlags_AlwaysUseWindowPadding);
            if (map_) map_->DrawProperties(speech);
            ImGui::EndChild();
        }
        ImGui::EndTable();
    }
    if (showsProblems_) DrawProblems(speech);
    if (!map_) return;
    ImGui::SetCursorPos({0, ImGui::GetCursorPosY() + 9});
    gui::DrawHints(map_->Hints(speech));
}

void EditorWindow::DrawSideButtons(const gui::Speech& speech) {
    constexpr float kMargin = 14;
    const float side = ImGui::GetFrameHeight();
    const ImVec2 low = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const auto button = [&](const char* name, const float x, const ImGuiDir away, const ImGuiDir back, bool& shows) {
        ImGui::SetCursorScreenPos({x, low.y + size.y - side - kMargin});
        if (ImGui::ArrowButton(name, shows ? away : back)) shows = !shows;
        ImGui::SetItemTooltip("%s", speech(shows ? "window.hide_side" : "window.show_side").c_str());
    };
    button("##list", low.x + kMargin, ImGuiDir_Left, ImGuiDir_Right, showsList_);
    button("##properties", low.x + size.x - side - kMargin, ImGuiDir_Right, ImGuiDir_Left, showsProperties_);
}

// ---- the Product

namespace {

K::SystemResult DrawWindow(K::ResMut<EditorState> state, K::ResMut<level::gui::Picture> picture, K::MessageReader<W::FileDialogResult> answers,
                           K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags, K::ResMut<TW::CloseGuard> guard) {
    EditorWindow& window = *state.Get().window;
    for (const W::FileDialogResult* answer : answers.Read()) window.Answer(*answer);
    EditorWindow::Frame frame{dialogs, tags.Get(), picture.Get(), guard.Get()};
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
