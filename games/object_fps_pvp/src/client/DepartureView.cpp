#include "client/DepartureView.hpp"

#include "client/Pages.hpp"
#include "client/SoundOut.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/input/Input.hpp"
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
namespace C = GYO::Engine::Camera;
namespace I = GYO::Engine::Input;
namespace R = GYO::Engine::Render;
namespace SM = GYO::Engine::StateMachine;
namespace T = GYO::Engine::Transform;
namespace TL = GYO::Engine::Timeline;
namespace TM = GYO::Engine::Time;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;
namespace WTL = GYO::Engine::WorldTimeline;

namespace {

// The cutscene under way: the document of the screen the game goes back to, its timeline, and the sounds of its
// segments playing (by track and segment).
struct CutsceneRun final {
    static constexpr bool kInSummary = false;
    A::Handle<Ui::UiAsset> next;
    A::Handle<TL::Timeline> timeline;
    std::map<std::pair<std::uint32_t, std::uint32_t>, AU::SoundHandle> sounds;
};

K::SystemOptions Mounted(const std::string_view name, const std::string_view schedule, const std::string_view stage,
                         std::vector<K::ConditionRef> conditions = {}) {
    K::SystemOptions options;
    options.name = std::string(name);
    K::Mount mount;
    mount.schedule = std::string(schedule);
    mount.stage = std::string(stage);
    mount.conditions = std::move(conditions);
    options.mounts.push_back(std::move(mount));
    return options;
}
K::SystemOptions InUpdate(const std::string_view name, std::vector<K::ConditionRef> conditions = {}) {
    return Mounted(name, O::DefaultSchedules::frame, O::DefaultSchedules::update, std::move(conditions));
}
K::SystemOptions OnState(const std::string_view name, const std::string& schedule) {
    return Mounted(name, schedule, SM::kEnterExitStage);
}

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

// None: the own player has set off (its record, in the picture).
K::SystemResult SeeDeparture(K::Res<ClientView> sim, K::ResMut<CutsceneRequest> request) {
    if (sim->departure) request->Request(sim->departure->cutscene.empty() ? Cutscene::Without : Cutscene::Waiting);
    return {};
}

// Exit None: what is asked for once (its gate's timeline: the scene's, so already asked for; the document of the screen
// the game goes back to), and the merchant's and the stash's pages close.
K::SystemResult SetOffNow(K::Res<ClientView> sim, K::Res<CutsceneSetup> setup, K::Res<WA::AssetRequests> requests,
                          K::Res<GamePageState> page, K::ResMut<GamePageRequest> pages, K::ResMut<CutsceneRun> run) {
    run->next = requests->Load<Ui::UiAsset>(A::AssetId(setup->next));
    if (sim->departure && !sim->departure->cutscene.empty()) run->timeline = requests->Load<TL::Timeline>(A::AssetId(sim->departure->cutscene));
    const std::optional<GamePage> current = page->Current();
    if (current == GamePage::Talk || current == GamePage::Shop || current == GamePage::Stash) pages->Request(GamePage::Playing);
    return {};
}

// Waiting: the timeline finished loading. Loaded, it plays; failed, none plays (J16).
K::SystemResult StartCutscene(K::Res<WA::AssetView> view, K::Res<CutsceneRun> run, K::ResMut<CutsceneRequest> request) {
    if (view->Get(run->timeline) != nullptr) {
        request->Request(Cutscene::Playing);
    } else if (view->State(run->timeline) == A::AssetState::Failed) {
        request->Request(Cutscene::Without);
    }
    return {};
}

// The cutscene's camera, off until a cutscene plays: the world camera's projection and clear colour, letterboxed by the
// timeline (camera.letterbox), seeing no layer until the game shows (RenderLayers 0, as the other cameras).
void PutCutsceneCamera(K::World& world, const CutsceneSetup& setup) {
    const T::Transform at{};
    world.Insert(kCutsceneCamera, at);
    world.Insert(kCutsceneCamera, T::GlobalTransform{T::ToMatrix(at)});
    world.Insert(kCutsceneCamera, R::RenderLayers{0});
    C::Camera camera;
    camera.active = false;
    world.Insert(kCutsceneCamera, camera);
    world.Insert(kCutsceneCamera, C::Camera3d{});
    world.Insert(kCutsceneCamera, C::CameraTarget{});
    world.Insert(kCutsceneCamera, setup.projection);
    world.Insert(kCutsceneCamera, C::ComputedCamera{});
    world.Insert(kCutsceneCamera, C::CameraView{});
    world.Insert(kCutsceneCamera, setup.clear);
    world.Insert(kCutsceneCamera, C::Letterbox{});
}

// Enter Playing: the timeline on the cutscene's player from its start (revision 3, V2 A: the authority does not time a
// cutscene, so a late Client plays it whole too, and may skip it as any other); the gate and the camera bound; the camera
// on and the cameras at the eye off (J8).
K::SystemResult BeginCutscene(K::Res<ClientView> sim, K::Res<WA::AssetView> view, K::Res<CutsceneRun> run, K::Query<K::Read<EyeCamera>> eyes,
                              K::Query<K::Write<C::Camera>> cameras,
                              K::CommandsFor<K::Inserts<WTL::TimelinePlayer, WTL::TimelineBindings>, K::Removes<>> commands) {
    if (view->Get(run->timeline) == nullptr || !sim->departure) return {};
    WTL::TimelinePlayer player;
    player.timeline = run->timeline;
    WTL::TimelineBindings bindings;
    bindings.Set(std::string(kCutsceneCameraBinding), kCutsceneCamera);
    bindings.Set(std::string(kCutsceneGateBinding), sim->departure->gate);
    commands.Insert(kCutscenePlayer, std::move(player));
    commands.Insert(kCutscenePlayer, std::move(bindings));
    if (auto camera = cameras.GetMut<C::Camera>(kCutsceneCamera)) camera->active = true;
    eyes.ForEach([&cameras](const K::EntityId eye, const EyeCamera&) {
        if (auto camera = cameras.GetMut<C::Camera>(eye); camera && camera.Read().active) camera->active = false;
    });
    return {};
}

// Playing: the single player's pause stops it (its clock is the Frame World's, which does not stop, J11); the skip is
// offered while it has not reached its end and the document of the screen the game goes back to is there with all it
// depends on (U1 A), and Space with no page over the game takes it (J7); at its end (played or skipped), Ended (the
// skip, at its end, no longer offered: it stays so).
K::SystemResult RunCutscene(K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<GamePageState> page, K::Res<CutsceneSetup> setup,
                            K::Res<WA::AssetView> view, K::Res<CutsceneRun> run, K::Query<K::Read<WTL::TimelineStatus>> statuses,
                            K::Query<K::Write<WTL::TimelinePlayer>> players, K::ResMut<CutsceneSkip> skip, K::ResMut<CutsceneRequest> request) {
    auto player = players.GetMut<WTL::TimelinePlayer>(kCutscenePlayer);
    if (!player) return {};
    const bool paused = setup->stopsOnPause && page->Current() == GamePage::Paused;
    if (player.Read().playhead.paused != paused) player->playhead.paused = paused;
    const bool offered = !player.Read().playhead.finished && view->Ready(std::vector<WA::UntypedHandle>{run->next}).complete;
    if (skip.Read().offered != offered) skip->offered = offered;
    if (offered && keys->JustPressed(I::KeyCode::Space) && page->Current() == GamePage::Playing) player->Skip();
    const WTL::TimelineStatus* status = statuses.Get<WTL::TimelineStatus>(kCutscenePlayer);
    if (status != nullptr && status->activity == WTL::TimelineActivity::Ended) request->Request(Cutscene::Ended);
    return {};
}

// The sounds of the cutscene (J12): a segment of a sound track entered plays its clip from where the segment is in it,
// centred, in the volume group its payload names (none of the settings' groups: not played); one left stops.
K::SystemResult SoundCutscene(K::MessageReader<WTL::TimelineSegment> entered, K::Query<K::Read<WTL::TimelinePlayer>> players,
                              K::Res<WA::AssetView> view, K::Res<CutsceneAssets> assets, K::Res<CutsceneSetup> setup,
                              K::ResMut<CutsceneRun> run) {
    const TM::TimePoint at = TM::MonotonicClock::now();
    for (const WTL::TimelineSegment* segment : entered.Read()) {
        if (segment->player != kCutscenePlayer || setup->submitter == nullptr) continue;
        const std::pair<std::uint32_t, std::uint32_t> key{segment->track, segment->segment};
        if (!segment->entered) {
            if (const auto playing = run.Read().sounds.find(key); playing != run.Read().sounds.end()) {
                static_cast<void>(setup->submitter->Stop(playing->second, at));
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
        const present::SoundSettings& settings = setup->presentation->sound;
        const std::optional<std::size_t> group = present::FindGroup(settings, played.payload);
        const auto clip = assets->clips.find(played.asset);
        const AU::Clip* loaded = clip != assets->clips.end() ? view->Get(clip->second) : nullptr;
        if (!group || loaded == nullptr) continue;
        const auto offset = static_cast<std::uint32_t>(std::max(0.0F, segment->clipTime) * static_cast<float>(AU::kSampleRate));
        run->sounds[key] = SendSound(*setup->submitter, *loaded, present::CentredGains(1.0F), *group, settings, at, offset);
    }
    return {};
}

// Ended or Without: the default progress bar over the game (the loading screen; the page closed by none but the game's
// end), and how far what comes next has loaded. Ready to go on once it has finished, with its dependencies (a failure
// does not hold the game, as the game's own loading: TrackReadiness).
K::SystemResult TrackDeparture(K::Res<WA::AssetView> view, K::Res<CutsceneRun> run, K::Res<GamePageState> page,
                               K::ResMut<GamePageRequest> pages, K::ResMut<DepartureLoad> load) {
    if (page->Current() == GamePage::Playing) pages->Request(GamePage::Loading);
    const WA::AssetReadiness next = view->Ready(std::vector<WA::UntypedHandle>{run->next});
    const DepartureLoad now{static_cast<double>(next.loaded + next.failed), next.allFinished && next.dependenciesFinished};
    if (load.Read().progress != now.progress || load.Read().readyToGo != now.readyToGo) load.Get() = now;
    return {};
}

bool IsOver(K::Res<CutsceneState> state) { return CutsceneIsOver(*state); }

bool IsReadyToGo(K::Res<DepartureLoad> load) { return load->readyToGo; }

} // namespace

std::vector<WA::UntypedHandle> CutsceneHandles(const CutsceneAssets& assets) {
    std::vector<WA::UntypedHandle> handles;
    for (const auto& [id, timeline] : assets.timelines) handles.push_back(timeline);
    for (const auto& [id, clip] : assets.clips) handles.push_back(clip);
    return handles;
}

bool CutsceneShows(const CutsceneState& state) {
    const std::optional<Cutscene> current = state.Current();
    return current == Cutscene::Playing || current == Cutscene::Ended;
}

K::ConditionRef CutsceneOver() { return K::Condition<&IsOver>("object_fps_pvp.CutsceneOver"); }

bool CutsceneIsOver(const CutsceneState& state) {
    const std::optional<Cutscene> current = state.Current();
    return current == Cutscene::Ended || current == Cutscene::Without;
}

K::ConditionRef DepartureReady() { return K::Condition<&IsReadyToGo>("object_fps_pvp.DepartureReady"); }

void RegisterDepartureViewTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<EyeCamera>({.name = "object_fps_pvp.EyeCamera"});
    r.Resource<CutsceneAssets>({.name = "object_fps_pvp.CutsceneAssets"});
    r.Resource<CutsceneSetup>({.name = "object_fps_pvp.CutsceneSetup"});
    r.Resource<CutsceneRun>({.name = "object_fps_pvp.CutsceneRun"});
    r.Resource<CutsceneSkip>({.name = "object_fps_pvp.CutsceneSkip"});
    r.Resource<DepartureLoad>({.name = "object_fps_pvp.DepartureLoad"});
}

void BuildDepartureView(O::WorldSetup& setup) {
    SM::RegisterStateMachine<Cutscene>(setup);
    // The cutscenes' sound tracks are this World's to play (SoundCutscene).
    WTL::RegisterTrackReader<TL::Segments>(setup, kCutsceneSoundTrack);
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&RequestCutscenes>(InUpdate(RequestCutscenesSystem::kName));
    r.AddSystem<&SeeDeparture>(InUpdate("object_fps_pvp.SeeDeparture", {SM::InState<Cutscene, Cutscene::None>()}));
    r.AddSystem<&StartCutscene>(InUpdate("object_fps_pvp.StartCutscene", {SM::InState<Cutscene, Cutscene::Waiting>()}));
    r.AddSystem<&RunCutscene>(InUpdate(RunCutsceneSystem::kName, {SM::InState<Cutscene, Cutscene::Playing>()}));
    r.AddSystem<&TrackDeparture>(InUpdate(TrackDepartureSystem::kName, {CutsceneOver()}));
    r.AddSystem<&SetOffNow>(OnState("object_fps_pvp.SetOff", SM::ExitScheduleName(Cutscene::None)));
    r.AddSystem<&BeginCutscene>(OnState("object_fps_pvp.BeginCutscene", SM::EnterScheduleName(Cutscene::Playing)));
    // After the timelines advance (their segments' messages).
    K::SystemOptions sound = Mounted("object_fps_pvp.SoundCutscene", O::DefaultSchedules::frame, O::DefaultSchedules::postUpdate);
    sound.mounts.front().after = {WTL::TimelineSet{}};
    r.AddSystem<&SoundCutscene>(std::move(sound));
}

void PrepareDepartureView(K::World& world, CutsceneSetup setup, const std::vector<std::string>& timelines) {
    CutsceneAssets assets;
    const WA::AssetRequests& requests = *world.Resource<WA::AssetRequests>();
    for (const std::string& id : timelines) assets.timelines.emplace(id, requests.Load<TL::Timeline>(A::AssetId(id)));
    PutCutsceneCamera(world, setup);
    world.SetResource(std::move(assets));
    world.SetResource(std::move(setup));
    world.SetResource(CutsceneRun{});
    world.SetResource(CutsceneSkip{});
    world.SetResource(DepartureLoad{});
    world.Insert(kCutscenePlayer, WTL::TimelineBindings{});
}

} // namespace object_fps_pvp::client
