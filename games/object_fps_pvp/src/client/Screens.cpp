#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/client/DeveloperMode.hpp"

#include "client/ClientExchange.hpp"
#include "client/GameOrigin.hpp"
#include "client/OwnStash.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/ScreenFigures.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Log.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/state_machine/RegisterStateMachine.hpp"

#include "client/Pages.hpp"
#include "client/SettingsInForce.hpp"
#include "client/SettingsPage.hpp"
#include "gyo/GameConfig.hpp"

#include "object_fps_pvp/match/AdmissionRefusal.hpp"

#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <variant>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace N = GYO::Engine::Net;
namespace PW = object_fps_pvp::world;
namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace PO = GYO::Engine::PerformanceOverlay;
namespace T = GYO::Engine::Transform;
namespace Ui = GYO::Engine::Ui;
namespace W = GYO::Engine::Window;
namespace WA = GYO::Engine::WorldAsset;
namespace SM = GYO::Engine::StateMachine;

namespace {

// --frames: the window closes itself when the budget runs out (every screen counts on: FrameNotes is carried).
K::SystemResult CountFrames(K::ResMut<FrameNotes> notes, K::ResMut<W::WindowRequest> request) {
    if (notes.Read().framesLeft > 0 && --notes->framesLeft == 0) request->close = true;
    return {};
}

// The settings in force show or hide the engine's performance overlay (written only when they differ).
K::SystemResult FollowPerformanceOverlay(K::Res<ClientSettings> settings, K::ResMut<PO::PerformanceOverlayConfig> config) {
    if (config.Read().visible != settings->performanceOverlay) config->visible = settings->performanceOverlay;
    return {};
}

// Whether the screen's document is shown; when it is not, why (its asset failed, or world_ui wrote the root's failure:
// a document that does not validate, a missing binding, a font it could not add). Noted once for the program to log.
K::SystemResult WatchDocument(K::Query<K::Read<Ui::UiRoot>, K::Read<Ui::UiRootState>> roots, K::Res<WA::AssetView> view,
                              K::ResMut<FrameNotes> notes) {
    roots.ForEach([&](K::EntityId, const Ui::UiRoot& root, const Ui::UiRootState& state) {
        // (a backdrop alone is not the screen shown)
        if (state.shown && !state.failure && root.acceptsInput && !notes.Read().shown) notes->shown = true;
        if (!notes.Read().failure.empty()) return;
        if (state.failure) {
            notes->failure = "the document of canvas '" + root.canvas + "': " + state.failure->message;
        } else if (const auto* handle = std::get_if<A::Handle<Ui::UiAsset>>(&root.document)) {
            if (view->State(*handle) == A::AssetState::Failed) {
                const auto* failure = view->Failure(*handle);
                notes->failure = "the document of canvas '" + root.canvas +
                                 "' did not load: " + (failure != nullptr ? Base::Describe(*failure) : std::string("Failed"));
            }
        }
    });
    return {};
}

// The settings' resolution is in physical pixels: once the window says its scale factor (and whenever it changes: a
// screen of another scale), it is asked for the logical size that shows them.
K::SystemResult FitWindow(K::Res<W::WindowState> window, K::Res<ClientSettings> settings, K::ResMut<WindowFit> fit,
                          K::MessageWriter<W::ResizeWindow> resize) {
    if (!window->known || window->scaleFactor == fit.Read().scale) return {};
    fit->scale = window->scaleFactor;
    resize.Send(W::ResizeWindow{WindowSizeFor(settings->resolution, window->scaleFactor)});
    return {};
}

// ---- The main menu (assets/object_fps_pvp/ui/pvp_title.json): two pages, MenuPage::Main (canvas "menu") and
// MenuPage::Settings (client/SettingsPage.hpp, a document of its own), each with its own root, put when the page is
// entered and taken away when it is left.

// Where the player's character stands beside the menu.
constexpr FigurePlace kMenuFigure{350.0F, 385.0F, 690.0F};

// The menu page's document (held for the screen, so its root finds it loaded) and the menu's first status line.
struct MenuDocument final {
    static constexpr bool kInSummary = false;
    A::Handle<Ui::UiAsset> document;
    std::string status;
};

// MenuPage.Enter.Main / Exit.Main.
K::SystemResult EnterMenuMain(K::Res<MenuDocument> menu, K::Res<InterfaceLines> lines, PageRoots roots) {
    Ui::UiBindings bindings;
    bindings.Set("status", menu->status.empty() ? present::Tell(lines->lines, present::UiLine::MenuPick) : menu->status);
    PutPageRoot(roots, kScreenRoot, menu->document, "menu", std::move(bindings));
    return {};
}
K::SystemResult ExitMenuMain(PageRoots roots) {
    TakePageRoot(roots, kScreenRoot);
    return {};
}

// The menu page: pvp.solo, pvp.multi (other screens), pvp.settings (the settings page), pvp.quit.
K::SystemResult MenuActions(K::MessageReader<Ui::UiAction> actions, K::ResMut<ScreenRequest> request, K::ResMut<MenuPageRequest> page,
                            K::ResMut<W::WindowRequest> window) {
    for (const Ui::UiAction* action : actions.Read()) {
        const std::string& id = action->action;
        if (id == "pvp.quit") window->close = true;
        if (id == "pvp.solo") request->next = ScreenChange{.screen = Screen::SoloRoom};
        if (id == "pvp.multi") request->next = ScreenChange{.screen = Screen::Lobby};
        if (id == "pvp.settings") page->Request(MenuPage::Settings);
    }
    return {};
}

// The settings page closed: the menu again, which says why when the page could not be shown.
K::SystemResult LeaveSettings(K::Res<SettingsPage> settings, K::ResMut<MenuDocument> menu, K::ResMut<MenuPageRequest> page) {
    if (!settings->closing) return {};
    if (!settings->problem.empty()) menu->status = settings->problem;
    page->Request(MenuPage::Main);
    return {};
}

// ---- The start screen (boot-logo declaration 4.5, 4.6; revision 2): nothing of its own under the engine's boot logo.
// The content loads on another thread while the Frame World generates (its loading holds generation, O-14); the boot
// logo keeps every World generating while it shows and waits for that loading. Once generation ends (loaded, the logo
// faded), the next screen. Input is not read here, so a key pressed under the logo reaches no menu.

struct SplashState final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<ClientContent> content;
    PW::WorkerTask<ClientContent::Loaded> load;  // empty: the content was given, or it has been taken
    ScreenChange next;
    std::string savePath;
};

