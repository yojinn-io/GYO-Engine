#include "client/DeveloperConsole.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/FrameEntities.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/base/Log.hpp"
#include "engine/input/Input.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include <string>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace P = GYO::Engine::Physics3d;
namespace R = GYO::Engine::Render;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;

namespace {

constexpr R::Color8 kHitColor{255, 90, 90, 255};
constexpr R::Color8 kFocusColor{90, 255, 125, 255};
constexpr R::Color8 kReachableColor{255, 210, 74, 255};

// The rows of the page's output (its height over a line's, pvp_console.json), and how far a page key moves it.
constexpr std::size_t kRows = 13;
constexpr int kPage = 10;

// The console of this screen: what was typed and printed lasts until the screen changes.
struct ConsoleState final {
    static constexpr bool kInSummary = false;
    // The page's document, held for the screen (the page finds it loaded).
    A::Handle<Ui::UiAsset> document;
    ConsoleRegistry registry;
    ConsoleLog log;
    ConsoleLine line;
    ConsoleHistory history;
};

Ui::UiBindings Shown(const ConsoleState& console) {
    Ui::UiBindings bindings;
    bindings.Set("output", console.log.View(kRows));
    bindings.Set("line", console.line.Shown());
    return bindings;
}

K::SystemResult OpenConsole(K::Res<ClientControls> controls, K::Res<ClientSettings> settings, K::ResMut<GamePageRequest> page) {
    if (controls->consolePressed && settings->developerMode) page->Request(GamePage::Console);
    return {};
}

K::SystemResult EnterConsole(K::Res<ConsoleState> console, K::ResMut<I::TextInputRequest> textInput, OverlayRoots roots) {
    textInput->enabled = true;
    PutOverlay(roots, console->document, "console", Shown(*console));
    return {};
}

K::SystemResult StopTyping(K::ResMut<I::TextInputRequest> textInput) {
    textInput->enabled = false;
    return {};
}

// What one key does to the console; true: it ran a line.
bool PressInConsole(const I::KeyboardInput& key, const DeveloperRights& rights, ClientSettings& settings, ConsoleState& console) {
    ConsoleLine& line = console.line;
    const auto recall = [&line](std::optional<std::string> text) {
        if (text) line.Set(std::move(*text));
    };
    switch (key.keyCode) {
    case I::KeyCode::Enter:
    case I::KeyCode::NumpadEnter:
        if (key.repeat || line.Text().empty()) return false;
        RunConsoleLine(console.registry, rights, line.Text(), settings, console.log);
        console.history.Add(line.Text());
        line.Set({});
        return true;
    case I::KeyCode::Backspace: line.Backspace(); break;
    case I::KeyCode::Delete: line.Delete(); break;
    case I::KeyCode::ArrowLeft: line.Left(); break;
    case I::KeyCode::ArrowRight: line.Right(); break;
    case I::KeyCode::Home: line.Home(); break;
    case I::KeyCode::End: line.End(); break;
    case I::KeyCode::ArrowUp: recall(console.history.Previous()); break;
    case I::KeyCode::ArrowDown: recall(console.history.Next()); break;
    case I::KeyCode::Tab: line.Set(CompleteConsoleName(console.registry, line.Text(), console.log)); break;
    case I::KeyCode::PageUp: console.log.Scroll(kPage, kRows); break;
    case I::KeyCode::PageDown: console.log.Scroll(-kPage, kRows); break;
    default: break;
    }
    return false;
}

K::SystemResult TypeInConsole(K::MessageReader<I::KeyboardInput> keys, K::MessageReader<I::TextCommitted> texts, K::Res<I::TextInput> composing,
                              K::Res<ClientControls> controls, K::Res<DeveloperRights> rights, K::Res<SettingsFile> file,
                              K::ResMut<ClientSettings> settings, K::ResMut<ConsoleState> console, K::Query<K::Write<Ui::UiBindings>> roots,
                              K::ResMut<GamePageRequest> page) {
    // A key while the input method composes is the input method's.
    const bool method = !composing->composition.empty();
    if (controls->consolePressed || (controls->escapePressed && !method)) {
        page->Request(GamePage::Playing);
        return {};
    }
    // The text before the frame's keys: a line typed and entered within one frame is run whole.
    bool changed = false;
    for (const I::TextCommitted* text : texts.Read()) {
        console->line.Insert(text->text);
        changed = true;
    }
    ClientSettings next = settings.Read();
    bool ran = false;
    for (const I::KeyboardInput* key : keys.Read()) {
        if (key->state != I::ButtonState::Pressed || method) continue;
        ran = PressInConsole(*key, *rights, next, console.Get()) || ran;
        changed = true;
    }
    if (ran && next != settings.Read()) {
        settings.Get() = next;
        if (auto saved = SaveSettingsFile(*file, next); !saved) {
            Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the settings were not saved: " + Base::Describe(saved.error()));
            console->log.Print("設定を保存できませんでした");
        }
    }
    if (changed) {
        if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) bindings.Get() = Shown(console.Read());
    }
    return {};
}

} // namespace

std::vector<Outline> OutlinesOf(const ClientSettings& settings, const DeveloperRights& rights, const std::span<const AimShape> bodies,
                                const std::span<const OccluderBox> targets, const std::span<const ReachableSnapshot> reachables,
                                const std::optional<K::EntityId> focus) {
    std::vector<Outline> outlines;
    if (ShowsHitShapes(settings, rights)) {
        Outline hit{{}, kHitColor};
        for (const AimShape& body : bodies) AddOutline(hit.lines, body.shape);
        for (const OccluderBox& target : targets) AddOutline(hit.lines, P::Shape{target.box}, target.pose);
        outlines.push_back(std::move(hit));
    }
    if (ShowsReachables(settings, rights)) {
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
    r.Resource<ConsoleState>({.name = "object_fps_pvp.ConsoleState"});
    r.Resource<DeveloperRights>({.name = "object_fps_pvp.DeveloperRights"});
    r.Resource<ShownReachables>({.name = "object_fps_pvp.ShownReachables"});
    // Not once the own player has set off (its departure closes the page too: ClosesOnDeparture).
    r.AddSystem<&OpenConsole>(InUpdate("object_fps_pvp.OpenConsole", {}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&EnterConsole>(OnState("object_fps_pvp.EnterConsole", SM::EnterScheduleName(GamePage::Console)));
    r.AddSystem<&StopTyping>(OnState("object_fps_pvp.StopTyping", SM::ExitScheduleName(GamePage::Console)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitConsole", SM::ExitScheduleName(GamePage::Console)));
    r.AddSystem<&TypeInConsole>(InUpdate("object_fps_pvp.TypeInConsole", {}, {SM::InState<GamePage, GamePage::Console>()}));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        ConsoleState console;
        console.document = world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.console"));
        console.registry = DeveloperRegistry();
        console.log.Print("help で一覧、Tab で補完、↑↓ で履歴、PageUp・PageDown で表示を送る");
        world.SetResource(std::move(console));
        world.SetResource(DeveloperRights{});
        world.SetResource(ShownReachables{});
        return {};
    });
}

} // namespace object_fps_pvp::client
