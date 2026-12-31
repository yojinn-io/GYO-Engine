#pragma once

// The Frame World's registration of each screen (Screens.hpp): ClientFrameWorld's build calls the common part, then the
// screen's.

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/Gateway.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/client/Save.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/text/FontData.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;

// Fixed ids of a menu-like screen's entities (outside the allotters' ranges, as the game screen's: ClientWorld.cpp).
inline constexpr K::EntityId kScreenCamera = 3'000'030;
inline constexpr K::EntityId kScreenRoot = 3'000'031;
// The other pages' roots, each in place of kScreenRoot's page while it is up: the menu's settings, the resume's cancel,
// the room's loading page.
inline constexpr K::EntityId kSettingsRoot = 3'000'032;
inline constexpr K::EntityId kCancelRoot = 3'000'033;
inline constexpr K::EntityId kLoadingRoot = 3'000'034;
// The lobby's page "create", over kScreenRoot's page (OpenCreate gives it the later order).
inline constexpr K::EntityId kCreateRoot = 3'000'039;
// What stands behind the pages of the screens with figures (ScreenFigures.hpp): the backdrop and its camera, the figures'.
inline constexpr K::EntityId kBackdropCamera = 3'000'036;
inline constexpr K::EntityId kFigureCamera = 3'000'037;
inline constexpr K::EntityId kBackdropRoot = 3'000'038;

// A screen's pages: a page goes up as a document's canvas on a root entity (its UiRoot, UiRootState and UiBindings) and
// goes away with them.
using PageRoots = K::CommandsFor<K::Inserts<GYO::Engine::Ui::UiRoot, GYO::Engine::Ui::UiRootState, GYO::Engine::Ui::UiBindings>,
                                 K::Removes<GYO::Engine::Ui::UiRoot, GYO::Engine::Ui::UiRootState, GYO::Engine::Ui::UiBindings>>;
void PutPageRoot(PageRoots& roots, K::EntityId id, GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> document, std::string canvas,
                 GYO::Engine::Ui::UiBindings bindings, K::EntityId camera = kScreenCamera, std::int32_t order = 0);
void TakePageRoot(PageRoots& roots, K::EntityId id);

// A multiplayer game's entry not handed in yet, under a request of its own.
[[nodiscard]] EntryCarried NewEntry();

// The screen entered for change, coming from the screen from (save-loadout declaration 6.3 point 1): a multiplayer game
// without an entry takes one from the save (its carried list, under a new request); a save that does not read keeps the
// player out: back to the room or the lobby it came from (the menu otherwise), with why. Any other change as it is.
[[nodiscard]] ScreenChange EnterGame(ScreenChange change, Screen from, const std::string& dataDirectory);

// Where the player's settings are saved (ClientStart::settingsPath; empty: nowhere). A Resource of every Frame World.
struct SettingsFile final {
    static constexpr bool kInSummary = false;
    std::string path;
};

// The scale factor the window's logical size was last given at (the program opens it at the settings' size as if the
// scale were 1). A Resource of every Frame World, carried from screen to screen: the window is one.
struct WindowFit final {
    static constexpr bool kInSummary = false;
    float scale = 1.0F;
};

// The font of the screens' documents (kUiFont). A document is laid out before its font is loaded (gyo.ui draws no words
// until then), so the start screen waits for it. A Resource of every Frame World: each asks for it as it is built, before
// the World it replaces goes, so the font stays loaded from screen to screen.
struct ScreenFont final {
    static constexpr bool kInSummary = false;
    GYO::Engine::Asset::Handle<GYO::Engine::Text::FontData> font;
};

// Writes the settings to the file (SaveSettings): true when written, false when the file has no path (nothing to do).
[[nodiscard]] GYO::Engine::Base::Result<bool, GYO::Engine::IO::IOError> SaveSettingsFile(const SettingsFile& file,
                                                                                         const ClientSettings& settings);

// A System in Main/Update (after the given Systems).
[[nodiscard]] K::SystemOptions InScreenUpdate(std::string name, std::vector<K::OrderTarget> after = {}, std::vector<K::ConditionRef> conditions = {});

// A 2D camera on the window for a screen's documents.
void PlaceScreenCamera(K::World& world, K::EntityId id = kScreenCamera);
// That camera, and the document's root entity (its UiRoot, asked for by its asset
// id, with the text fields' filter, and UiBindings). Gives the document asked for (the screen's other pages may show it).
GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> PlaceScreenDocument(K::World& world, std::string_view documentId, std::string_view canvas, GYO::Engine::Ui::UiBindings bindings,
                        GYO::Engine::Ui::UiTextFilter filter);

// Every screen's part: ScreenRequest, FrameNotes and the GatewayClient (both carried to the next screen), SettingsFile,
// the frame budget (closes the window when it runs out), the watch of the screen's document (FrameNotes::shown,
// failure), ScreenFont and the performance overlay as the settings in force have it (performance_overlay's
// PerformanceOverlayConfig).
// In the start screen the budget counts only once generation has ended (its frames under the boot logo are not the
// screens a --frames run checks).
// lines: the interface's texts, put for every System that says one (InterfaceLines; none written in the start screen, which
// says nothing).
void BuildScreenCommon(O::WorldSetup& setup, const present::UiLines& lines);
// A status with a note after it (an empty status: the note alone).
[[nodiscard]] std::string WithNote(const present::UiLines& lines, std::string status, const std::string& note);