// While generating: holds generation until the content is in; content that did not load closes the window.
K::SystemResult LoadContent(K::ResMut<SplashState> splash, K::ResMut<O::WorldGeneration> generation, K::ResMut<FrameNotes> notes,
                            K::ResMut<W::WindowRequest> window) {
    SplashState& state = splash.Get();
    if (state.content->game) return {};
    std::optional<ClientContent::Loaded> loaded = state.load.Take();
    if (!loaded) {
        if (notes.Read().content.empty()) generation->Hold();
        return {};
    }
    if (!loaded->error.empty()) {
        notes->content = std::move(loaded->error);
        window->close = true;
        return {};
    }
    state.content->game = std::move(loaded->game);
    state.content->presentation = std::move(loaded->presentation);
    state.content->merchants = std::move(loaded->merchants);
    state.content->quests = std::move(loaded->quests);
    return {};
}

// While generating: holds generation until the screens' font is loaded or has failed, so the next screen's words are there
// with its first frame.
K::SystemResult WaitForFont(K::Res<ScreenFont> font, K::Res<WA::AssetView> assets, K::ResMut<O::WorldGeneration> generation) {
    if (!assets->Ready({font->font}).allFinished) generation->Hold();
    return {};
}

// Once generation has ended: the next screen (none when the content did not load). Without the font its words are missing,
// so the log says why. A play asked for that cannot begin closes the window instead.
K::SystemResult LeaveSplash(K::Res<SplashState> splash, K::Res<ScreenFont> font, K::Res<WA::AssetView> assets, K::ResMut<ScreenRequest> request,
                            K::ResMut<FrameNotes> notes, K::ResMut<W::WindowRequest> window) {
    if (request.Read().next || !splash->content->game || !notes.Read().play.empty()) return {};
    if (const auto* failure = assets->Failure(font->font)) {
        Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the screens' font did not load: " + Base::Describe(*failure));
    }
    if (!splash->next.play) {
        request->next = splash->next;
        return {};
    }
    std::string error;
    request->next = EnterPlay(*splash->content->game, *splash->next.play, splash->savePath, error);
    if (!request.Read().next) {
        notes->play = std::move(error);
        window->close = true;
    }
    return {};
}

