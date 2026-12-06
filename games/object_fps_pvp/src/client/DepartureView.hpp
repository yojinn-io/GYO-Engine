#pragma once

// What the Client shows of the own player's departure (cutscene product-deploy-shot): its gate's cutscene, played on the
// Frame World of the game screen as the state Cutscene (object_fps_pvp/client/Cutscene.hpp) goes:
//
//   Main/Update  RequestCutscenes   the scene's timelines and, once each is there, the sounds of its segments (once a
//                                   timeline): the loading waits for them (J2, TrackReadiness)
//                SeeDeparture       None: the own player has set off (ClientView::departure): Waiting, or Without when
//                                   its gate names no cutscene
//                StartCutscene      Waiting: its timeline loaded, Playing; failed, Without (J16)
//                RunCutscene        Playing: the single player's pause stops it (J11); Space skips it while the skip is
//                                   offered (CutsceneSkip, J7); at its end, Ended
//                TrackDeparture     Ended or Without: the game's page is the loading screen (the default progress bar);
//                                   DepartureLoad: how far what comes next has loaded, and once it has, ready to go on
//   Main/PostUpdate SoundCutscene   the sounds of its segments as the timeline enters and leaves them (J12)
//   Exit None                       the merchant's and the stash's pages close (a departure is not taken back); the
//                                   document of the screen the game goes back to is asked for (U1 A)
//   Enter Playing                   the timeline starts on the cutscene's player from its start, for every Client the
//                                   same (revision 3, V2 A: a late one too); its camera is turned on, the cameras at the
//                                   eye off (J8)
//
// The game's own part (ClientWorld.cpp): the controls are locked once set off (J9: the departure in the picture), the HUD goes while the cutscene shows
// (Playing, Ended: J10, the HUD camera's layers), the own body is drawn then (J20), the loading screen shows the
// departure's words and bar (ShowLoading), the readiness to go on is carried to the Match in the input (ExchangeOut), a
// single player's game ends once it is ready to go on (DepartureReady).

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/Cutscene.hpp"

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

// The cutscene's entities in the Frame World, fixed ids beside the Client's others (ClientWorld.cpp): its camera (off
// until it plays, placed by the timeline) and its timeline's player.
inline constexpr K::EntityId kCutsceneCamera = 3'000'023;
inline constexpr K::EntityId kCutscenePlayer = 3'000'024;

// The cameras at the own player's eye, the world camera and the viewmodel camera: PlaceCamera places them; a cutscene
// turns them off while it shows.
struct EyeCamera final {
    static constexpr bool kInSummary = false;
};

// The scene's cutscenes (world::SceneData::timelines), by asset id, and the clips of their sound segments: loaded with
// the game. Each timeline's segments are gone through once it is there (expanded).
struct CutsceneAssets final {
    static constexpr bool kInSummary = false;
    std::map<std::string, GYO::Engine::Asset::Handle<GYO::Engine::Timeline::Timeline>> timelines;
    std::map<std::string, GYO::Engine::Asset::Handle<GYO::Engine::Audio::Clip>> clips;
    std::set<std::string> expanded;
};
// Their handles, for what waits for the game's assets.
[[nodiscard]] std::vector<GYO::Engine::WorldAsset::UntypedHandle> CutsceneHandles(const CutsceneAssets& assets);

// What the game gives its cutscenes: the document of the screen the game goes back to (an asset id), whether the pause
// page stops a cutscene (a single player's game: its World stops too), the camera's projection and clear colour (the
// world camera's), and the sounds' way out (none: not played) and settings.
struct CutsceneSetup final {
    static constexpr bool kInSummary = false;
    std::string next;
    bool stopsOnPause = false;
    GYO::Engine::Camera::Projection projection;
    GYO::Engine::Render::ClearColorConfig clear;
    GYO::Engine::Audio::Submitter* submitter = nullptr;
    std::shared_ptr<const PresentationContent> presentation;
};

// Frame World: the types (in every screen, with the other Frame types); the Systems and the state (the game screen); and
// what its prepare function puts (the scene's timelines, by asset id; the cutscene's entities, its camera off).
void RegisterDepartureViewTypes(O::WorldSetup& setup);
void BuildDepartureView(O::WorldSetup& setup);
void PrepareDepartureView(K::World& world, CutsceneSetup setup, const std::vector<std::string>& timelines);

// The cutscene is over: Ended or Without (a run condition; CutsceneIsOver for a System that reads the state).
[[nodiscard]] K::ConditionRef CutsceneOver();
[[nodiscard]] bool CutsceneIsOver(const CutsceneState& state);
// The Client is ready to go on (DepartureLoad::readyToGo; a run condition).
[[nodiscard]] K::ConditionRef DepartureReady();
// The cutscene shows (Playing or Ended): the HUD is not drawn, the own body is.
[[nodiscard]] bool CutsceneShows(const CutsceneState& state);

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
