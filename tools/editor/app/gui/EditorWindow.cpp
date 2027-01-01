#include "EditorWindow.hpp"

#include "audio_preview/PreviewPort.hpp"
#include "editor/assets/Shown.hpp"
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/gui/Icons.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "editor/level/Spawns.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <algorithm>
#include <iterator>
#include <chrono>
#include <functional>
#include <utility>

namespace editor::app {
namespace {

namespace Audio = GYO::Engine::Audio;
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
constexpr float kSideMargin = 14; // of the buttons that show and hide the sides
constexpr std::chrono::minutes kChangeLimit{10}; // baking the largest map, and asking the game

const Words& AllWords() {
    static const Words words = [] {
        auto all = level::AllWords().With(data::OwnWords());
        if (all) all = all->With(assets::OwnWords());
        GYO_ASSERT(all.has_value()); // part of the program
        return std::move(*all);
    }();
    return words;
}

Result<void> ChangeStarts(data::Documents& documents, const std::string& file, const std::vector<level::gui::StartEdit>& edits) {
    using Does = level::gui::StartEdit::Does;
    const auto before = documents.All().EntryAt(file)->content; // kept: each change puts another in its place
    std::vector<std::string> gone;
    for (const auto& [does, index, place] : edits) {
        const std::string row = detail::JoinPlace(kSpawns, index);
        if (does == Does::Remove) {
            gone.push_back(row);
            continue;
        }
        const auto now = FindValue(before->Root(), row);
        const auto next = now ? level::WithPlace(detail::TextOf(*now), place) : Base::Err(Error::Make(ErrorCode::Unknown, "it is not there", row));
        if (!next) return Base::Err(next.error());
        if (does == Does::Put) {
            if (auto done = documents.Set(file, row, *next); !done) return done;
        } else if (auto added = documents.AddRow(file, kSpawns, *next); !added) {
            return Base::Err(std::move(added).error());
        }
    }
    // The last first: each is where it was then.
    std::ranges::sort(gone, std::greater(), [](const std::string& row) { return std::pair(row.size(), row); });
    for (const std::string& row : gone) {
        if (auto done = documents.RemoveRow(file, row); !done) return done;
    }
    return {};
}

} // namespace

EditorWindow::EditorWindow(EditorPaths paths, audio_preview::PreviewPlayer preview)
    : paths_(std::move(paths)), preview_(std::move(preview)) {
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
    workspace_ = WorkspaceOf(*project_);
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
    ReadData();
    ReadAssets();
    if (data_ && last && last->data) {
        data_->GoTo(*last->data);
        Show(Part::Data);
    } else if (assets_ && last && last->asset) {
        static_cast<void>(assets_->GoTo(*last->asset));
        Show(Part::Assets);
    }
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
    if (!wanted_ || !wanted_->said || Saving()) return; // a save takes in what is open
    const std::string id = std::move(wanted_->map);
    const bool byItself = wanted_->byItself;
    const auto at = std::move(wanted_->at);
    wanted_.reset();
    if (byItself && !(map_ && map_->IsToReopen())) return; // changed since
    if (const auto dropped = byItself ? std::nullopt : std::exchange(changing_, std::nullopt)) PanelOf(dropped->of).Refused({{.message = Phrase{"maps.left", {}}}});
    Remember();
    Closed();
    auto map = level::gui::LevelWindow::Open(project_, *workspace_, id);
    if (!map && byItself) {
        map_->NotReopened(Base::Describe(map.error()));
        return;
    }
    map_.reset();
    ForgetPlaying(); // from a place in it
    picture.Clear();
    if (!map) {
        notOpened_ = NotOpened{id, Base::Describe(map.error())};
        return;
    }
    notOpened_.reset();
    map_ = std::move(*map);
    if (data_ && data_->Has(map_->Document().Map().file)) map_->Use(FileOf(map_->Document().Map()));
    if (const auto last = ReadLastView(*workspace_)) map_->LookFrom(*last);
    if (at && map_->GoTo(*at)) showsProperties_ = true;
}

void EditorWindow::Remember() {
    if (!workspace_) return;
    LastView last = ReadLastView(*workspace_).value_or(LastView{});
    const bool hasLooked = map_ && map_->WriteView(last);
    if (!hasLooked && !data_ && !assets_) return;
    last.data = ShowsData() ? std::optional(data_->Place()) : std::nullopt;
    last.asset = ShowsAssets() ? std::optional(assets_->Place()) : std::nullopt;
    // Not kept, the next time begins with the whole map: nothing of the game's is lost.
    static_cast<void>(WriteLastView(*workspace_, last));
}

void EditorWindow::Closed() {
    if (map_ && !leavesBackup_) map_->GiveUp();
}

void EditorWindow::ShutDown() {
    save_.reset(); // its answer would come to what is written here
    wantsSave_ = false;
    changing_.reset();
    // There is no window to say it on any more.
    const auto isDone = [](const Result<void>& done) {
        if (!done) Base::Log(Base::LogLevel::Error, "editor", "not kept: " + Base::Describe(done.error()));
        return done.has_value();
    };
    const auto keep = [&](Savable& part) { return isDone(KeepDrafts(part, WorkspaceOf(*GameOfOpen()))); };
    if (map_) {
        map_->LookAway(); // what is typed so far is kept as well
        Savable& part = map_->SaveBegins();
        // Another's draft may be there, or the content's folder be read only: the backup is in neither's way.
        if (map_->Document().WhereKept() == KeptIn::Nowhere && !keep(part)) {
            leavesBackup_ = true; // the one of before as well, should this one not be written
            static_cast<void>(isDone(map_->BackUpNow()));
        }
    }
    if (data_) {
        Savable& part = data_->SaveBegins();
        if (!data_->Document().Unkept().empty()) static_cast<void>(keep(part));
    }
}

void EditorWindow::CloseMap() {
    Remember();
    Closed();
    map_.reset();
    data_.reset();
    assets_.reset();
    preview_.Stop(GYO::Engine::Time::Now());
    shown_ = Part::Maps;
    // What goes on is about what was open.
    changing_.reset();
    newMap_ = {};
    removeMap_ = {};
    terrain_ = {};
    written_.clear();
    save_.reset();
    wantsSave_ = false;
    check_ = {};
    ForgetPlaying();
    playProblems_.clear();
    for (const auto& play : plays_) play->GiveUp();
    std::ranges::move(std::exchange(plays_, {}), std::back_inserter(otherPlays_));
}

Workspace EditorWindow::WorkspaceOf(const Project& project) const { return {paths_.userFolder, project.description.product, project.folder, project.content}; }

void EditorWindow::ReadData() {
    const std::string place = data_ ? data_->Place() : std::string();
    data_.reset();
    if (!project_->description.records.empty()) data_.emplace(project_, *workspace_);
    if (data_) data_->GoTo(place);
    if (!HasDataPages() && ShowsData()) shown_ = Part::Maps;
}

void EditorWindow::ReadAssets() {
    noAssets_.clear();
    if (project_->description.assets.empty()) {
        assets_.reset();
    } else if (assets_) {
        // The game was read a moment ago, with these: what does not go is read again with the next change.
        const auto followed = assets_->Follow(project_);
        noAssets_ = followed ? std::string() : Base::Describe(followed.error());
    } else {
        assets::gui::AssetsWindow::Elsewhere elsewhere;
        elsewhere.open = [this] { return OpenTexts(); };
        elsewhere.nameOf = [this](const gui::Speech& speech, const assets::Use& use) {
            const auto map = std::ranges::find(project_->maps, std::optional(use.path), &MapEntry::scene);
            return map != project_->maps.end() ? map->id : data_ ? data_->NameAt(speech, use.path) : std::string();
        };
        auto assets = assets::gui::AssetsWindow::Open(project_, *workspace_, std::move(elsewhere), settings_.author);
        if (assets) assets_.emplace(std::move(*assets));
        else noAssets_ = Base::Describe(assets.error());
    }
    if (!assets_ && ShowsAssets()) shown_ = Part::Maps;
}

level::gui::MapFile EditorWindow::FileOf(const MapEntry& map) {
    // The data may be read again while the map stays open.
    level::gui::MapFile its;
    its.read = [this, file = map.file]() -> std::optional<MapEntry> {
        const data::Entry* const entry = data_ ? data_->Document().All().EntryAt(file) : nullptr;
        if (entry == nullptr || !entry->content) return std::nullopt;
        auto now = MapIn(*entry->content->Root().AsObject(), file);
        return now ? std::optional(std::move(*now)) : std::nullopt;
    };
    its.change = [this, file = map.file](const std::vector<level::gui::StartEdit>& edits) {
        return data_->Change(file, [&](data::Documents& documents) { return ChangeStarts(documents, file, edits); });
    };
    its.steps = [this, file = map.file] {
        if (!data_) return level::gui::Steps{};
        const data::Documents& documents = data_->Document();
        return level::gui::Steps{documents.CanUndo(file) ? documents.StepOf(file) : 0, documents.NextStepOf(file)};
    };
    its.undo = [this, file = map.file] { return data_ && data_->UndoIn(file); };
    its.redo = [this, file = map.file] { return data_ && data_->RedoIn(file); };
    its.isEdited = [this, file = map.file] { return data_ && data_->IsEditing(file); };
    its.endEdit = [this, file = map.file] {
        if (data_ && data_->IsEditing(file)) data_->EndEdit();
    };
    return its;
}

void EditorWindow::ShareRecords() {
    if (!data_ || data_->Document().IsDragged() || (map_ && map_->IsBusy())) return;
    const std::shared_ptr<const data::Records>& records = data_->Document().AllAsNow();
    if (records == shared_ && project_->recordAt) return;
    shared_ = records;
    // The other lists are the project's.
    const ListIds& now = records->Lists();
    ListIds lists = project_->lists;
    for (const RecordKind& kind : project_->description.records) {
        for (const bool byFile : {false, true}) {
            const std::string key = ListKey(kind.name, byFile);
            if (const auto list = now.find(key); list != now.end()) lists.insert_or_assign(key, list->second);
            else lists.erase(key);
        }
    }
    auto project = std::make_shared<Project>(*project_);
    project->lists = std::move(lists);
    project->recordAt = [records](const std::string& list, const bool byFile, const std::string_view value) { return records->At()(list, byFile, value); };
    project_ = std::move(project);
    if (map_) map_->Follow(project_);
}

void EditorWindow::Show(const Part part) {
    if (part == shown_ || (part == Part::Data && !HasDataPages()) || (part == Part::Assets && !assets_)) return;
    if (map_ && shown_ == Part::Maps) map_->LookAway();
    if (part == Part::Assets) assets_->LookAgain();
    if (ShowsAssets()) preview_.Stop(GYO::Engine::Time::Now()); // nothing there would stop it
    shown_ = part;
}

void EditorWindow::GoTo(const Problem& problem) {
    const bool isInView = map_ && map_->IsOfStart(problem); // and not a row of the map's settings
    if (!isInView && data_ && data_->GoTo(problem.path, problem.member)) return Show(Part::Data);
    if (assets_ && assets_->GoTo(problem.path)) {
        showsProperties_ = true;
        return Show(Part::Assets);
    }
    if (map_ && map_->GoTo(problem)) {
        showsProperties_ = true; // what is wrong is at the field
        return Show(Part::Maps);
    }
    const auto map = std::ranges::find_if(project_->maps, [&](const MapEntry& any) { return any.scene && *any.scene == problem.path; });
    if (map == project_->maps.end()) return;
    if (map_ && map_->Document().Map().id == map->id) return Show(Part::Maps);
    leaving_ = Leaving{.to = Leaving::To::Map, .name = map->id, .at = problem};
}

void EditorWindow::Listen(const data::gui::DataWindow::Sound& sound) {
    const auto path = project_->PathOfId(sound.id);
    if (!path) return data_->NotHeard(sound.id);
    const auto file = ReadText(project_->PathOf(*path));
    if (!file) return data_->NotHeard(Base::Describe(file.error()));
    auto clip = assets::ReadSound(*file);
    if (!clip) return data_->NotHeard(*path + ": " + Base::Describe(clip.error()));
    preview_.Play(std::move(*clip), std::min(static_cast<float>(sound.gain), Audio::kMaxGain), GYO::Engine::Time::Now());
    if (preview_.Problem()) data_->NotHeard(*preview_.Problem());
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
    if (!rereads_ || Saving() || (map_ && map_->IsBusy())) return;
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
    workspace_ = WorkspaceOf(*project_);
    CompareDescription();
    if (!data_ || data_->Document().IsUntouched()) ReadData();
    else data_->Follow(*project_, written_);
    written_.clear();
    ReadAssets();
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
    if (data_) data_->AskAgain();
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
    if (!noAssets_.empty()) all.push_back({.message = Phrase{"asset.none_read", {}}, .detail = noAssets_});
    all.insert(all.end(), playProblems_.begin(), playProblems_.end());
    return all;
}

void EditorWindow::AskFolder(Frame& frame, const Purpose::Of of) {
    W::ShowFileDialog request;
    request.kind = W::FileDialogKind::OpenFolder;
    dialogError_.reset();
    notABuild_.reset();
    frame.dialogs.Send(dialogs_.Ask(frame.tags, {of}, std::move(request)));
}

void EditorWindow::AskFile(const gui::Speech& speech, Frame& frame, assets::gui::AssetsWindow::Wish wish) {
    W::ShowFileDialog request;
    request.kind = wish.to == assets::gui::AssetsWindow::Wish::To::Export ? W::FileDialogKind::SaveFile : W::FileDialogKind::OpenFile;
    request.filters = {{speech("asset.files", {{"extension", wish.extension}}), {wish.extension}}};
    request.defaultLocation = wish.name;
    dialogError_.reset();
    frame.dialogs.Send(dialogs_.Ask(frame.tags, {Purpose::Of::Asset, std::move(wish)}, std::move(request)));
}

void EditorWindow::AskTerrainFile(const gui::Speech& speech, Frame& frame) {
    W::ShowFileDialog request;
    request.kind = W::FileDialogKind::OpenFile;
    request.filters = {{speech("terrain.files"), {"gox"}}};
    dialogError_.reset();
    frame.dialogs.Send(dialogs_.Ask(frame.tags, {Purpose::Of::Terrain}, std::move(request)));
}

void EditorWindow::Answer(const W::FileDialogResult& result) {
    const auto answer = dialogs_.Take(result);
    if (!answer) return;
    dialogError_ = answer->outcome == W::FileDialogOutcome::Failed ? std::optional(answer->error) : std::nullopt;
    if (answer->outcome != W::FileDialogOutcome::Chosen) return;
    if (answer->purpose.of == Purpose::Of::GameFolder) {
        leaving_ = Leaving{Leaving::To::Game, answer->path};
    } else if (answer->purpose.of == Purpose::Of::BuildFolder) {
        ChooseBuild(OneSpelling(answer->path));
    } else if (answer->purpose.of == Purpose::Of::Terrain) {
        terrain_.Give(answer->path);
    } else if (assets_) {
        assets_->Give(*answer->purpose.wish, answer->path);
        showsProperties_ = true; // who made it is asked there
        Show(Part::Assets);
    }
}

// ---- which maps the game has

std::vector<Candidate> EditorWindow::OpenTexts() const {
    std::vector<Candidate> open = data_ ? data_->Document().Changed() : std::vector<Candidate>();
    if (auto map = map_ ? std::optional(map_->Document().Written()) : std::nullopt; map && *map) open.push_back(std::move(**map));
    return open;
}

level::gui::ChangePanel& EditorWindow::PanelOf(const Of of) {
    switch (of) {
    case Of::NewMap: break;
    case Of::RemoveMap: return removeMap_;
    case Of::Terrain: return terrain_;
    }
    return newMap_;
}

void EditorWindow::Change(const std::string& map, const Of of, std::vector<std::string> files, PlanChange plan) {
    for (const Of any : {Of::NewMap, Of::RemoveMap, Of::Terrain}) PanelOf(any).Forget();
    if (const auto open = NotInGame(files); !open.empty()) return PanelOf(of).Refused({level::SaveFirst(open)});
    auto work = [plan = std::move(plan), ask = EachInItsTime(editor::AskGame(project_, *workspace_))] { return plan(ask); };
    using Work = Background<level::MapPlan>;
    changing_.emplace(Changing{map, of, std::move(files), Work(std::move(work), kChangeLimit, Work::Clock::now())});
}

void EditorWindow::AskNewMap(const level::NewMapRequest& asked) {
    Change(asked.id, Of::NewMap, level::ListsOfMaps(*project_->description.newMap), [project = project_, workspace = *workspace_, asked](const PendingSave::Ask& ask) { return level::PlanNewMap(*project, workspace, asked, ask); });
}

void EditorWindow::AskRemoveMap(const std::string& map) {
    Change(map, Of::RemoveMap, level::ListsOfMaps(*project_->description.newMap), [project = project_, workspace = *workspace_, map, open = OpenTexts()](const PendingSave::Ask& ask) {
        return level::PlanRemoveMap(*project, workspace, map, open, ask);
    });
}

void EditorWindow::AskTerrain(const level::TerrainRequest& asked) {
    LastView last = ReadLastView(*workspace_).value_or(LastView{});
    last.terrains.insert_or_assign(asked.map, asked.file);
    static_cast<void>(WriteLastView(*workspace_, last)); // not kept, it is chosen again the next time
    std::vector<std::string> files;
    const auto map = std::ranges::find(project_->maps, asked.map, &MapEntry::id);
    if (map != project_->maps.end()) {
        files.push_back(map->file);
        if (map->scene) files.push_back(*map->scene);
    }
    Change(asked.map, Of::Terrain, std::move(files), [project = project_, workspace = *workspace_, asked](const PendingSave::Ask& ask) {
        return level::PlanTerrain(*project, workspace, asked, ask);
    });
}

void EditorWindow::WriteChange(const Background<level::MapPlan>::Clock::time_point now) {
    if (!changing_) return;
    if (auto plan = changing_->work.Poll(now)) changing_->plan.emplace(std::move(*plan));
    // As when the game's files are read again, which follows; not when another map is about to open, which drops this.
    const bool goesOn = wanted_ && !wanted_->byItself;
    if (!changing_->plan || goesOn || Saving() || leaving_ || (map_ && map_->IsBusy()) || (data_ && data_->Document().IsDragged())) return;
    const Changing ended = *std::exchange(changing_, std::nullopt);
    level::gui::ChangePanel& panel = PanelOf(ended.of);
    const auto failed = [&](const char* const word, const Error& error) { panel.Refused({{.message = Phrase{word, {}}, .detail = Base::Describe(error)}}); };
    if (!*ended.plan) return failed("maps.failed", ended.plan->error());
    const level::MapPlan& plan = **ended.plan;
    if (!plan.change) return panel.Refused(plan.problems);
    // Changed while the game was asked.
    if (const auto open = NotInGame(ended.files); !open.empty()) return panel.Refused({level::SaveFirst(open)});
    // What is not saved is to go with it.
    if (const auto own = map_ ? std::optional(map_->Document().Written()) : std::nullopt; own && !*own) return failed("maps.failed", own->error());
    const auto steps = level::StepsOf(*plan.change, *project_, *workspace_, OpenTexts());
    if (!steps) return failed(steps.error().code == ErrorCode::ChangedOutside ? "maps.changed" : "maps.failed", steps.error());
    const auto done = level::Do(*steps);
    // Whatever became of it: what is open would be of files that are others by now.
    for (const auto& [path, version] : plan.change->there) written_.push_back(path);
    rereads_ = true;
    // With no steps back: they would lead to places of the ground before.
    if (ended.of == Of::Terrain && IsShown(ended.map)) OpenMap(ended.map);
    if (!done) {
        // Once more would not find any of it to be done, and would not say it.
        Problems why{{.message = Phrase{"maps.stopped", {}}, .detail = Base::Describe(done.error())}};
        for (const Phrase& note : plan.change->notes) why.push_back({.severity = Severity::Warning, .message = note});
        return panel.Refused(std::move(why));
    }
    panel.Done(plan.change->done, plan.change->notes);
    // A new one, too, may be over what is left of one that is still open.
    const bool isClosed = !plan.change->gone.empty() && CloseGone(ended.map);
    if (ended.of == Of::NewMap) {
        if (!map_ || map_->Document().Map().id != ended.map) leaving_ = Leaving{Leaving::To::Map, ended.map};
    } else if (isClosed) {
        const auto next = std::ranges::find_if(project_->maps, [&](const MapEntry& any) { return any.scene.has_value() && any.id != ended.map; });
        if (next != project_->maps.end()) OpenMap(next->id);
    }
}

bool EditorWindow::IsShown(const std::string& map) const { return map_ ? map_->Document().Map().id == map : notOpened_ && notOpened_->map == map; }

bool EditorWindow::CloseGone(const std::string& map) {
    if (!IsShown(map)) return false;
    // Its files were moved in this very frame. From here on it would write a backup and save into the game again.
    Closed();
    map_.reset();
    notOpened_.reset();
    ForgetPlaying(); // from a place in it
    return true;
}

// ---- saving, and what the game says

std::shared_ptr<const Project> EditorWindow::GameOfOpen() const { return map_ ? map_->Document().Shared() : project_; }

KeptIn EditorWindow::WhereKept(const bool ofMapAlone) const {
    const KeptIn map = map_ ? map_->Document().WhereKept() : KeptIn::File;
    return data_ && !ofMapAlone ? std::max(map, data_->WhereKept()) : map;
}

void EditorWindow::Save() {
    if (map_) map_->Save(); // which has what is typed to take in first
    else wantsSave_ = true;
}

void EditorWindow::BeginSave(const SharedSave::Clock::time_point now) {
    if (save_ && save_->Going()) return;
    if (map_ && map_->TakeSaveRequest()) wantsSave_ = true;
    if (!std::exchange(wantsSave_, false)) return;
    isAllSaved_ = false;
    const auto project = GameOfOpen();
    const Workspace workspace = WorkspaceOf(*project);
    std::vector<Savable*> parts;
    if (map_) parts.push_back(&map_->SaveBegins());
    if (data_) parts.push_back(&data_->SaveBegins());
    save_.emplace(project, workspace, &data::PlanSave);
    const auto begun = save_->Begin(parts, editor::AskGame(project, workspace), now);
    if (begun) return;
    if (map_) map_->NotSaved(begun.error());
    if (data_) data_->NotSaved(begun.error());
    // Which of the two versions of the map's draft is asked there.
    if (begun.error().code == ErrorCode::ChangedOutside) Show(Part::Maps);
}

void EditorWindow::HearGame(const SharedSave::Clock::time_point now) {
    // What the game says of the data's files is said there.
    const auto isData = [&](const Problem& problem) { return data_ && data_->Has(problem.path); };
    const auto without = [](CheckAnswer& answer, const auto& those) {
        for (Problems* const said : {&answer.problems, &answer.warnings}) std::erase_if(*said, those);
    };
    if (const auto answer = check_.Poll(now)) {
        Result<CheckAnswer> ofMap = *answer;
        Result<CheckAnswer> ofData = *answer;
        if (ofMap) without(*ofMap, isData);
        if (ofData && map_) without(*ofData, std::not_fn(isData));
        if (map_) map_->Hear(ofMap);
        if (data_) data_->Hear(ofData);
    }
    std::vector<Savable*> parts;
    if (map_) parts.push_back(&map_->Part());
    if (data_) parts.push_back(&data_->Part());
    auto outcomes = save_ ? save_->Poll(parts, now) : std::nullopt;
    if (!outcomes) return;
    isAllSaved_ = std::ranges::all_of(*outcomes, [](const auto& one) { return one.second && one.second->state == SaveState::Saved; });
    if (data_) data_->Saved(*outcomes);
    for (auto& [path, outcome] : *outcomes) {
        if (outcome && outcome->answer && *outcome->answer) without(**outcome->answer, isData);
    }
    if (map_) map_->Saved(*outcomes);
}

void EditorWindow::AskGame(const GameCheck::Clock::time_point now) {
    const bool wants = (map_ && map_->WantsCheck()) || (data_ && data_->WantsCheck());
    // One that hangs is not begun again and again.
    if (!wants || Saving() || check_.Going() || check_.Hangs()) return;
    std::vector<Candidate> candidates;
    if (data_) candidates = data_->Asked();
    if (map_) {
        if (auto map = map_->Asked()) candidates.push_back(std::move(*map));
    }
    const auto project = GameOfOpen();
    const auto begun = check_.Begin(editor::AskGame(project, WorkspaceOf(*project)), std::move(candidates), now);
    GYO_ASSERT(begun.has_value()); // none goes on
}

// ---- playing

void EditorWindow::ForgetPlaying() {
    toPlay_.reset();
    asksToPlay_ = false;
    isAllSaved_ = false;
    playSaid_.reset();
}

std::vector<std::unique_ptr<editor::Play>> EditorWindow::TakePlays() {
    std::ranges::move(std::exchange(otherPlays_, {}), std::back_inserter(plays_));
    for (const auto& play : plays_) play->GiveUp(); // all of them, before one is waited for
    return std::exchange(plays_, {});
}

bool EditorWindow::Starting() const {
    return (toPlay_ && !asksToPlay_) || std::ranges::any_of(plays_, [](const auto& play) { return !play->HasBegun(); });
}

bool EditorWindow::CanPlay() const { return map_ && !wanted_ && !refused_ && !Starting(); }

void EditorWindow::Play() {
    if (!CanPlay()) return;
    ForgetPlaying();
    toPlay_ = map_->PlayFrom();
    if (!toPlay_) playSaid_ = Phrase{"play.no_room", {}};
    else if (WhereKept() != KeptIn::File) Save();
}

void EditorWindow::BeginPlay() {
    if (!toPlay_ || Saving()) return;
    // What was changed while it was saved is not of this game.
    const bool isInGame = WhereKept() == KeptIn::File || (isAllSaved_ && (!data_ || data_->Document().Drafted().empty()));
    if (asksToPlay_ && isInGame) ForgetPlaying(); // they were put right, and saved for that
    else if (isInGame) StartGame();
    else asksToPlay_ = true;
}

void EditorWindow::StartGame() {
    PlayRequest from = std::move(*toPlay_);
    ForgetPlaying();
    playProblems_.clear();
    const auto project = GameOfOpen();
    const Workspace workspace = WorkspaceOf(*project);
    plays_.push_back(std::make_unique<editor::Play>([project, workspace] { return BuildToAsk(*project, workspace); }, std::move(from), workspace.WorkFolder()));
}

void EditorWindow::HearPlays(const editor::Play::Clock::time_point now) {
    const auto wrong = [&](const char* word, const Error& error) {
        playProblems_.push_back({.severity = Severity::Warning, .message = Phrase{word, {}}, .detail = Base::Describe(error)});
        showsProblems_ = true; // nothing else is seen of it
    };
    for (const auto& play : plays_) {
        const editor::Play::News news = play->Hear(now);
        if (news.notUpdated) wrong("play.not_updated", *news.notUpdated);
        if (news.begun && news.begun->moved) playSaid_ = Phrase{"play.moved", {}};
        if (!news.failed) continue;
        wrong(play->HasBegun() ? "play.broke" : news.failed->code == ErrorCode::NotBuilt ? "play.not_built" : "play.not_started", *news.failed);
    }
    for (const auto& play : otherPlays_) static_cast<void>(play->Hear(now));
    for (auto* const plays : {&plays_, &otherPlays_}) std::erase_if(*plays, [](const auto& play) { return play->IsOver(); });
}

std::vector<std::string> EditorWindow::NotInGame() const {
    std::vector<std::string> files;
    if (WhereKept(true) != KeptIn::File) files.push_back(*map_->Document().Map().scene);
    if (data_) {
        for (const auto& some : {data_->Document().Unkept(), data_->Document().Drafted()}) files.insert(files.end(), some.begin(), some.end());
    }
    std::ranges::sort(files);
    const auto twice = std::ranges::unique(files);
    files.erase(twice.begin(), twice.end());
    return files;
}

std::vector<std::string> EditorWindow::NotInGame(const std::span<const std::string> files) const {
    std::vector<std::string> some = NotInGame();
    std::erase_if(some, [&](const std::string& file) { return std::ranges::find(files, file) == files.end(); });
    return some;
}

void EditorWindow::DrawPlaySaid(const gui::Speech& speech) {
    if (!playSaid_ && !asksToPlay_) return;
    ImGui::BeginChild("play", {0, 0}, ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY);
    if (asksToPlay_) {
        gui::ColoredWrapped(color::kWarning, speech("play.drafts", {{"files", Listed(NotInGame())}}));
        const bool fixes = ImGui::Button((speech("play.fix_first") + "###fix").c_str());
        gui::BesideIfRoom(speech("play.without"));
        const bool plays = ImGui::Button((speech("play.without") + "###without").c_str());
        if (plays) {
            StartGame();
        } else if (fixes) {
            ForgetPlaying();
            showsProblems_ = true;
        }
    } else {
        if (gui::IconButton("close", speech("play.close"), "###close")) playSaid_.reset();
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        if (playSaid_) gui::ColoredWrapped(color::kWarning, speech(playSaid_->word));
    }
    ImGui::EndChild();
}

// ---- unsaved changes

void EditorWindow::Leave(TW::CloseGuard& guard) {
    // A save that goes on ends first: left, it would stay a draft.
    if (!leaving_ || Saving()) return;
    if (leaving_->asked ? !guard.TakeReplace() : !guard.ReplaceRequested()) {
        leaving_->asked = guard.AskingBeforeReplace() || guard.Saving();
        if (!leaving_->asked) leaving_.reset(); // the answer was to stay
        return;
    }
    Leaving to = *std::exchange(leaving_, std::nullopt);
    if (to.to == Leaving::To::Game) return OpenGame(to.name);
    OpenMap(to.name);
    wanted_->at = std::move(to.at);
    Show(Part::Maps);
}

void EditorWindow::Guard(const gui::Speech& speech, TW::CloseGuard& guard) {
    // The data stays open when one goes to another map.
    const bool isMapAlone = leaving_ && leaving_->to == Leaving::To::Map;
    const KeptIn kept = WhereKept(isMapAlone);
    // Until a save has ended it is only a draft, which one who pressed save does not expect.
    guard.SetUnsaved(Saving() || kept == KeptIn::Nowhere);
    const bool saysData = !isMapAlone && data_ && data_->WhereKept() == KeptIn::Nowhere;
    const bool saysMap = !saysData || WhereKept(true) == KeptIn::Nowhere;
    const std::string message = (saysMap ? speech("leave.message") : "") + (saysMap && saysData ? "\n" : "") + (saysData ? speech("leave.data") : "");
    guard.SetText({message, speech("leave.title"), speech("leave.save"), speech("leave.discard"), speech("leave.stay")});
    guard.OfferSave(true);
    if (!map_ && !data_) return;
    const bool isInFile = !Saving() && kept == KeptIn::File;
    // Saved by now: what was asked about is no more, and one goes on.
    if (guard.Asking() && isInFile) guard.Answer(TW::CloseAnswer::Discard);
    if (guard.TakeSaveRequest()) Save();
    // A draft is enough for another map to open. The editor does not close on one: why the game has not got it would not
    // be seen. Asked again, it closes.
    if (guard.Saving() && !Saving()) guard.SaveDone(isInFile || (leaving_ && !guard.Unsaved()));
}

void EditorWindow::UseKeys() {
    const ImGuiIO& io = ImGui::GetIO();
    // Not of what one does not see.
    if (!(map_ || data_ || assets_) || refused_ || !(io.KeyCtrl || io.KeySuper)) return;
    const auto pressed = [](const ImGuiKey key) { return ImGui::IsKeyPressed(key, false); };
    if (pressed(ImGuiKey_S)) Save();
    const bool isAsked = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup);
    if (pressed(ImGuiKey_P) && !isAsked) Play();
    if (io.WantTextInput || isAsked) return; // the text's own
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) return; // it has hold of something
    const auto step = [&](auto& shown) {
        if (pressed(ImGuiKey_Y) || (io.KeyShift && pressed(ImGuiKey_Z))) shown.Redo();
        else if (pressed(ImGuiKey_Z)) shown.Undo();
    };
    if (ShowsData()) step(*data_);
    else if (ShowsAssets() && !Saving()) step(*assets_);
    else if (shown_ == Part::Maps && map_) step(*map_);
}