// A System in a page's enter or exit schedule.
K::SystemOptions OnPage(std::string name, std::string schedule) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::move(schedule);
    mount.stage = std::string(SM::kEnterExitStage);
    options.mounts.push_back(std::move(mount));
    return options;
}

} // namespace

bool SimPlays(const Screen screen) noexcept { return screen == Screen::MultiGame; }
bool SoloPlays(const Screen screen) noexcept { return screen == Screen::SoloGame; }

std::string SavePath(const std::string& dataDirectory) {
    return dataDirectory.empty() ? std::string() : dataDirectory + "/save.json";
}

namespace {

// What the Match's admission refusing an attempt says of the game (disconnect-keep-seat declaration 4.7's table, by the
// refusal's code: match::DecodeAdmissionRefusal). The token's refusals are not the game's end: a Gateway that could not
// ask for a new token gave the old one (stale, or not this user's or this Match's), and a later attempt asks again.
// Left the match and full are: the seat is gone. A refusal without a code this build knows is judged the game's end
// too, as every refusal but the token's: the token's are the only ones known to pass, and trying an unknown one again
// would only keep the player waiting for the same end (the flow's give-up, EndAttempt, after hold_seconds).
ResumeVerdict JudgeRefusal(const std::optional<match::AdmissionRefusal> refusal) noexcept {
    if (!refusal) return ResumeVerdict::Ended;
    switch (*refusal) {
    case match::AdmissionRefusal::Length:
    case match::AdmissionRefusal::Version:
    case match::AdmissionRefusal::Signature:
    case match::AdmissionRefusal::Match:
    case match::AdmissionRefusal::User:
    case match::AdmissionRefusal::Expired: return ResumeVerdict::Retry;
    case match::AdmissionRefusal::LeftMatch:
    case match::AdmissionRefusal::MatchFull: return ResumeVerdict::Ended;
    }
    return ResumeVerdict::Ended;
}

} // namespace

ResumeVerdict JudgeAttemptEnd(const N::DisconnectReason reason, const std::string_view detail) noexcept {
    switch (reason) {
    case N::DisconnectReason::Refused: return JudgeRefusal(match::DecodeAdmissionRefusal(detail));
    case N::DisconnectReason::ProtocolMismatch:
    case N::DisconnectReason::StepLengthMismatch:
    case N::DisconnectReason::IdRangeOverlap:
    case N::DisconnectReason::FingerprintMismatch:
    case N::DisconnectReason::ClosedByRemote: return ResumeVerdict::Ended;
    case N::DisconnectReason::Closed:
    case N::DisconnectReason::Timeout:
    case N::DisconnectReason::ChallengeFailed:
    case N::DisconnectReason::HandshakeTimeout: return ResumeVerdict::Retry;
    }
    return ResumeVerdict::Retry;
}

EntryCarried NewEntry() {
    std::random_device device;
    std::uint64_t request = 0;
    while (request == 0) request = std::uint64_t{device()} << 32 | device();
    return EntryCarried{request, {}, false};
}

ScreenChange EnterGame(ScreenChange change, const Screen from, const std::string& dataDirectory) {
    // The Client starts (the start screen goes on) with a game it may still be in: ResumeMatch first, before the menu
    // and before --connect's game (disconnect-keep-seat declaration 4.7, entrance 2). A save that does not read is
    // said where it is read next.
    if (from == Screen::Splash) {
        if (auto save = ReadSave(SavePath(dataDirectory)); save && save->body.match) {
            return ScreenChange{.screen = Screen::ResumeMatch, .resume = ResumeState{.entry = *save->body.match, .atStart = true}};
        }
    }
    if (change.screen != Screen::MultiGame || change.entry) return change;
    // A new entry: its request now; what it carries is read from the save at the first hand-in (HandIn), and only on a
    // stage that takes the carried items.
    change.entry = NewEntry();
    return change;
}