// The screens' own parts.
// player: the players' kind of character (the figures on the menu and in the rooms); lines: the interface's texts.
void BuildMenu(O::WorldSetup& setup, const ScreenChange& change, const character::CharacterDefinition& player, const present::UiLines& lines);
// The start screen (boot-logo declaration 4.5, 4.6, revision 2): nothing of its own under the engine's boot logo. It
// holds the Frame World's generation while content->load runs on jobs (none: at once, on the World's thread) and while
// the screens' font loads (ScreenFont; one that fails is not waited for), fills content and, once generation has ended
// (the boot logo faded too), goes to next. Content that did not load closes the window (FrameNotes::content), and so does a
// play asked for (next.play) that cannot begin (FrameNotes::play). dataDirectory: the player's (the play's save).
void BuildSplash(O::WorldSetup& setup, std::shared_ptr<ClientContent> content, ScreenChange next, const std::string& dataDirectory,
                 GYO::Engine::Asset::AssetExecutor* jobs);
// dataDirectory: the player's (ClientStart); choices: what a room can be made with (the single player plays the solo team
// rule, on any installed expedition); game: the installed content; lines: the interface's texts.
void BuildSoloRoom(O::WorldSetup& setup, const ScreenChange& change, const std::string& dataDirectory, const RoomChoices& choices,
                   const std::shared_ptr<const world::GameContent>& game, const present::UiLines& lines);
// A single player's game about to be entered (its room's start, or the next leg of the expedition), by its stage's entry
// rules: with the save's carried list on a stage that takes it. One that takes or wears it gives up the match the save
// still names first (AbandonLastMatchInSave), and is not entered when that cannot be written; a save that does not read
// keeps the player only from a stage that takes from it. For any other stage the save is not read.
[[nodiscard]] GYO::Engine::Base::Result<ScreenChange, SaveFailure> EnterSoloGame(ScreenChange game, const sim::EntryRules& rules,
                                                                                const std::string& savePath);
// ... on a leg of an expedition (an index into its legs), by the rules of a stage (an index into rules.stages: the leg's own, but for
// EnterPlay).
[[nodiscard]] GYO::Engine::Base::Result<ScreenChange, SaveFailure> EnterSoloLeg(const world::GameContent& game, const world::ExpeditionContent& expedition,
                                                                              std::size_t leg, std::size_t stage, const std::string& savePath);
// The game the level editor asked for (client/PlayRequest.hpp), on the leg LegToPlay chooses, by the rules of the
// stage StageToPlay does. nullopt with error: no expedition plays its map, no stage has the time limit it needs, or the
// save does not read.
[[nodiscard]] std::optional<ScreenChange> EnterPlay(const world::GameContent& game, const PlayRequest& request, const std::string& savePath,
                                                    std::string& error);
// That game's answer, in the game screen (after BuildGameEnd): written as the game starts. What ends the game before
// that (a map that does not load, the player's 中止) and an answer that is not written close the window.
void BuildPlayAnswer(O::WorldSetup& setup, const PlayRequest& request);
// What the Gateway's screens need from the Product: this player's directory (the device id), the Gateway, what a room can
// be made with (the installed team rules and expeditions).
struct GatewayContext final {
    std::string dataDirectory;
    GYO::Engine::OS::SocketAddress gateway;
    RoomChoices choices;
};
void BuildLobby(O::WorldSetup& setup, const ScreenChange& change, const GatewayContext& context);
void BuildRoom(O::WorldSetup& setup, const ScreenChange& change, const GatewayContext& context,
               const std::shared_ptr<const world::GameContent>& game);

// The document each of these screens places (an asset id): its build and the game screen, which asks for the document of
// the screen it goes back to as its player sets off (cutscene product-deploy-shot U1 A), both take it from here.
[[nodiscard]] std::string_view LobbyDocument() noexcept;
[[nodiscard]] std::string_view RoomDocument() noexcept;
[[nodiscard]] std::string_view SoloRoomDocument() noexcept;

// ResumeMatch's screen (disconnect-keep-seat declaration 4.7; assets/object_fps_pvp/ui/pvp_resume.json): "再接続中…",
// an attempt at once and every client.json's reconnect.retry_seconds (a Gateway's room: its session at the entry's
// Gateway and a new connect from the room; a Match's address: that address), each a MultiGame as the entry's user with
// the entry's request; the game judged ended (the room answers it is gone, its connect is not this user's), given up
// (the entry's hold_seconds from the flow's start, when it has them) or cancelled by the player (キャンセル, confirmed once): EndResume.
void BuildResume(O::WorldSetup& setup, const ScreenChange& change, const std::string& dataDirectory);

// Where a ResumeMatch goes once its game is over for this Client: the screen the Client would have started in (the menu,
// or --connect's game) when the flow began at the start (afterStart: ClientStart::afterSplash), else the lobby; status:
// why.
[[nodiscard]] ScreenChange AfterResume(bool atStart, const ScreenChange& afterStart, std::string status);
// The game of a ResumeMatch is over (judged ended, given up or cancelled): before the screen is left, its entry in the save (none there:
// the save has nothing of the game, and is not written) is
// cleared and the leaving counted in one write (AbandonEntry, with the game's deaths that are in the record); then AfterResume with why (and
// the write's failure when it failed: the entry stays then, and the next start joins again).
[[nodiscard]] ScreenChange EndResume(const present::UiLines& lines, const std::string& savePath, const EntryCarried& entry, std::uint64_t deaths,
                                     bool atStart, const ScreenChange& afterStart, std::string why);

// The device id file in the player's directory.
[[nodiscard]] std::string DeviceIdPath(const std::string& dataDirectory);
// The Frame World's GatewayClient, when the World has none that can call (later screens get it carried): needed (a
// screen that calls the Gateway), with this player's device id (read, or made the first time) or without one (it then
// calls nothing and says why); not needed, one that calls nothing (no file is read or made for the menu or single
// player).
void PlaceGatewayClient(K::World& world, const ClientStart& start, bool needed);

} // namespace object_fps_pvp::client
