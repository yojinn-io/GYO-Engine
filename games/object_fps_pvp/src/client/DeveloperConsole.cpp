#include "client/DeveloperConsole.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/FrameEntities.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/base/Log.hpp"
#include "engine/input/Input.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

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
constexpr R::Color8 kInteractableColor{255, 210, 74, 255};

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
    std::string composition;  // what an input method composes now
    ConsoleHistory history;
    // The checks turned on while the page is open, not answered yet whether there is anything to outline (the registry's).
    std::vector<const ConsoleVariable*> asked;
};

Ui::UiBindings Shown(const ConsoleState& console) {
    Ui::UiBindings bindings;
    bindings.Set("output", console.log.View(kRows));
    bindings.Set("line", console.line.Shown(console.composition));
    return bindings;
}

K::SystemResult OpenConsole(K::Res<ClientControls> controls, K::Res<ClientSettings> settings, K::ResMut<GamePageRequest> page) {
    if (controls->consolePressed && settings->developerMode) page->Request(GamePage::Console);
    return {};
}

K::SystemResult EnterConsole(K::ResMut<ConsoleState> console, K::ResMut<I::TextInputRequest> textInput, OverlayRoots roots) {
    textInput->enabled = true;
    console->composition.clear();  // of a page closed while a method composed
    console->asked.clear();        // nor a check turned on just before it closed
    PutOverlay(roots, console.Read().document, "console", Shown(console.Read()));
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
        if (const ConsoleVariable* on = RunConsoleLine(console.registry, rights, line.Text(), settings, console.log); on != nullptr && on->check) {
            std::erase(console.asked, on);  // asked twice, answered once
            console.asked.push_back(on);
        }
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

// One input event of the frame. The Messages of a kind are read apart; their times put them back in order.
struct TypedEvent final {
    GYO::Engine::Time::TimePoint time{};
    std::variant<const I::KeyboardInput*, const I::TextComposition*, const I::TextCommitted*> event;
};

// A key while an input method composes is the method's (its Enter commits, its Escape cancels), save the console's own,
// which closes the page: on a Japanese keyboard it is the method's switch, and the page must not be stuck behind it. And at the same time as a
// commit it comes first: it is the key that committed (as world_ui's MapUiInput reads them).
K::SystemResult TypeInConsole(K::MessageReader<I::KeyboardInput> keys, K::MessageReader<I::TextComposition> compositions,
                              K::MessageReader<I::TextCommitted> texts, K::Res<ClientControls> controls, K::Res<DeveloperRights> rights,
                              K::Res<SettingsFile> file, K::ResMut<ClientSettings> settings, K::ResMut<ConsoleState> state,
                              K::Query<K::Write<Ui::UiBindings>> roots, K::ResMut<GamePageRequest> page) {
    if (controls->consolePressed || (controls->escapePressed && state.Read().composition.empty())) {
        page->Request(GamePage::Playing);
        return {};
    }
    std::vector<TypedEvent> events;
    for (const I::KeyboardInput* key : keys.Read()) {
        if (key->state == I::ButtonState::Pressed) events.push_back({key->time, key});
    }
    for (const I::TextComposition* composition : compositions.Read()) events.push_back({composition->time, composition});
    for (const I::TextCommitted* text : texts.Read()) events.push_back({text->time, text});
    if (events.empty()) return {};
    std::stable_sort(events.begin(), events.end(), [](const TypedEvent& a, const TypedEvent& b) { return a.time < b.time; });

    ConsoleState& console = state.Get();
    ClientSettings next = settings.Read();
    bool ran = false;
    for (const TypedEvent& typed : events) {
        if (const auto* composition = std::get_if<const I::TextComposition*>(&typed.event)) {
            console.composition = (*composition)->text;
        } else if (const auto* text = std::get_if<const I::TextCommitted*>(&typed.event)) {
            console.composition.clear();
            console.line.Insert((*text)->text);
        } else if (console.composition.empty()) {
            ran = PressInConsole(*std::get<const I::KeyboardInput*>(typed.event), *rights, next, console) || ran;
        }
    }
    if (ran && next != settings.Read()) {
        settings.Get() = next;
        if (auto saved = SaveSettingsFile(*file, next); !saved) {
            Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the settings were not saved: " + Base::Describe(saved.error()));
            console.log.Print("設定を保存できませんでした");
        }
    }
    if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) bindings.Get() = Shown(console);
    return {};
}
struct TypeInConsoleSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.TypeInConsole";
};