bool ScreenChangeWanted(O::Product& product) {
    const auto* request = std::as_const(product.World("Frame").GetWorld()).Resource<ScreenRequest>();
    return request != nullptr && request->next.has_value() && !request->held && !request->waitsForStash;
}

Base::Result<void, O::OrchestrationError> ChangeScreen(O::Product& product) {
    auto* director = product.Buffer().Find<ScreenDirector>();
    GYO_ASSERT(director != nullptr && "the Client's Product needs ConfigureClient (it makes its ScreenDirector)");
    auto* request = product.World("Frame").GetWorld().ResourceMut<ScreenRequest>();
    if (request == nullptr || !request->next) return {};
    const bool simBefore = SimPlays(director->Current().screen);
    const bool soloBefore = SoloPlays(director->Current().screen);
    const auto* start = std::as_const(product.Buffer()).Find<ClientStart>();
    ScreenChange next = EnterGame(std::move(*request->next), director->Current().screen, start != nullptr ? start->dataDirectory : std::string());
    request->next.reset();
    const bool simAfter = SimPlays(next.screen);
    const bool soloAfter = SoloPlays(next.screen);
    director->Enter(std::move(next));
    // Neither World's last picture or controls reach the next screen.
    auto* exchange = product.Buffer().Find<ClientExchange>();
    if (exchange != nullptr) exchange->Reset();
    if (soloBefore || soloAfter) {
        if (auto replaced = product.ReplaceWorld("Solo", {}); !replaced) return Base::Err(std::move(replaced).error());
    }
    if (simBefore || simAfter) {
        if (auto replaced = product.ReplaceWorld("Sim", {}); !replaced) return Base::Err(std::move(replaced).error());
    }
    if (exchange != nullptr) {
        // Before the next Frame World, which reads the save. A single player's game has written what it leaves (or leaves the
        // file as it was), and the Match a request went to is not come back to from one.
        if (simBefore) SettleStash(exchange->Stash(), *std::as_const(product.World("Frame").GetWorld()).Resource<GameOrigin>());
        if (soloBefore || soloAfter) exchange->Stash().Clear();
    }
    return product.ReplaceWorld("Frame", {});
}

Base::Result<bool, GYO::Engine::IO::IOError> SaveSettingsFile(const SettingsFile& file, const ClientSettings& settings) {
    if (file.path.empty()) return false;
    if (auto saved = SaveSettings(file.path, settings); !saved) return Base::Err(std::move(saved.error()));
    return true;
}

K::SystemOptions InScreenUpdate(std::string name, std::vector<K::OrderTarget> after, std::vector<K::ConditionRef> conditions) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    mount.after = std::move(after);
    mount.conditions = std::move(conditions);
    options.mounts.push_back(std::move(mount));
    return options;
}

void PlaceScreenCamera(K::World& world, const K::EntityId id) {
    // The camera the document is laid out in (its target is the window: window_camera writes the size).
    world.Insert(id, C::Camera{});
    world.Insert(id, C::Camera2d{});
    world.Insert(id, C::CameraTarget{});
    world.Insert(id, C::Projection{C::OrthographicProjection::Default2d()});
    world.Insert(id, C::ComputedCamera{});
    world.Insert(id, C::CameraView{});
    const T::Transform at;
    world.Insert(id, at);
    world.Insert(id, T::GlobalTransform{T::ToMatrix(at)});
}

A::Handle<Ui::UiAsset> PlaceScreenDocument(K::World& world, const std::string_view documentId, const std::string_view canvas,
                                           Ui::UiBindings bindings, Ui::UiTextFilter filter) {
    PlaceScreenCamera(world);
    // The document, asked for by its asset id; shown once it and its font are loaded.
    A::Handle<Ui::UiAsset> document = world.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId(std::string(documentId)));
    Ui::UiRoot root;
    root.document = document;
    root.canvas = std::string(canvas);
    root.camera = kScreenCamera;
    root.filter = std::move(filter);
    world.Insert(kScreenRoot, std::move(root));
    world.Insert(kScreenRoot, Ui::UiRootState{});
    world.Insert(kScreenRoot, std::move(bindings));
    return document;
}

