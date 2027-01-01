#pragma once

#include "audio_preview/PreviewPlayer.hpp"
#include "editor/assets/gui/AssetsWindow.hpp"
#include "editor/data/gui/DataWindow.hpp"
#include "editor/foundation/Play.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Saving.hpp"
#include "editor/foundation/Settings.hpp"
#include "editor/foundation/Watch.hpp"
#include "editor/level/gui/LevelWindow.hpp"
#include "editor/level/gui/NewMapPanel.hpp"
#include "editor/level/gui/TerrainPanel.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Product.hpp"
#include "engine/window/Window.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

// The editor's window: which game is open, what this computer remembers, and the places of a workspace's parts (the
// tools' design, section 4.1). The workspaces are the maps' and, for a game that has kinds of them, the data's and the
// assets'. What the first two have open is saved and checked together, here; an asset is written when it is changed.
namespace editor::app {

struct EditorPaths final {
    std::string userFolder;
    // The game to open; empty: the one opened last.
    std::string game;
};

class EditorWindow final {
public:
    struct Frame final {
        GYO::Kernel::MessageWriter<GYO::Engine::Window::ShowFileDialog>& dialogs;
        GYO::Plugins::ImguiToolWindow::DialogTags& tags;
        level::gui::Picture& picture;
        assets::gui::Stage& stage;
        GYO::Plugins::ImguiToolWindow::CloseGuard& guard;
    };

    EditorWindow(EditorPaths paths, audio_preview::PreviewPlayer preview);
    EditorWindow(const EditorWindow&) = delete;
    EditorWindow& operator=(const EditorWindow&) = delete;
    ~EditorWindow() { Remember(); }

    void Draw(Frame& frame);
    void Answer(const GYO::Engine::Window::FileDialogResult& result);

    // At once, whatever is not saved. What does not open is said on the window. The game that was open stays then; the
    // map that was does not.
    void OpenGame(const std::string& folder);
    void OpenMap(std::string id);
    // The window has closed as one asked it to. Without this the backup of what is not saved stays, and is asked about the next
    // time.
    void Closed();
    // The process is asked to end and nobody is there to answer: what is not saved is kept as drafts, without asking the
    // game. The window closes then.
    void ShutDown();
    void Speak(Language language);
    // Nothing comes out of the mixer: the sounds cannot be asked for.
    void HasNoSoundDevice() { preview_ = audio_preview::PreviewPlayer(std::nullopt, nullptr); }

    [[nodiscard]] Language Spoken() const noexcept { return settings_.language; }
    [[nodiscard]] const Project* Game() const noexcept { return project_.get(); }
    // None while none is open.
    [[nodiscard]] level::gui::LevelWindow* Map() noexcept { return map_ ? &*map_ : nullptr; }
    // None for a game without kinds of data.
    [[nodiscard]] data::gui::DataWindow* Data() noexcept { return data_ ? &*data_ : nullptr; }
    // None for a game without kinds of assets.
    [[nodiscard]] assets::gui::AssetsWindow* Assets() noexcept { return assets_ ? &*assets_ : nullptr; }
    enum class Part : std::uint8_t { Maps = 1, Data, Assets };
    void Show(Part part);
    [[nodiscard]] bool ShowsData() const noexcept { return shown_ == Part::Data; }
    [[nodiscard]] bool HasDataPages() const { return data_ && data_->HasPages(); }
    [[nodiscard]] bool ShowsAssets() const noexcept { return shown_ == Part::Assets; }
    // Everything that is open, together; while one goes on, once more after it.
    void Save();
    [[nodiscard]] bool Saving() const noexcept { return wantsSave_ || (save_ && save_->Going()) || (map_ && map_->Saving()); }
    // Starts the game on the map that is open, from the place in the middle of its view, once everything is saved.
    // Nothing while there is no map, or a game is being started already. timeLeft: see PlayRequest.
    void Play(std::optional<double> timeLeft = std::nullopt);
    // The games that are there, for one who goes on after the window: they are waited for with what is returned. Those
    // that are not there yet do not come.
    [[nodiscard]] std::vector<std::unique_ptr<editor::Play>> TakePlays();
    // The game found above a folder that is none.
    [[nodiscard]] const std::optional<Project>& Found() const noexcept { return found_; }

private:
    // What a dialog was asked for.
    struct Purpose final {
        enum class Of : std::uint8_t { GameFolder = 1, BuildFolder, Asset, Terrain } of;
        std::optional<assets::gui::AssetsWindow::Wish> wish{}; // the assets'
    };
    struct Refused final {
        bool isNoGame = false;
        std::string detail;
    };
    // A map is read after a frame that says so.
    struct Wanted final {
        std::string map;
        bool said = false;
        bool byItself = false; // nobody asked for it
        std::optional<Problem> at{}; // the thing in it to go to
    };
    struct NotOpened final {
        std::string map;
        std::string why;
    };

