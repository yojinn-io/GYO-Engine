#include "client/WaitingPage.hpp"

#include "client/GameEnd.hpp"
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
// this page itself (ShowLoading).
K::SystemResult OpenWaiting(K::Res<HandInState> handIn, K::Res<GamePageState> state, K::ResMut<GamePageRequest> page) {
    if (!handIn->round || state->Current() == GamePage::Waiting || state->Current() == GamePage::Loading) return {};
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
    r.AddSystem<&ShowTeamWait>(InUpdate("object_fps_pvp.ShowTeamWait", {}, {SM::InState<GamePage, GamePage::Waiting>()}));
}

} // namespace object_fps_pvp::client