void PutPageRoot(PageRoots& roots, const K::EntityId id, A::Handle<Ui::UiAsset> document, std::string canvas, Ui::UiBindings bindings,
                 const K::EntityId camera, const std::int32_t order) {
    Ui::UiRoot root;
    root.document = std::move(document);
    root.canvas = std::move(canvas);
    root.camera = camera;
    root.order = order;
    roots.Insert(id, std::move(root));
    roots.Insert(id, Ui::UiRootState{});
    roots.Insert(id, std::move(bindings));
}

void TakePageRoot(PageRoots& roots, const K::EntityId id) {
    roots.Remove<Ui::UiRoot>(id);
    roots.Remove<Ui::UiRootState>(id);
    roots.Remove<Ui::UiBindings>(id);
}

std::string WithNote(const present::UiLines& lines, std::string status, const std::string& note) {
    if (note.empty()) return status;
    return status.empty() ? note : present::Tell(lines, present::UiLine::StatusNote, {{"status", std::move(status)}, {"note", note}});
}

void BuildScreenCommon(O::WorldSetup& setup, const present::UiLines& lines) {
    K::Registrar& r = setup.Registrar();
    const auto* director = setup.ProductBuffer().Find<ScreenDirector>();
    const Screen screen = director != nullptr ? director->Current().screen : Screen::Menu;
    r.Resource<ScreenRequest>({.name = "object_fps_pvp.ScreenRequest"});
    r.Resource<FrameNotes>({.name = "object_fps_pvp.FrameNotes"});
    setup.CarryOver<FrameNotes>("object_fps_pvp.FrameNotes");
    r.Resource<ClientSettings>({.name = "object_fps_pvp.ClientSettings"});
    setup.CarryOver<ClientSettings>("object_fps_pvp.ClientSettings");
    r.Resource<GatewayClient>({.name = "object_fps_pvp.GatewayClient"});
    setup.CarryOver<GatewayClient>("object_fps_pvp.GatewayClient");
    r.Resource<WindowFit>({.name = "object_fps_pvp.WindowFit"});
    setup.CarryOver<WindowFit>("object_fps_pvp.WindowFit");
    r.Resource<SettingsFile>({.name = "object_fps_pvp.SettingsFile"});
    r.Resource<ScreenFont>({.name = "object_fps_pvp.ScreenFont"});
    // The start screen's frames under the boot logo (while it generates) are not the screens a --frames run checks.
    std::vector<K::ConditionRef> counted;
    if (screen == Screen::Splash) counted.push_back(O::AfterGenerating());
    r.AddSystem<&CountFrames>(InScreenUpdate("object_fps_pvp.CountFrames", {}, std::move(counted)));
    r.AddSystem<&FitWindow>(InScreenUpdate("object_fps_pvp.FitWindow"));
    K::SystemOptions watch;
    watch.name = "object_fps_pvp.WatchDocument";
    K::Mount last;
    last.schedule = std::string(O::DefaultSchedules::frame);
    last.stage = std::string(O::DefaultSchedules::last);
    watch.mounts.push_back(std::move(last));
    r.AddSystem<&WatchDocument>(std::move(watch));
    // Before the overlay's Update: a switch applied in a frame shows from the next.
    K::SystemOptions follow;
    follow.name = "object_fps_pvp.FollowPerformanceOverlay";
    K::Mount before;
    before.schedule = std::string(O::DefaultSchedules::frame);
    before.stage = std::string(O::DefaultSchedules::preUpdate);
    follow.mounts.push_back(std::move(before));
    r.AddSystem<&FollowPerformanceOverlay>(std::move(follow));
    BuildMasterVolume(setup);
    // The first World's notes start from the product's budget; a replaced World's come carried (O-7: a prepare
    // function that puts a default does not overwrite a value already there).
    const auto* start = setup.ProductBuffer().Find<ClientStart>();
    GYO_ASSERT(start != nullptr && "the Client's Product needs ConfigureClient (it keeps its ClientStart)");
    const bool gatewayNeeded = screen == Screen::Lobby || screen == Screen::Room || screen == Screen::MultiGame;
    setup.Prepare([start = *start, gatewayNeeded, lines](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        w.SetResource(ScreenRequest{});
        w.SetResource(InterfaceLines{lines});
        if (w.Resource<FrameNotes>() == nullptr) w.SetResource(FrameNotes{start.frames, false, {}, {}, {}});
        if (w.Resource<ClientSettings>() == nullptr) w.SetResource(start.settings);
        if (w.Resource<WindowFit>() == nullptr) w.SetResource(WindowFit{});
        w.SetResource(SettingsFile{start.settingsPath});
        w.SetResource(ScreenFont{w.ResourceMut<WA::AssetRequests>()->Load<GYO::Engine::Text::FontData>(A::AssetId(std::string(kUiFont)))});
        PlaceGatewayClient(w, start, gatewayNeeded);
        return {};
    });
}

