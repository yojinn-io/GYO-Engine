#include "client/DepartureView.hpp"

#include "client/FrameEntities.hpp"
#include "client/Pages.hpp"
#include "client/SoundOut.hpp"
#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Log.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/state_machine/Conditions.hpp"
#include "engine/state_machine/RegisterStateMachine.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_timeline/TimelinePlayer.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace AU = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace R = GYO::Engine::Render;
namespace SM = GYO::Engine::StateMachine;
namespace T = GYO::Engine::Transform;
namespace TL = GYO::Engine::Timeline;
namespace TM = GYO::Engine::Time;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

// The cutscene under way: its timeline, and the sounds of its segments playing (by track and segment).
struct CutsceneRun final {
    static constexpr bool kInSummary = false;
    A::Handle<TL::Timeline> timeline;
    std::map<std::pair<std::uint32_t, std::uint32_t>, AU::SoundHandle> sounds;
};

// The stage of DeriveDeparturePhase: right before Main/Update, so after every state's apply (each in a stage of its own
// after Main/PreUpdate) and before every System that reads the phase.
constexpr std::string_view kPhaseStage = "object_fps_pvp.DeparturePhase";

// The scene's timelines once each is there (or failed): the clips of its sound segments are asked for, once a timeline.
K::SystemResult RequestCutscenes(K::Res<WA::AssetRequests> requests, K::Res<WA::AssetView> view, K::ResMut<CutsceneAssets> assets) {
    for (const auto& [id, handle] : assets.Read().timelines) {
        if (assets.Read().expanded.contains(id)) continue;
        const TL::Timeline* timeline = view->Get(handle);
        if (timeline == nullptr && view->State(handle) != A::AssetState::Failed) continue;
        assets->expanded.insert(id);
        if (timeline == nullptr) continue;
        for (const TL::Track& track : timeline->Data().tracks) {
            const TL::Segments* segments = track.kind == kCutsceneSoundTrack ? TL::BodyOf<TL::Segments>(track) : nullptr;
            if (segments == nullptr) continue;
            for (const TL::Segment& segment : *segments) {
                if (!assets.Read().clips.contains(segment.asset)) assets->clips[segment.asset] = requests->Load<AU::Clip>(A::AssetId(segment.asset));
            }
        }
    }
    return {};
}

// Main/PreUpdate, Staying: the own player has set off (its record, in the picture).
K::SystemResult SeeDeparture(K::Res<ClientView> sim, K::ResMut<DepartureRequest> request) {
    if (sim->departure) request->Request(sim->departure->cutscene.empty() ? Departure::NoCutscene : Departure::Starting);
    return {};
}

// The phase, from the states as they are this frame.
K::SystemResult DeriveDeparturePhase(K::Res<DepartureState> departure, K::Res<GamePageState> page, K::ResMut<DeparturePhase> phase) {
    const std::optional<Departure> now = departure->Current();
    const std::optional<GamePage> shown = page->Current();
    DeparturePhase next;
    next.setOff = now.has_value() && *now != Departure::Staying;
    next.cutsceneShows = now == Departure::InCutscene || now == Departure::AfterCutscene;
    next.over = now == Departure::AfterCutscene || now == Departure::NoCutscene;
    next.pageToClose = next.setOff && shown.has_value() && ClosesOnDeparture(*shown);
    if (!(phase.Read() == next)) phase.Get() = next;
    return {};
}

// Exit Staying: what is asked for once -- the document of the screen the game goes back to, and its gate's timeline (the
// scene's, so already asked for, unless the scene did not name it: then it joins the scene's, and its sounds are asked
// for as theirs).
K::SystemResult SetOff(K::Res<ClientView> sim, K::Res<WA::AssetRequests> requests, K::ResMut<NextScreen> next, K::ResMut<CutsceneAssets> assets,
                       K::ResMut<CutsceneRun> run) {
    next->handle = requests->Load<Ui::UiAsset>(A::AssetId(next.Read().document));
    if (!sim->departure || sim->departure->cutscene.empty()) return {};
    const std::string& id = sim->departure->cutscene;
    if (!assets.Read().timelines.contains(id)) assets->timelines.emplace(id, requests->Load<TL::Timeline>(A::AssetId(id)));
    run->timeline = assets.Read().timelines.at(id);
    return {};
}