// ---- the window

void EditorWindow::Draw(Frame& frame) {
    if (!std::exchange(looks_, true)) gui::ApplyLook();
    const gui::Speech speech{AllWords(), settings_.language};
    const auto now = Watch::Clock::now();
    WriteChange(now); // then the game is read again at once
    LookOutside(now);
    HearDescription(now);
    HearGame(now);
    if (map_) map_->Update(now);
    if (data_) data_->Update(ImGui::GetIO().DeltaTime);
    if (data_) data_->CanListen(preview_.CanPlay());
    preview_.Update(GYO::Engine::Time::Now());
    ShareRecords();
    AskGame(now);
    UseKeys();
    Guard(speech, frame.guard);
    BeginSave(now);
    HearPlays(now);
    BeginPlay();
    Leave(frame.guard);
    ReadWanted(frame.picture);
    for (gui::CameraPicture* const picture : {static_cast<gui::CameraPicture*>(&frame.picture), &frame.stage.before, &frame.stage.after}) picture->eye.reset();
    pictures_.Update();
    const ImGuiViewport& all = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(all.WorkPos);
    ImGui::SetNextWindowSize(all.WorkSize);
    // Its place is not kept, but it cannot say so: how its tables are sorted would not be either.
    constexpr ImGuiWindowFlags kWhole =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
    const bool drawn = ImGui::Begin("editor", nullptr, kWhole);
    ImGui::PopStyleVar(2);
    if (drawn) {
        // A folder that is no game is said over what is open, until the next one or a click on the game's own name.
        if (project_ && !refused_) {
            DrawBar(speech, frame);
            if (chosenBuild_ && !build_) DrawBuildGone(speech, frame);
            DrawPlaySaid(speech);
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
    if (ImGui::Button(speech("start.choose").c_str())) AskFolder(frame, Purpose::Of::GameFolder);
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
    const std::string title = project_->description.title;
    const float width = std::clamp(ImGui::GetWindowWidth() - besideGame_, 120.0F, 220.0F);
    const std::string shown = gui::Shortened(title, width - ImGui::GetFrameHeight() - 2 * ImGui::GetStyle().FramePadding.x);
    ImGui::SetNextItemWidth(width);
    if (ImGui::BeginCombo("##game", shown.c_str(), ImGuiComboFlags_HeightLargest)) {
        DrawGameMenu(speech, frame);
        ImGui::EndCombo();
    } else if (shown != title) {
        ImGui::SetItemTooltip("%s", title.c_str());
    }
    const float game = ImGui::GetItemRectMax().x;
    ImGui::SameLine(0, kApart);
    DrawWorkspaces(speech);
    const float workspaces = ImGui::GetItemRectMax().x - game;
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
    besideGame_ = workspaces + kApart + kStateApart + stateWidth_ + 2 * ImGui::GetStyle().WindowPadding.x;
    if (isBelow) saidBelow_ = say();
    saidBelow_ = saidBelow_ && needed + kStateApart + stateWidth_ + ImGui::GetStyle().WindowPadding.x > ImGui::GetWindowWidth();
    ImGui::EndChild();
}

void EditorWindow::DrawWorkspaces(const gui::Speech& speech) {
    if (!HasDataPages() && !assets_) { // there is nothing to choose
        ImGui::AlignTextToFramePadding();
        gui::Colored(color::kGreen, speech("window.map"));
        return;
    }
    const auto workspace = [&](const char* word, const ImU32 color, const Part part) {
        if (part != Part::Maps) ImGui::SameLine();
        if (gui::ChoiceButton(speech(word) + "###" + word, shown_ == part, color)) Show(part);
    };
    workspace("window.map", color::kGreen, Part::Maps);
    if (HasDataPages()) workspace("window.data", color::kBlue, Part::Data);
    if (assets_) workspace("window.assets", color::kOrange, Part::Assets);
    if (!ShowsData()) return;
    const auto arrow = [&](const char* icon, const char* word, const bool can) {
        ImGui::SameLine();
        ImGui::BeginDisabled(!can);
        const bool pressed = gui::IconButton(icon, speech(word), std::string("###") + word);
        ImGui::EndDisabled();
        return pressed;
    };
    if (arrow("back", "window.back", data_->CanGoBack())) data_->GoBack();
    if (arrow("forward", "window.on", data_->CanGoOn())) data_->GoOn();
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
    const std::size_t count = game.size() + (map_ ? map_->Wrong().size() : 0) + (data_ ? data_->Wrong().size() : 0) + (assets_ ? assets_->Wrong().size() : 0);
    const std::string problems = count == 0 ? speech("window.no_problems") : speech("window.problems", {{"count", std::to_string(count)}});
    const KeptIn kept = WhereKept();
    const bool isOpen = map_ || data_ || assets_;
    const char* const now = Saving() ? "window.saving" : Starting() ? "play.starting" : kept == KeptIn::File ? "save.done" : kept == KeptIn::Draft ? "window.draft" : "window.unsaved";
    const std::string where = isOpen ? speech(now) : std::string();
    // At the right, or after what is said at the left when that reaches so far.
    ImGui::SameLine(0, kStateApart);
    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - stateWidth_ - ImGui::GetStyle().WindowPadding.x));
    ImGui::BeginGroup();
    const bool isSevere = severe(game) || (map_ && severe(map_->Wrong())) || (data_ && severe(data_->Wrong())) || (assets_ && severe(assets_->Wrong()));
    ImGui::PushStyleColor(ImGuiCol_Text, count == 0 ? color::kGreen : isSevere ? color::kError : color::kWarning);
    const std::string shown = problems + "###problems";
    if (count == 0 ? gui::IconTextButton("check", shown) : ImGui::Button(shown.c_str())) showsProblems_ = !showsProblems_;
    ImGui::PopStyleColor();
    if (isOpen) {
        ImGui::SameLine(0, kStateApart);
        gui::Colored(kept == KeptIn::File ? color::kMuted : color::kWarning, where);
        const auto button = [&](const char* word, const bool can) {
            ImGui::SameLine();
            ImGui::BeginDisabled(!can);
            const bool pressed = ImGui::Button((speech(word) + "###" + word).c_str());
            ImGui::EndDisabled();
            return pressed;
        };
        const bool undoes = button("window.undo", ShowsData() ? data_->CanUndo() : ShowsAssets() ? !Saving() && assets_->CanUndo() : map_ && map_->CanUndo());
        const bool redoes = button("window.redo", ShowsData() ? data_->CanRedo() : ShowsAssets() ? !Saving() && assets_->CanRedo() : map_ && map_->CanRedo());
        if (undoes) ShowsData() ? data_->Undo() : ShowsAssets() ? assets_->Undo() : map_->Undo();
        if (redoes) ShowsData() ? data_->Redo() : ShowsAssets() ? assets_->Redo() : map_->Redo();
        // A draft may have become what the game takes, by a change to another file.
        if (button("window.save", kept != KeptIn::File && !Saving())) Save();
        ImGui::SameLine();
        ImGui::BeginDisabled(!CanPlay());
        ImGui::PushStyleColor(ImGuiCol_Text, color::kGreen);
        const bool plays = gui::IconTextButton("play", speech("play.play") + "###play");
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("%s", speech("play.what", {{"key", std::string(gui::kCommandKey) + "+P"}}).c_str());
        ImGui::EndDisabled();
        if (plays) Play();
    }
    ImGui::EndGroup();
    stateWidth_ = ImGui::GetItemRectSize().x;
}