    // Where one goes from the map that is open, once its changes are saved or given up.
    struct Leaving final {
        enum class To : std::uint8_t { Game = 1, Map } to;
        std::string name;
        bool asked = false;
        std::optional<Problem> at{};
    };

    // A change of the maps the game has, from when it is asked for until it is written. Dropped when one goes elsewhere:
    // nothing is written then.
    enum class Of : std::uint8_t { NewMap = 1, RemoveMap, Terrain };
    struct Changing final {
        std::string map;
        Of of;
        std::vector<std::string> files; // which are to have no change that is not in the game
        Background<level::MapPlan> work;
        std::optional<Result<level::MapPlan>> plan{};
    };

    using PlanChange = std::function<Result<level::MapPlan>(const PendingSave::Ask& ask)>;
    // files: those that are to have no change that is not in the game.
    void Change(const std::string& map, Of of, std::vector<std::string> files, PlanChange plan);
    void AskNewMap(const level::NewMapRequest& asked);
    void AskRemoveMap(const std::string& map);
    void AskTerrain(const level::TerrainRequest& asked);
    // Where it was asked for.
    [[nodiscard]] level::gui::ChangePanel& PanelOf(Of of);
    // The one that is open, or that could not be.
    [[nodiscard]] bool IsShown(const std::string& map) const;
    // Whether it was the one that is open. What is open is of files that are not there any more.
    bool CloseGone(const std::string& map);
    // Once it is worked out, and nothing is held, typed or saved.
    void WriteChange(Background<level::MapPlan>::Clock::time_point now);

    // What the game said and how a save ended; then what is to be saved and asked now.
    void HearGame(SharedSave::Clock::time_point now);
    void BeginSave(SharedSave::Clock::time_point now);
    void AskGame(GameCheck::Clock::time_point now);
    [[nodiscard]] bool CanPlay() const;
    void ForgetPlaying();
    // A game is on its way to its window.
    [[nodiscard]] bool Starting() const;
    void BeginPlay();
    // From toPlay_.
    void StartGame();
    void HearPlays(editor::Play::Clock::time_point now);
    // The files whose changes are not in the game.
    [[nodiscard]] std::vector<std::string> NotInGame() const;
    // The ones of these.
    [[nodiscard]] std::vector<std::string> NotInGame(std::span<const std::string> files) const;
    // What is open as it is now: the data that is changed, and the map.
    [[nodiscard]] std::vector<Candidate> OpenTexts() const;
    // The one open maps and data are of; it may be another than the one that is read by now.
    [[nodiscard]] std::shared_ptr<const Project> GameOfOpen() const;
    [[nodiscard]] Workspace WorkspaceOf(const Project& project) const;
    // The data of the game as it is now, where it was looked at.
    void ReadData();
    void ReadAssets();
    // The map knows the records as they are, saved or not: its things refer to them, and what they need depends on them.
    void ShareRecords();
    // Where all that is open is kept; of the map alone when one leaves only that.
    [[nodiscard]] KeptIn WhereKept(bool ofMapAlone = false) const;
    void Listen(const data::gui::DataWindow::Sound& sound);
    // Shows what the problem is about, in the workspace that has it.
    void GoTo(const Problem& problem);

    void Leave(GYO::Plugins::ImguiToolWindow::CloseGuard& guard);
    // What the prompt before losing changes says, and the save it may ask for.
    void Guard(const gui::Speech& speech, GYO::Plugins::ImguiToolWindow::CloseGuard& guard);
    void UseKeys();

    void ReadWanted(level::gui::Picture& picture);
    // Keeps where the map was looked at from.
    void Remember();
    void CloseMap();
    // Settings that were not read are put aside first: they may be a newer editor's.
    void KeepSettings();
    void AskFolder(Frame& frame, Purpose::Of of);
    void AskFile(const gui::Speech& speech, Frame& frame, assets::gui::AssetsWindow::Wish wish);
    void AskTerrainFile(const gui::Speech& speech, Frame& frame);

    // The game's files that others changed are read again.
    void LookOutside(Watch::Clock::time_point now);
    // By its folder, for this computer; none: the newest.
    void ChooseBuild(const std::optional<std::string>& folder);
    // Finds the one to ask by now; the game is asked again when it is another.
    void LookAtBuild();
    // Whether the build is of the description that is here. One at a time: a program that hangs is not begun again.
    void CompareDescription();
    void HearDescription(Background<std::string>::Clock::time_point now);
    // What is wrong with the game's files and its build.
    [[nodiscard]] Problems GameProblems() const;