// Starting, once the game shows (a departure seen while the game loads -- a Client that comes back -- does not play
// under the loading screen): its timeline loaded, it plays; failed, none plays, and the failure is told (J16; the
// asset store's failure, as Bevy's AssetServer logs a failed load before it sends the failure:
// crates/bevy_asset/src/server/mod.rs:508).
K::SystemResult StartCutscene(K::Res<ClientView> sim, K::Res<WA::AssetView> view, K::Res<CutsceneRun> run, K::ResMut<DepartureRequest> request) {
    if (view->Get(run->timeline) != nullptr) {
        request->Request(Departure::InCutscene);
        return {};
    }
    const A::AssetLoadFailure* failure = view->Failure(run->timeline);
    if (failure == nullptr) return {};
    const std::string id = sim->departure ? sim->departure->cutscene : std::string();
    Base::Log(Base::LogLevel::Warning, GYO_GAME_ID,
              "the departure's cutscene " + id + " did not load (" + Base::Describe(*failure) + "): the departure goes on without it");
    request->Request(Departure::NoCutscene);
    return {};
}

// A page the departure closes goes back to the game.
K::SystemResult ClosePages(K::Res<DeparturePhase> phase, K::ResMut<GamePageRequest> pages) {
    if (phase->pageToClose) pages->Request(GamePage::Playing);
    return {};
}

// The cutscene's camera, off until a cutscene plays: the world camera's projection and clear colour, letterboxed by the
// timeline (camera.letterbox), seeing no layer until the game shows (RenderLayers 0, as the other cameras).
void PutCutsceneCamera(K::World& world, const C::Projection& projection, const R::ClearColorConfig& clear) {
    const T::Transform at{};
    world.Insert(kCutsceneCamera, at);
    world.Insert(kCutsceneCamera, T::GlobalTransform{T::ToMatrix(at)});
    world.Insert(kCutsceneCamera, R::RenderLayers{0});
    C::Camera camera;
    camera.active = false;
    world.Insert(kCutsceneCamera, camera);
    world.Insert(kCutsceneCamera, C::Camera3d{});
    world.Insert(kCutsceneCamera, C::CameraTarget{});
    world.Insert(kCutsceneCamera, projection);
    world.Insert(kCutsceneCamera, C::ComputedCamera{});
    world.Insert(kCutsceneCamera, C::CameraView{});
    world.Insert(kCutsceneCamera, clear);
    world.Insert(kCutsceneCamera, C::Letterbox{});
}

// Enter InCutscene: the gate bound and the timeline put on the cutscene's player from its start (revision 3, V2 A: the
// authority does not time a cutscene, so a late Client plays it whole too, and may skip it as any other); the camera on
// and the cameras at the eye off (J8). Its timeline or its record gone since it started: none plays.
K::SystemResult BeginCutscene(K::Res<ClientView> sim, K::Res<WA::AssetView> view, K::Res<CutsceneRun> run, K::Query<K::Read<EyeCamera>> eyes,
                              K::Query<K::Write<C::Camera>> cameras, K::Query<K::Write<WTL::TimelineBindings>> bindings,
                              K::CommandsFor<K::Inserts<WTL::TimelinePlayer>, K::Removes<>> commands, K::ResMut<DepartureRequest> request) {
    if (view->Get(run->timeline) == nullptr || !sim->departure) {
        request->Request(Departure::NoCutscene);
        return {};
    }
    if (auto bound = bindings.GetMut<WTL::TimelineBindings>(kCutscenePlayer)) bound->Set(std::string(kCutsceneGateBinding), sim->departure->gate);
    WTL::TimelinePlayer player;
    player.timeline = run->timeline;
    commands.Insert(kCutscenePlayer, std::move(player));
    if (auto camera = cameras.GetMut<C::Camera>(kCutsceneCamera)) camera->active = true;
    eyes.ForEach([&cameras](const K::EntityId eye, const EyeCamera&) {
        if (auto camera = cameras.GetMut<C::Camera>(eye); camera && camera.Read().active) camera->active = false;
    });
    return {};
}

// InCutscene: the single player's pause stops it (its clock is the Frame World's, which does not stop, J11); the skip is
// offered while it has not reached its end and the document of the screen the game goes back to is there with all it
// depends on (U1 A), and asked with no page over the game it is taken (J7); at its end (played or skipped),
// AfterCutscene.
K::SystemResult RunCutscene(K::Res<GamePageState> page, K::Res<CutscenePlayback> playback, K::Res<WA::AssetView> view, K::Res<NextScreen> next,
                            K::Query<K::Read<WTL::TimelineStatus>> statuses, K::Query<K::Write<WTL::TimelinePlayer>> players,
                            K::ResMut<CutsceneSkip> skip, K::ResMut<DepartureRequest> request) {
    auto player = players.GetMut<WTL::TimelinePlayer>(kCutscenePlayer);
    if (!player) return {};
    const bool paused = playback->stopsOnPause && page->Current() == GamePage::Paused;
    if (player.Read().playhead.paused != paused) player->playhead.paused = paused;
    const bool offered = !player.Read().playhead.finished && view->Ready(std::vector<WA::UntypedHandle>{next->handle}).complete;
    if (skip.Read().offered != offered) skip->offered = offered;
    if (offered && skip.Read().asked && page->Current() == GamePage::Playing) player->Skip();
    const WTL::TimelineStatus* status = statuses.Get<WTL::TimelineStatus>(kCutscenePlayer);
    if (status != nullptr && status->activity == WTL::TimelineActivity::Ended) request->Request(Departure::AfterCutscene);
    return {};
}

