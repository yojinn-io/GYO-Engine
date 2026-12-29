#include "client/TimeUpPage.hpp"

#include "client/ControlsState.hpp"
#include "client/FrameEntities.hpp"
#include "client/GameEnd.hpp"
#include "client/GameReadiness.hpp"
#include "client/Pages.hpp"
#include "client/SkyView.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/Screens.hpp"

#include "engine/render/Drawables.hpp"

#include <algorithm>

namespace object_fps_pvp::client {

namespace R = GYO::Engine::Render;
namespace SM = GYO::Engine::StateMachine;

namespace {

K::SystemResult FollowTimeUp(K::Res<WT::RealTime> real, K::Res<ClientSky> sky, K::Res<ClientView> sim, K::Res<GamePageState> shown,
                             K::Res<GameReadiness> readiness, K::Res<LeaveState> leave, K::Res<HandInState> handIn, K::ResMut<TimeUp> state, K::ResMut<ScreenRequest> request,
                             K::ResMut<GamePageRequest> page) {
    if (!sky->afterLimit) return {};
    const bool here = shown->Current() == GamePage::TimeUp;
    if (state.Read().gone >= 1.0F) {
        // Nothing to change to came in the frame it was let go (the settlement did not come): as if there had been no page.
        if (here) page->Request(handIn->round ? GamePage::Waiting : GamePage::Playing);
        return {};
    }
    if (!state.Read().since) {
        const bool reached = sim->limitTick && sim->tick >= *sim->limitTick;
        // Not by the page alone: a leave asked for on the loading screen has another one, with no arena behind it yet.
        const bool seen = readiness->ready && shown->Current() != GamePage::Loading;
        if (!reached || !seen || sim->departure || leave->started) return {};
        state->since = real->elapsed;
        // Now, not once the page is there: a single player's round is settled in this same frame.
        request->held = true;
    }
    const double seconds = static_cast<double>(real->elapsed - *state.Read().since) / 1e9;
    state->gone = std::min(static_cast<float>(seconds) / sky->afterLimit->seconds, 1.0F);
    if (state.Read().gone < 1.0F) {
        // Again if another page was asked for in the frame the limit came.
        if (!here) page->Request(GamePage::TimeUp);
        return {};
    }
    // The page stays for this frame: whoever has a screen to change to does it now, with no picture of the game between.
    request->held = false;
    return {};
}

// The weapon's camera sees no layer meanwhile (the HUD goes with the page: DecideHud).
K::SystemResult EnterTimeUp(K::ResMut<ClientControls> controls, K::Query<K::Write<R::RenderLayers>> cameras) {
    controls->controls.RequestPointer();
    if (auto layers = cameras.GetMut<R::RenderLayers>(kViewCamera)) layers->mask = 0;
    return {};
}
K::SystemResult ExitTimeUp(K::Query<K::Write<R::RenderLayers>> cameras) {
    if (auto layers = cameras.GetMut<R::RenderLayers>(kViewCamera)) layers->mask = 1U << kViewLayer;
    return {};
}

} // namespace

void RegisterTimeUpTypes(O::WorldSetup& setup) { setup.Registrar().Resource<TimeUp>({.name = "object_fps_pvp.TimeUp"}); }

void BuildTimeUpPage(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&FollowTimeUp>(InFrame("object_fps_pvp.FollowTimeUp", O::DefaultSchedules::preUpdate));
    r.AddSystem<&EnterTimeUp>(OnState("object_fps_pvp.EnterTimeUp", SM::EnterScheduleName(GamePage::TimeUp)));
    r.AddSystem<&ExitTimeUp>(OnState("object_fps_pvp.ExitTimeUp", SM::ExitScheduleName(GamePage::TimeUp)));
}

} // namespace object_fps_pvp::client