    void DrawStart(const gui::Speech& speech, Frame& frame);
    void DrawBar(const gui::Speech& speech, Frame& frame);
    void DrawWorkspaces(const gui::Speech& speech);
    void DrawState(const gui::Speech& speech);
    void DrawProblems(const gui::Speech& speech);
    [[nodiscard]] std::string SettingsTrouble(const gui::Speech& speech) const;
    void DrawProjectProblems(const gui::Speech& speech) const;
    void DrawGameMenu(const gui::Speech& speech, Frame& frame);
    void DrawLanguages();
    void DrawBuild(const gui::Speech& speech, Frame& frame);
    void DrawBuildGone(const gui::Speech& speech, Frame& frame);
    // What there is to say, or to ask, of playing.
    void DrawPlaySaid(const gui::Speech& speech);
    void DrawPlaces(const gui::Speech& speech, Frame& frame);
    // The buttons that put the sides away, at the foot of what is between them.
    void DrawSideButtons(const gui::Speech& speech);
    void DrawMaps(const gui::Speech& speech);
    void DrawMapChanges(const gui::Speech& speech, Frame& frame);
    void DrawNoMap(const gui::Speech& speech) const;

    EditorPaths paths_;
    Settings settings_;
    std::string settingsError_;
    std::string settingsUnread_; // why; said until the window closes
    std::optional<std::string> settingsAside_; // where they are kept
    GYO::Plugins::ImguiToolWindow::DialogBook<Purpose> dialogs_;
    std::optional<std::string> dialogError_;

    std::shared_ptr<const Project> project_;
    std::shared_ptr<const data::Records> shared_; // those the project has
    std::optional<Workspace> workspace_;
    std::optional<Watch> sources_;
    bool rereads_ = false;            // they changed
    std::vector<std::string> written_; // those among them that a change of the maps wrote
    std::optional<Problem> notReread_; // why they are not read again
    std::optional<std::string> chosenBuild_;
    std::optional<GameBuild> build_; // the one that is asked, as last looked at
    std::string noBuild_;            // why there is none
    std::vector<SeenFile> buildFiles_;
    std::optional<Watch::Clock::time_point> buildLooked_;
    std::optional<std::string> notABuild_; // the folder that was chosen last, and why it is none
    std::optional<Background<std::string>> describes_;
    bool describesAgain_ = false;
    std::optional<Problem> notOfBuild_;
    std::optional<Refused> refused_;
    std::optional<Project> found_;

    std::optional<Wanted> wanted_;
    std::optional<level::gui::LevelWindow> map_;
    std::optional<data::gui::DataWindow> data_;
    std::optional<assets::gui::AssetsWindow> assets_;
    std::string noAssets_; // why they are not shown, of a game that has kinds of them
    assets::gui::Pictures pictures_;
    Part shown_ = Part::Maps;
    std::optional<SharedSave> save_; // the last one
    bool wantsSave_ = false;
    GameCheck check_;
    std::optional<PlayRequest> toPlay_; // once the save has ended, or when asksToPlay_, once it is said how
    bool asksToPlay_ = false;           // without what is not in the game
    bool isAllSaved_ = false;           // by the last save, whatever was changed while it went on
    std::vector<std::unique_ptr<editor::Play>> plays_;
    // Of games closed since: nothing is said of them here any more.
    std::vector<std::unique_ptr<editor::Play>> otherPlays_;
    std::optional<Phrase> playSaid_; // until it is closed, or the next one
    Problems playProblems_;          // of the last
    std::optional<NotOpened> notOpened_;
    std::optional<Leaving> leaving_;
    std::optional<Changing> changing_;
    level::gui::NewMapPanel newMap_;
    level::gui::RemoveMapPanel removeMap_;
    level::gui::TerrainPanel terrain_;
    bool showsProblems_ = false;
    bool showsList_ = true;
    bool showsProperties_ = true;
    float stateWidth_ = 0; // of what is at the bar's right, with all it says, also where that is shortened
    float whereWidth_ = 0; // of that, what is said of the file
    float besideGame_ = 0;  // what the bar has beside the name of the game, which gives way to it
    bool saidBelow_ = false; // what the bar says of trouble has a line of its own: there was no room beside the state
    bool looks_ = false; // the look is on
    bool leavesBackup_ = false; // the map could not be kept as a draft
    audio_preview::PreviewPlayer preview_;
};

struct EditorState final {
    static constexpr bool kInSummary = false;
    std::unique_ptr<EditorWindow> window;
};

// windowed adds the backends (sdl_window, sdl_gpu); without them it runs frame by frame, for a test.
[[nodiscard]] GYO::Engine::Orchestration::ProductDescription DescribeEditor(const EditorPaths& paths, bool windowed);
// Until the window closes. The exit status: 0 closed, 1 it did not start or a frame failed.
[[nodiscard]] int RunEditorWindow(const EditorPaths& paths);

} // namespace editor::app
