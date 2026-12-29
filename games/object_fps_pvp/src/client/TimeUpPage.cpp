#include "client/TimeUpPage.hpp"

#include "client/ControlsState.hpp"
#include "client/GameEnd.hpp"
#include "client/Pages.hpp"
#include "client/SkyView.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/Screens.hpp"

#include <algorithm>

namespace object_fps_pvp::client {

namespace SM = GYO::Engine::StateMachine;

namespace {

K::SystemResult FollowTimeUp(K::Res<WT::RealTime> real, K::Res<ClientSky> sky, K::Res<ClientView> sim, K::Res<GamePageState> shown,
                             K::Res<LeaveState> leave, K::Res<HandInState> handIn, K::ResMut<TimeUp> state, K::ResMut<ScreenRequest> request,
                             K::ResMut<GamePageRequest> page) {
    if (!sky->afterLimit || state.Read().gone >= 1.0F) return {};
    if (!state.Read().since) {
        const bool reached = sim->limitTick && sim->tick >= *sim->limitTick;
        if (!reached || shown->Current() == GamePage::Loading || sim->departure || leave->started) return {};
        state->since = real->elapsed;
        // Now, not once the page is there: a single player's round is settled in this same frame.
        request->held = true;
    }
    const double seconds = static_cast<double>(real->elapsed - *state.Read().since) / 1e9;
    state->gone = std::min(static_cast<float>(seconds) / sky->afterLimit->seconds, 1.0F);
    if (state.Read().gone < 1.0F) {
        // Again if another page was asked for in the frame the limit came.
        if (shown->Current() != GamePage::TimeUp) page->Request(GamePage::TimeUp);
        return {};
    }
    request->held = false;
    // With nothing to change to yet (the settlement did not come), as if there had been no page.
    if (!request.Read().next) page->Request(handIn->round ? GamePage::Waiting : GamePage::Playing);
    return {};
}

K::SystemResult EnterTimeUp(K::ResMut<ClientControls> controls) {
    controls->controls.RequestPointer();
    return {};
}

} // namespace

void RegisterTimeUpTypes(O::WorldSetup& setup) { setup.Registrar().Resource<TimeUp>({.name = "object_fps_pvp.TimeUp"}); }

void BuildTimeUpPage(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&FollowTimeUp>(InFrame("object_fps_pvp.FollowTimeUp", O::DefaultSchedules::preUpdate));
    r.AddSystem<&EnterTimeUp>(OnState("object_fps_pvp.EnterTimeUp", SM::EnterScheduleName(GamePage::TimeUp)));
}

} // namespace object_fps_pvp::client