void EditorWindow::DrawProblems(const gui::Speech& speech) {
    ImGui::BeginChild("problems", {0, kProblemsHeight}, ImGuiChildFlags_AlwaysUseWindowPadding);
    DrawProjectProblems(speech);
    if (GameProblems().empty() && (!map_ || map_->Wrong().empty()) && (!data_ || data_->Wrong().empty()) && (!assets_ || assets_->Wrong().empty())) gui::Colored(color::kMuted, speech("window.no_problems"));
    const Problem* clicked = map_ ? map_->DrawProblems(speech) : nullptr;
    if (data_) {
        if (const Problem* const ofData = data_->DrawProblems(speech, !map_)) clicked = ofData;
    }
    if (assets_) {
        if (const Problem* const ofAssets = assets_->DrawProblems(speech)) clicked = ofAssets;
    }
    if (clicked != nullptr) GoTo(Problem(*clicked)); // the list it is in may become another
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
        // The open one is the last opened; a save may ask to open it again.
        if (ImGui::Selectable(folder.c_str(), folder == settings_.recent.front())) leaving_ = Leaving{Leaving::To::Game, folder};
    }
    if (ImGui::Selectable(speech("window.open_other").c_str())) AskFolder(frame, Purpose::Of::GameFolder);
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
    if (ImGui::MenuItem((speech("build.choose") + "###choose").c_str(), nullptr, chosenBuild_.has_value())) AskFolder(frame, Purpose::Of::BuildFolder);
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
    if (ImGui::Button((speech("build.choose") + "###choose").c_str())) AskFolder(frame, Purpose::Of::BuildFolder);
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

