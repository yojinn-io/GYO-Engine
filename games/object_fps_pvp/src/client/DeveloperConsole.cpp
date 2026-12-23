#include "client/DeveloperConsole.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/base/Log.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include <string>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;
namespace R = GYO::Engine::Render;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;

namespace {

// The colors the page's legend names (pvp_console.json's hit, focus and reachable).
constexpr R::Color8 kHitColor{255, 90, 90, 255};
constexpr R::Color8 kFocusColor{90, 255, 125, 255};
constexpr R::Color8 kReachableColor{255, 210, 74, 255};

// The page's document, held for the screen (the page finds it loaded).
struct ConsoleDocument final {
    static constexpr bool kInSummary = false;
    A::Handle<Ui::UiAsset> document;
};

void ShowSwitches(const ClientSettings& settings, Ui::UiBindings& bindings) {
    bindings.Set("hit_shapes", std::string(settings.showHitShapes ? "当たり判定の枠: オン" : "当たり判定の枠: オフ"));
    bindings.Set("reachables", std::string(settings.showReachables ? "操作できる物の枠: オン" : "操作できる物の枠: オフ"));
}

K::SystemResult OpenConsole(K::Res<ClientControls> controls, K::Res<ClientSettings> settings, K::ResMut<GamePageRequest> page) {
    if (controls->consolePressed && settings->developerMode) page->Request(GamePage::Console);
    return {};
}

K::SystemResult EnterConsole(K::Res<ConsoleDocument> console, K::Res<ClientSettings> settings, OverlayRoots roots) {
    Ui::UiBindings bindings;
    ShowSwitches(*settings, bindings);
    PutOverlay(roots, console->document, "console", std::move(bindings));
    return {};
}

K::SystemResult ConsoleActions(K::MessageReader<Ui::UiAction> actions, K::Res<ClientControls> controls, K::ResMut<ClientSettings> settings,
                               K::Res<SettingsFile> file, K::Query<K::Write<Ui::UiBindings>> roots, K::ResMut<GamePageRequest> page) {
    if (controls->consolePressed || controls->escapePressed) {
        page->Request(GamePage::Playing);
        return {};
    }
    for (const Ui::UiAction* action : actions.Read()) {
        if (action->action == "pvp.console_close") {
            page->Request(GamePage::Playing);
            continue;
        }
        if (action->action == "pvp.console_hit_shapes") {
            settings->showHitShapes = !settings.Read().showHitShapes;
        } else if (action->action == "pvp.console_reachables") {
            settings->showReachables = !settings.Read().showReachables;
        } else {
            continue;
        }
        if (auto saved = SaveSettingsFile(*file, settings.Read()); !saved) {
            Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the settings were not saved: " + Base::Describe(saved.error()));
        }
        if (auto bindings = roots.GetMut<Ui::UiBindings>(action->root)) ShowSwitches(settings.Read(), bindings.Get());
    }
    return {};
}

} // namespace

std::vector<Outline> OutlinesOf(const ClientSettings& settings, const std::span<const AimShape> bodies, const std::span<const OccluderBox> targets,
                                const std::span<const ReachableSnapshot> reachables, const std::optional<K::EntityId> focus) {
    std::vector<Outline> outlines;
    if (ShowsHitShapes(settings)) {
        Outline hit{{}, kHitColor};
        for (const AimShape& body : bodies) AddOutline(hit.lines, body.shape);
        for (const OccluderBox& target : targets) AddOutline(hit.lines, P::Shape{target.box}, target.pose);
        outlines.push_back(std::move(hit));
    }
    if (ShowsReachables(settings)) {
        Outline others{{}, kReachableColor};
        Outline focused{{}, kFocusColor};
        for (const ReachableSnapshot& thing : reachables) AddOutline(focus == thing.id ? focused.lines : others.lines, thing.shape, thing.pose);
        // The focus last: over the others.
        outlines.push_back(std::move(others));
        outlines.push_back(std::move(focused));
    }
    return outlines;
}

void BuildDeveloperConsole(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ConsoleDocument>({.name = "object_fps_pvp.ConsoleDocument"});
    r.Resource<ShownReachables>({.name = "object_fps_pvp.ShownReachables"});
    // Not once the own player has set off (its departure closes the page too: ClosesOnDeparture).
    r.AddSystem<&OpenConsole>(InUpdate("object_fps_pvp.OpenConsole", {}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&EnterConsole>(OnState("object_fps_pvp.EnterConsole", SM::EnterScheduleName(GamePage::Console)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitConsole", SM::ExitScheduleName(GamePage::Console)));
    r.AddSystem<&ConsoleActions>(InUpdate("object_fps_pvp.ConsoleActions", {}, {SM::InState<GamePage, GamePage::Console>()}));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(ConsoleDocument{world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.console"))});
        world.SetResource(ShownReachables{});
        return {};
    });
}

} // namespace object_fps_pvp::client