// Exit InCutscene: the skip is no longer offered.
K::SystemResult CloseSkip(K::ResMut<CutsceneSkip> skip) {
    if (skip.Read().offered) skip->offered = false;
    return {};
}

// The sounds of the cutscene (J12): a segment of a sound track entered plays its clip from where the segment is in it,
// centred, in the volume group its payload names (none of the settings' groups: not played); one left stops.
K::SystemResult SoundCutscene(K::MessageReader<WTL::TimelineSegment> entered, K::Query<K::Read<WTL::TimelinePlayer>> players,
                              K::Res<WA::AssetView> view, K::Res<CutsceneAssets> assets, K::Res<CutscenePlayback> playback,
                              K::ResMut<CutsceneRun> run) {
    const TM::TimePoint at = TM::MonotonicClock::now();
    for (const WTL::TimelineSegment* segment : entered.Read()) {
        if (segment->player != kCutscenePlayer || playback->submitter == nullptr) continue;
        const std::pair<std::uint32_t, std::uint32_t> key{segment->track, segment->segment};
        if (!segment->entered) {
            if (const auto playing = run.Read().sounds.find(key); playing != run.Read().sounds.end()) {
                static_cast<void>(playback->submitter->Stop(playing->second, at));
                run->sounds.erase(key);
            }
            continue;
        }
        const WTL::TimelinePlayer* player = players.Get<WTL::TimelinePlayer>(segment->player);
        const TL::Timeline* timeline = player != nullptr ? WTL::TimelineOf(*player, *view) : nullptr;
        if (timeline == nullptr || segment->track >= timeline->Data().tracks.size()) continue;
        const TL::Track& track = timeline->Data().tracks[segment->track];
        const TL::Segments* segments = track.kind == kCutsceneSoundTrack ? TL::BodyOf<TL::Segments>(track) : nullptr;
        if (segments == nullptr || segment->segment >= segments->size()) continue;
        const TL::Segment& played = (*segments)[segment->segment];
        const present::SoundSettings& settings = playback->presentation->sound;
        const std::optional<std::size_t> group = present::FindGroup(settings, played.payload);
        const auto clip = assets->clips.find(played.asset);
        const AU::Clip* loaded = clip != assets->clips.end() ? view->Get(clip->second) : nullptr;
        if (!group || loaded == nullptr) continue;
        const auto offset = static_cast<std::uint32_t>(std::max(0.0F, segment->clipTime) * static_cast<float>(AU::kSampleRate));
        run->sounds[key] = SendSound(*playback->submitter, *loaded, present::CentredGains(1.0F), *group, settings, at, offset);
    }
    return {};
}

// Over (AfterCutscene or NoCutscene): the default progress bar over the game (the loading screen; the page closed by
// none but the game's end), and how far what comes next has loaded, as the game's own loading counts it (TrackReadiness:
// the share of its handles finished). Ready to go on once it has finished, with its dependencies (a failure does not
// hold the game, as the game's own loading).
K::SystemResult TrackDeparture(K::Res<WA::AssetView> view, K::Res<NextScreen> next, K::Res<GamePageState> page,
                               K::ResMut<GamePageRequest> pages, K::ResMut<DepartureLoad> load) {
    if (page->Current() == GamePage::Playing) pages->Request(GamePage::Loading);
    const std::vector<WA::UntypedHandle> handles{next->handle};
    const WA::AssetReadiness ready = view->Ready(handles);
    const double share = static_cast<double>(ready.loaded + ready.failed) / static_cast<double>(handles.size());
    const DepartureLoad now{share, ready.allFinished && ready.dependenciesFinished};
    if (load.Read().progress != now.progress || load.Read().readyToGo != now.readyToGo) load.Get() = now;
    return {};
}

bool IsStaying(K::Res<DeparturePhase> phase) { return !phase->setOff; }

bool IsOver(K::Res<DeparturePhase> phase) { return phase->over; }

bool IsReadyToGo(K::Res<DepartureLoad> load) { return load->readyToGo; }

} // namespace