void EditorWindow::DrawMapChanges(const gui::Speech& speech, Frame& frame) {
    if (!project_->description.newMap) return;
    if (const auto asked = newMap_.Draw(speech, changing_.has_value())) AskNewMap(*asked);
    const std::string shown = map_ ? map_->Document().Map().id : notOpened_ ? notOpened_->map : std::string();
    const auto lastFile = [&](const std::string& map) {
        const auto last = ReadLastView(*workspace_);
        return last && last->terrains.contains(map) ? last->terrains.at(map) : std::string();
    };
    const auto wish = terrain_.Draw(speech, project_, shown, lastFile, changing_.has_value());
    if (wish.isForFile) AskTerrainFile(speech, frame);
    if (wish.request) AskTerrain(*wish.request);
    if (const auto gone = removeMap_.Draw(speech, shown, changing_.has_value())) AskRemoveMap(*gone);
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
    const float width = ImGui::GetContentRegionAvail().x;
    const std::size_t lines = ShowsData() ? gui::HintLines(data_->Hints(speech), width) : ShowsAssets() ? gui::HintLines(assets_->Hints(speech), width) : map_ ? level::gui::LevelWindow::HintLines(speech, width) : 1;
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
        ImGui::TableSetColumnEnabled(2, showsProperties_ && !ShowsData());
        if (ImGui::TableNextColumn()) {
            ImGui::BeginChild("list", {0, height}, ImGuiChildFlags_AlwaysUseWindowPadding);
            if (ShowsData()) {
                data_->DrawList(speech);
            } else if (ShowsAssets()) {
                ImGui::BeginDisabled(Saving()); // which writes the same catalogs
                assets_->DrawList(speech);
                ImGui::EndDisabled();
            } else {
                DrawMaps(speech);
                DrawMapChanges(speech, frame);
                if (map_) map_->DrawList(speech);
            }
            ImGui::EndChild();
        }
        ImGui::TableNextColumn();
        // The picture goes to the edges, text does not.
        const ImGuiChildFlags edges = (map_ && !wanted_) || shown_ != Part::Maps ? ImGuiChildFlags_None : ImGuiChildFlags_AlwaysUseWindowPadding;
        ImGui::BeginChild("view", {0, height}, edges, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        if (wanted_) wanted_->said = true; // the data's page has nothing to say of it
        if (ShowsData()) {
            // The button to the list is under it, not on its rows.
            ImGui::BeginChild("page", {0, height - ImGui::GetFrameHeight() - 2 * kSideMargin}, ImGuiChildFlags_AlwaysUseWindowPadding);
            if (const auto use = data_->DrawPage(speech)) GoTo({.path = use->path, .object = use->object, .member = use->member});
            if (const auto sound = data_->TakeSound()) Listen(*sound);
            ImGui::EndChild();
        } else if (ShowsAssets()) {
            assets::gui::Tools tools{frame.stage, pictures_, preview_};
            ImGui::BeginDisabled(Saving());
            assets_->DrawView(speech, tools);
            ImGui::EndDisabled();
        } else if (wanted_) {
            ImGui::TextUnformatted(speech("level.loading").c_str());
        } else if (map_) {
            map_->DrawView(speech, frame.picture);
        } else {
            DrawNoMap(speech);
        }
        DrawSideButtons(speech);
        ImGui::EndChild();
        if (ImGui::TableNextColumn()) {
            ImGui::BeginChild("properties", {0, height}, ImGuiChildFlags_AlwaysUseWindowPadding);
            if (ShowsAssets()) {
                ImGui::BeginDisabled(Saving());
                assets_->DrawProperties(speech, pictures_);
                ImGui::EndDisabled();
            } else if (map_) {
                map_->DrawProperties(speech, data_ ? data_->Referred() : gui::Referred{});
                const std::string file = map_->Document().Map().file;
                std::optional<data::Use> use;
                if (const auto start = data_ ? map_->ChosenStart() : std::nullopt) {
                    use = data_->DrawFieldsOf(speech, file, detail::JoinPlace(kSpawns, *start));
                } else if (data_ && map_->Chosen().empty() && !map_->ChosenLink()) {
                    use = data_->DrawFieldsOf(speech, file, {}, {std::string(kSpawns)}); // of the map itself: those are in the view
                }
                if (const auto sound = data_ ? data_->TakeSound() : std::nullopt) Listen(*sound);
                if (use) GoTo({.path = use->path, .object = use->object, .member = use->member});
            }
            ImGui::EndChild();
        }
        ImGui::EndTable();
    }
    if (assets_) {
        if (auto wish = assets_->TakeWish()) AskFile(speech, frame, std::move(*wish));
        if (const auto use = assets_->TakeUse()) GoTo({.path = use->path, .member = use->member});
        if (assets_->Author() != settings_.author) {
            settings_.author = assets_->Author();
            KeepSettings();
        }
    }
    if (showsProblems_) DrawProblems(speech);
    if (!map_ && shown_ == Part::Maps) return;
    ImGui::SetCursorPos({0, ImGui::GetCursorPosY() + 9});
    gui::DrawHints(ShowsData() ? data_->Hints(speech) : ShowsAssets() ? assets_->Hints(speech) : map_->Hints(speech));
}