// A check just turned on where the game has nothing for it: said once it is known, which is a frame or more after the
// line (ShowOutlines looks at the end of a frame, and the Sim World gathers the usable things only when asked).
K::SystemResult SayNothingToShow(K::Res<ClientSettings> settings, K::Res<DeveloperRights> rights, K::Res<CheckTargets> targets,
                                 K::Res<InterfaceLines> lines, K::ResMut<ConsoleState> state, K::Query<K::Write<Ui::UiBindings>> roots) {
    if (state.Read().asked.empty()) return {};
    ConsoleState& console = state.Get();
    std::erase_if(console.asked, [&](const ConsoleVariable* variable) {
        if (!ShowsCheck(*settings, *rights, variable->value)) return true;  // turned off again
        const std::optional<bool> there = (*targets).*variable->check->there;
        if (there == false) {
            if (auto text = present::Say(lines->lines, variable->check->nothing, {})) console.log.Print(std::move(*text));
        }
        return there.has_value();
    });
    if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) bindings.Get() = Shown(console);
    return {};
}

} // namespace

std::vector<Outline> OutlinesOf(const ClientSettings& settings, const DeveloperRights& rights, const std::span<const AimShape> bodies,
                                const std::span<const OccluderBox> targets, const std::span<const InteractableSnapshot> interactables,
                                const std::optional<K::EntityId> focus) {
    std::vector<Outline> outlines;
    if (ShowsCheck(settings, rights, &ClientSettings::showHitShapes)) {
        Outline hit{{}, kHitColor};
        for (const AimShape& body : bodies) AddOutline(hit.lines, body.shape);
        for (const OccluderBox& target : targets) AddOutline(hit.lines, P::Shape{target.box}, target.pose);
        outlines.push_back(std::move(hit));
    }
    if (ShowsCheck(settings, rights, &ClientSettings::showInteractables)) {
        Outline others{{}, kInteractableColor};
        Outline focused{{}, kFocusColor};
        for (const InteractableSnapshot& thing : interactables) AddOutline(focus == thing.id ? focused.lines : others.lines, thing.shape, thing.pose);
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
    r.Resource<ShownInteractables>({.name = "object_fps_pvp.ShownInteractables"});
    r.Resource<CheckTargets>({.name = "object_fps_pvp.CheckTargets"});
    // Not once the own player has set off (its departure closes the page too: ClosesOnDeparture).
    r.AddSystem<&OpenConsole>(InUpdate("object_fps_pvp.OpenConsole", {}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&EnterConsole>(OnState("object_fps_pvp.EnterConsole", SM::EnterScheduleName(GamePage::Console)));
    r.AddSystem<&StopTyping>(OnState("object_fps_pvp.StopTyping", SM::ExitScheduleName(GamePage::Console)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitConsole", SM::ExitScheduleName(GamePage::Console)));
    r.AddSystem<&TypeInConsole>(InUpdate(std::string(TypeInConsoleSystem::kName), {}, {SM::InState<GamePage, GamePage::Console>()}));
    r.AddSystem<&SayNothingToShow>(
        InUpdate("object_fps_pvp.SayNothingToShow", {TypeInConsoleSystem{}}, {SM::InState<GamePage, GamePage::Console>()}));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        ConsoleState console;
        console.document = world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.console"));
        console.registry = DeveloperRegistry();
        console.log.Print("help で一覧、Tab で補完、↑↓ で履歴、PageUp・PageDown で表示を送る");
        world.SetResource(std::move(console));
        world.SetResource(DeveloperRights{});
        world.SetResource(ShownInteractables{});
        world.SetResource(CheckTargets{});
        return {};
    });
}

} // namespace object_fps_pvp::client