std::vector<WA::UntypedHandle> CutsceneHandles(const CutsceneAssets& assets) {
    std::vector<WA::UntypedHandle> handles;
    for (const auto& [id, timeline] : assets.timelines) handles.push_back(timeline);
    for (const auto& [id, clip] : assets.clips) handles.push_back(clip);
    return handles;
}

K::ConditionRef DepartureStaying() { return K::Condition<&IsStaying>("object_fps_pvp.DepartureStaying"); }

K::ConditionRef DepartureOver() { return K::Condition<&IsOver>("object_fps_pvp.DepartureOver"); }

K::ConditionRef DepartureReady() { return K::Condition<&IsReadyToGo>("object_fps_pvp.DepartureReady"); }

void RegisterDepartureViewTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<CutsceneAssets>({.name = "object_fps_pvp.CutsceneAssets"});
    r.Resource<CutscenePlayback>({.name = "object_fps_pvp.CutscenePlayback"});
    r.Resource<NextScreen>({.name = "object_fps_pvp.NextScreen"});
    r.Resource<CutsceneRun>({.name = "object_fps_pvp.CutsceneRun"});
    r.Resource<CutsceneSkip>({.name = "object_fps_pvp.CutsceneSkip"});
    r.Resource<DepartureLoad>({.name = "object_fps_pvp.DepartureLoad"});
    r.Resource<DeparturePhase>({.name = "object_fps_pvp.DeparturePhase"});
}

void BuildDepartureView(O::WorldSetup& setup, K::ConditionRef gameShows) {
    SM::RegisterStateMachine<Departure>(setup);
    // The cutscenes' sound tracks are this World's to play (SoundCutscene).
    WTL::RegisterTrackReader<TL::Segments>(setup, kCutsceneSoundTrack);
    K::Registrar& r = setup.Registrar();
    r.InsertStage(O::DefaultSchedules::frame, O::DefaultSchedules::update, K::StagePlace::Before, std::string(kPhaseStage));
    r.AddSystem<&DeriveDeparturePhase>(InFrame("object_fps_pvp.DeriveDeparturePhase", kPhaseStage));
    r.AddSystem<&SeeDeparture>(
        InFrame("object_fps_pvp.SeeDeparture", O::DefaultSchedules::preUpdate, {}, {SM::InState<Departure, Departure::Staying>()}));
    r.AddSystem<&RequestCutscenes>(InUpdate(std::string(RequestCutscenesSystem::kName)));
    r.AddSystem<&StartCutscene>(InUpdate("object_fps_pvp.StartCutscene", {}, {SM::InState<Departure, Departure::Starting>(), std::move(gameShows)}));
    r.AddSystem<&ClosePages>(InUpdate("object_fps_pvp.ClosePages"));
    r.AddSystem<&RunCutscene>(InUpdate(std::string(RunCutsceneSystem::kName), {}, {SM::InState<Departure, Departure::InCutscene>()}));
    r.AddSystem<&TrackDeparture>(InUpdate(std::string(TrackDepartureSystem::kName), {}, {DepartureOver()}));
    r.AddSystem<&SetOff>(OnState("object_fps_pvp.SetOff", SM::ExitScheduleName(Departure::Staying)));
    r.AddSystem<&BeginCutscene>(OnState("object_fps_pvp.BeginCutscene", SM::EnterScheduleName(Departure::InCutscene)));
    r.AddSystem<&CloseSkip>(OnState("object_fps_pvp.CloseSkip", SM::ExitScheduleName(Departure::InCutscene)));
    // After the timelines advance (their segments' messages).
    r.AddSystem<&SoundCutscene>(InFrame("object_fps_pvp.SoundCutscene", O::DefaultSchedules::postUpdate, {WTL::TimelineSet{}}));
}

void PrepareDepartureView(K::World& world, DepartureViewSetup setup) {
    CutsceneAssets assets;
    const WA::AssetRequests& requests = *world.Resource<WA::AssetRequests>();
    for (const std::string& id : setup.timelines) assets.timelines.emplace(id, requests.Load<TL::Timeline>(A::AssetId(id)));
    PutCutsceneCamera(world, setup.projection, setup.clear);
    // The cutscene's player, its camera bound from the start; BeginCutscene binds the gate and gives it the timeline.
    WTL::TimelineBindings bindings;
    bindings.Set(std::string(kCutsceneCameraBinding), kCutsceneCamera);
    world.Insert(kCutscenePlayer, std::move(bindings));
    world.SetResource(std::move(assets));
    world.SetResource(std::move(setup.playback));
    world.SetResource(NextScreen{std::move(setup.nextDocument), {}});
    world.SetResource(CutsceneRun{});
    world.SetResource(CutsceneSkip{});
    world.SetResource(DepartureLoad{});
    world.SetResource(DeparturePhase{});
}

} // namespace object_fps_pvp::client