void EditorWindow::DrawSideButtons(const gui::Speech& speech) {
    const float side = ImGui::GetFrameHeight();
    const ImVec2 low = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const auto button = [&](const char* name, const float x, const ImGuiDir away, const ImGuiDir back, bool& shows) {
        ImGui::SetCursorScreenPos({x, low.y + size.y - side - kSideMargin});
        if (ImGui::ArrowButton(name, shows ? away : back)) shows = !shows;
        ImGui::SetItemTooltip("%s", speech(shows ? "window.hide_side" : "window.show_side").c_str());
    };
    button("##list", low.x + kSideMargin, ImGuiDir_Left, ImGuiDir_Right, showsList_);
    if (ShowsData()) return; // it has none there
    button("##properties", low.x + size.x - side - kSideMargin, ImGuiDir_Right, ImGuiDir_Left, showsProperties_);
}

// ---- the Product

namespace {

K::SystemResult DrawWindow(K::ResMut<EditorState> state, K::ResMut<level::gui::Picture> picture, K::ResMut<assets::gui::Stage> stage, K::MessageReader<W::FileDialogResult> answers,
                           K::MessageReader<W::WindowCloseRequested> closes,
                           K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags, K::ResMut<TW::CloseGuard> guard) {
    EditorWindow& window = *state.Get().window;
    for (const W::FileDialogResult* answer : answers.Read()) window.Answer(*answer);
    EditorWindow::Frame frame{dialogs, tags.Get(), picture.Get(), stage.Get(), guard.Get()};
    window.Draw(frame);
    // Windows gives a program whose console was closed a few seconds: no time for a question.
    if (std::ranges::any_of(closes.Read(), [](const auto* close) { return close->source == W::CloseSource::Shutdown; })) {
        window.ShutDown();
        guard.Get().SetUnsaved(false);
    }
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
        audio_preview::PreviewPort* const port = setup.ProductBuffer().Find<audio_preview::PreviewPort>();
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
        assets::gui::AddStage(setup, level::gui::WindowSystem{});
        setup.Prepare([paths, port](K::World& world) -> Base::Result<void, O::OrchestrationError> {
            world.SetResource(EditorState{std::make_unique<EditorWindow>(paths, port != nullptr ? port->Take() : audio_preview::PreviewPlayer(std::nullopt, nullptr))});
            return {};
        });
    };
    O::ProductDescription description = TW::DescribeToolProduct(options);
    description.configure = &audio_preview::OfferPreview;
    return description;
}

} // namespace editor::app
