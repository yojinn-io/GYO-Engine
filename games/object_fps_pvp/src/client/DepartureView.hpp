#pragma once

// What the Client shows of the own player's departure (cutscene product-deploy-shot): its gate's cutscene, played on the
// Frame World of the game screen as the state Departure (object_fps_pvp/client/Departure.hpp) goes:
//
//   Main/PreUpdate   SeeDeparture       Staying: the own player has set off (ClientView::departure): Starting, or
//                                       NoCutscene when its gate names no cutscene (before the states apply: the
//                                       controls are locked in the frame its record is seen, J9)
//   Departure phase  DeriveDeparturePhase  DeparturePhase from the states Departure and GamePage, every frame: what
//                                       every System of the game screen reads of the departure
//   Main/Update      RequestCutscenes   the scene's timelines and, once each is there, the sounds of its segments (once a
//                                       timeline): the loading waits for them (J2, TrackReadiness)
//                    StartCutscene      Starting, once the game shows: its timeline loaded, InCutscene; failed,
//                                       NoCutscene, told (J16)
//                    ClosePages         a page the departure closes goes back to the game
//                    RunCutscene        InCutscene: the single player's pause stops it (J11); its skip key skips it while
//                                       the skip is offered (CutsceneSkip, J7); at its end, AfterCutscene
//                    TrackDeparture     over: the game's page is the loading screen (the default progress bar);
//                                       DepartureLoad: how far what comes next has loaded, and once it has, ready to go on
//   Main/PostUpdate  SoundCutscene      the sounds of its segments as the timeline enters and leaves them (J12)
//   Exit Staying     SetOff             its gate's timeline and the document of the screen the game goes back to are asked
//                                       for (U1 A; the scene's timeline already was)
//   Enter InCutscene BeginCutscene      the timeline starts on the cutscene's player from its start, for every Client the
//                                       same (revision 3, V2 A: a late one too); its camera is turned on, the cameras at
//                                       the eye off (J8)
//   Exit InCutscene  CloseSkip          the skip is no longer offered
//
// The game's own part (ClientWorld.cpp), all of it on DeparturePhase: the controls are locked once set off (J9), the HUD
// gives way to the cutscene's while it shows (J10, the HUD camera's layers), the own body is drawn then (J20), the
// loading screen shows the departure's words and bar (ShowLoading), the readiness to go on is carried to the Match in the
// input (ExchangeOut), a single player's game ends once it is ready to go on (DepartureReady); its controls read the
// skip's key (ReadControls).

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/Departure.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/timeline/TimelineLoader.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

// The scene's cutscenes (world::SceneData::timelines; a gate's set off from, when the scene did not name it), by asset
// id, and the clips of their sound segments: loaded with the game. Each timeline's segments are gone through once it is
// there (expanded).
struct CutsceneAssets final {
    static constexpr bool kInSummary = false;
    std::map<std::string, GYO::Engine::Asset::Handle<GYO::Engine::Timeline::Timeline>> timelines;
    std::map<std::string, GYO::Engine::Asset::Handle<GYO::Engine::Audio::Clip>> clips;
    std::set<std::string> expanded;
};
// Their handles, for what waits for the game's assets.
[[nodiscard]] std::vector<GYO::Engine::WorldAsset::UntypedHandle> CutsceneHandles(const CutsceneAssets& assets);

// How a cutscene plays (a Resource): whether the pause page stops it (a single player's game: its World stops too), and
// the sounds' way out (none: not played) and settings.
struct CutscenePlayback final {
    static constexpr bool kInSummary = false;
    bool stopsOnPause = false;
    GYO::Engine::Audio::Submitter* submitter = nullptr;
    std::shared_ptr<const PresentationContent> presentation;
};

// The screen the game goes back to (a Resource): its document's asset id, and once the own player has set off, the
// document asked for (the skip and the readiness to go on wait for it, U1 A).
struct NextScreen final {
    static constexpr bool kInSummary = false;
    std::string document;
    GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> handle;
};

// What the game screen's prepare gives: the cutscene camera's projection and clear colour (the world camera's), how a
// cutscene plays, the document of the screen the game goes back to, and the scene's timelines (asset ids).
struct DepartureViewSetup final {
    GYO::Engine::Camera::Projection projection;
    GYO::Engine::Render::ClearColorConfig clear;
    CutscenePlayback playback;
    std::string nextDocument;
    std::vector<std::string> timelines;
};

// Frame World: the types (in every screen, with the other Frame types); the Systems, the state and the derived phase
// (the game screen: gameShows is its run condition that the game shows, loaded and started); and what its prepare
// function puts (the scene's timelines asked for; the cutscene's entities, its camera off).
void RegisterDepartureViewTypes(O::WorldSetup& setup);
void BuildDepartureView(O::WorldSetup& setup, K::ConditionRef gameShows);
void PrepareDepartureView(K::World& world, DepartureViewSetup setup);

// Run conditions on DeparturePhase: not set off; the cutscene over (AfterCutscene or NoCutscene). On DepartureLoad:
// ready to go on.
[[nodiscard]] K::ConditionRef DepartureStaying();
[[nodiscard]] K::ConditionRef DepartureOver();
[[nodiscard]] K::ConditionRef DepartureReady();

// RequestCutscenes as an order target (TrackReadiness runs after it).
struct RequestCutscenesSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.RequestCutscenes";
};
// RunCutscene as an order target (ShowHud runs after it: CutsceneSkip).
struct RunCutsceneSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.RunCutscene";
};
// TrackDeparture as an order target (EndSoloLeg runs after it: DepartureLoad).
struct TrackDepartureSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.TrackDeparture";
};

} // namespace object_fps_pvp::client