void BuildSplash(O::WorldSetup& setup, std::shared_ptr<ClientContent> content, ScreenChange next, const std::string& dataDirectory,
                 A::AssetExecutor* const jobs) {
    K::Registrar& r = setup.Registrar();
    r.Resource<SplashState>({.name = "object_fps_pvp.SplashState"});
    r.AddSystem<&LoadContent>(InScreenUpdate("object_fps_pvp.LoadContent", {}, {O::WhileGenerating()}));
    r.AddSystem<&WaitForFont>(InScreenUpdate("object_fps_pvp.WaitForFont", {}, {O::WhileGenerating()}));
    r.AddSystem<&LeaveSplash>(InScreenUpdate("object_fps_pvp.LeaveSplash", {}, {O::AfterGenerating()}));
    GYO_ASSERT((content->game || content->load) && "the start screen needs the content or its load");
    setup.Prepare([content = std::move(content), next = std::move(next), savePath = SavePath(dataDirectory), jobs](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        SplashState state{content, {}, next, savePath};
        if (!content->game) state.load = PW::WorkerTask<ClientContent::Loaded>::Start(jobs, content->load);
        w.SetResource(std::move(state));
        return {};
    });
}

void BuildMenu(O::WorldSetup& setup, const ScreenChange& change, const character::CharacterDefinition& player, const present::UiLines& lines) {
    K::Registrar& r = setup.Registrar();
    r.Resource<MenuDocument>({.name = "object_fps_pvp.MenuDocument"});
    SM::RegisterStateMachine<MenuPage>(setup);
    r.AddSystem<&EnterMenuMain>(OnPage("object_fps_pvp.EnterMenuMain", SM::EnterScheduleName(MenuPage::Main)));
    r.AddSystem<&ExitMenuMain>(OnPage("object_fps_pvp.ExitMenuMain", SM::ExitScheduleName(MenuPage::Main)));
    K::SystemOptions menu = InScreenUpdate("object_fps_pvp.MenuActions");
    menu.mounts.front().conditions.push_back(SM::InState<MenuPage, MenuPage::Main>());
    r.AddSystem<&MenuActions>(std::move(menu));
    const K::ConditionRef inSettings = SM::InState<MenuPage, MenuPage::Settings>();
    BuildSettingsPage(setup, SM::EnterScheduleName(MenuPage::Settings), SM::ExitScheduleName(MenuPage::Settings), inSettings);
    r.AddSystem<&LeaveSettings>(InScreenUpdate("object_fps_pvp.LeaveSettings", {SettingsActionsSystem{}}, {inSettings}));
    const auto* start = setup.ProductBuffer().Find<ClientStart>();
    GYO_ASSERT(start != nullptr && "the Client's Product needs ConfigureClient (it keeps its ClientStart)");
    setup.Prepare([status = change.status, developerNote = DeveloperModeNote(lines, start->settingsPath)](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        w.SetResource(MenuDocument{w.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.title")), status});
        PlaceSettingsPage(w, kSettingsRoot, kScreenCamera, false, developerNote);
        PlaceScreenCamera(w);
        // The pages' roots: the entities are there from the start (a page's enter puts the root's components on them).
        w.Insert(kScreenRoot, T::Transform{});
        w.Insert(kSettingsRoot, T::Transform{});
        return {};
    });
    BuildScreenFigures(setup, player, {kMenuFigure});
}

} // namespace object_fps_pvp::client
