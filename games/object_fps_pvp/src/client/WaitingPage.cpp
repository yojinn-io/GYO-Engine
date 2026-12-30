#include "client/WaitingPage.hpp"

#include "client/GameEnd.hpp"
#include "client/GameReadiness.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiRoot.hpp"

#include <string_view>
#include <utility>
#include <variant>

namespace object_fps_pvp::client {

namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;

namespace {

constexpr std::string_view kWait = "team_wait";

std::string WaitText(const InterfaceLines& lines, const ClientView& sim) {
    return sim.teamWait ? TeamWaitText(lines.lines, *sim.teamWait) : std::string{};
}

// Whichever page the round ended on (the inventory, the leave's confirmation) gives way. The loading screen goes on to
// this page itself (ShowLoading), and so does the time being up (FollowTimeUp).
K::SystemResult OpenWaiting(K::Res<HandInState> handIn, K::Res<GamePageState> state, K::ResMut<GamePageRequest> page) {
    const auto shown = state->Current();
    if (!handIn->round || shown == GamePage::Waiting || shown == GamePage::WaitingLeave || shown == GamePage::Loading ||
        shown == GamePage::TimeUp) {
        return {};
    }
    page->Request(GamePage::Waiting);
    return {};
}

K::SystemResult EnterWaiting(K::Res<OverlayDocument> overlay, K::Res<HandInState> handIn, K::Res<InterfaceLines> lines, K::Res<ClientView> sim,
                             OverlayRoots roots) {
    Ui::UiBindings bindings;
    bindings.Set("title", handIn->round ? handIn->round->title : std::string{});
    bindings.Set(std::string(kWait), WaitText(*lines, *sim));
    PutOverlay(roots, *overlay, "waiting", std::move(bindings));
    return {};
}

// The page comes up by itself, maybe under a key meant for the page before it, and there is no way back to the team: the
// leave is asked once more, on the canvas of a game's leave. So is that of the loading screen (Evacuate), which waits too.
K::SystemResult EnterWaitingLeave(K::Res<OverlayDocument> overlay, K::Res<InterfaceLines> lines, OverlayRoots roots) {
    Ui::UiBindings bindings;
    bindings.Set("leave_words", present::Say(lines->lines, present::UiLine::TeamLeave, {}).value_or(std::string{}));
    bindings.Set("leave_status", std::string{});
    PutOverlay(roots, *overlay, "leave", std::move(bindings));
    return {};
}

// Runs on every page: one that ran on these two only would be given, its first time, the same actions of the pages before.
// Not leaving goes back to where it was asked: the page if the game shows, the loading screen if it does not. Nobody is
// asked once the Match lets the player go (ClientView::left): the whole team failed, and the expedition ends with that.
K::SystemResult LeaveTheWait(K::MessageReader<Ui::UiAction> actions, K::Res<GamePageState> state, K::Res<GameOrigin> origin,
                             K::Res<GameReadiness> readiness, K::Res<ClientView> sim, K::Res<HandInState> handIn,
                             K::Res<InterfaceLines> lines, K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request, K::ResMut<GamePageRequest> page) {
    if (!request.Read().next && WaitsForTeam(*handIn, *sim) && sim->left) {
        BackToLobby(*origin, gateway, request.Get(), present::Tell(lines->lines, present::UiLine::RoundFailedRecorded));
    }
    for (const Ui::UiAction* action : actions.Read()) {
        if (request.Read().next) continue;
        if (action->action == "pvp.wait_leave" && state->Current() == GamePage::Waiting) page->Request(GamePage::WaitingLeave);
        if (state->Current() != GamePage::WaitingLeave) continue;
        if (action->action == "pvp.leave_cancel") page->Request(readiness->ready && sim->started ? GamePage::Waiting : GamePage::Loading);
        if (action->action == "pvp.leave") BackToLobby(*origin, gateway, request.Get(), present::Tell(lines->lines, present::UiLine::MatchWithdrawn));
    }
    return {};
}

K::SystemResult ShowTeamWait(K::Res<InterfaceLines> lines, K::Res<ClientView> sim, K::Query<K::Write<Ui::UiBindings>> roots) {
    auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay);
    if (!bindings) return {};
    const std::string text = WaitText(*lines, *sim);
    const auto* shown = bindings->Find(kWait);
    if (shown == nullptr || std::get<std::string>(*shown) != text) bindings->Set(std::string(kWait), text);
    return {};
}

} // namespace

std::string TeamWaitText(const present::UiLines& lines, const ClientView::TeamWait& wait) {
    return present::Say(lines, present::UiLine::TeamWait, {{"settled", std::to_string(wait.settled)}, {"connected", std::to_string(wait.connected)}})
        .value_or(std::string{});
}

void BuildWaitingPage(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&OpenWaiting>(InUpdate("object_fps_pvp.OpenWaiting", {WriteOutcomeSystem{}}));
    r.AddSystem<&EnterWaiting>(OnState("object_fps_pvp.EnterWaiting", SM::EnterScheduleName(GamePage::Waiting)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitWaiting", SM::ExitScheduleName(GamePage::Waiting)));
    r.AddSystem<&EnterWaitingLeave>(OnState("object_fps_pvp.EnterWaitingLeave", SM::EnterScheduleName(GamePage::WaitingLeave)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitWaitingLeave", SM::ExitScheduleName(GamePage::WaitingLeave)));
    r.AddSystem<&LeaveTheWait>(InUpdate("object_fps_pvp.LeaveTheWait"));
    r.AddSystem<&ShowTeamWait>(InUpdate("object_fps_pvp.ShowTeamWait", {}, {SM::InState<GamePage, GamePage::Waiting>()}));
}

} // namespace object_fps_pvp::client
