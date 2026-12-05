#include "object_connect/runtime/RuntimeWorld.hpp"

#include "object_connect/runtime/Drawing.hpp"
#include "object_connect/runtime/GameSound.hpp"

#include "object_connect/data/PuzzleCatalogLoader.hpp"
#include "object_connect/world/GameScreenState.hpp"
#include "object_connect/world/Messages.hpp"
#include "object_connect/world/ObjectConnectWorld.hpp"
#include "object_connect/world/Resources.hpp"

#include "engine/base/Log.hpp"
#include "engine/base/Result.hpp"
#include "engine/input/Input.hpp"
#include "engine/kernel/KernelError.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/World.hpp"
#include "engine/orchestration/OrchestrationError.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/WorldGeneration.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace object_connect::runtime {
namespace {

namespace A = GYO::Engine::Asset;
namespace I = GYO::Engine::Input;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace W = GYO::Engine::Window;
namespace WA = GYO::Engine::WorldAsset;

[[nodiscard]] K::SystemResult Failed(std::string message) {
    return GYO::Engine::Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, std::move(message)));
}

void LogWarning(const std::string& text) {
    GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Warning, "object_connect", text);
}

[[nodiscard]] std::string Describe(const std::vector<WA::AssetReadyFailure>& failures) {
    std::string text;
    for (const WA::AssetReadyFailure& failure : failures) {
        if (!text.empty()) text += "; ";
        text += failure.id.Empty() ? failure.writtenPath : failure.id.Text();
        if (!failure.parent.Empty()) text += " (named by " + failure.parent.Text() + ")";
        text += ": ";
        text += A::ToString(failure.code);
    }
    return text;
}

// Requests the content on the first generating frame and holds generation
// until it is Complete; then builds the catalog (the original Game::Initialize).
K::SystemResult LoadGameData(K::Res<WA::AssetRequests> requests, K::Res<WA::AssetView> view,
                             K::ResMut<GameContent> content, K::ResMut<UiText> text,
                             K::ResMut<world::Catalog> catalog, K::ResMut<O::WorldGeneration> generation) {
    if (content.Read().loaded) {
        return {};
    }
    if (content.Read().levels.Id().Empty()) {
        GameContent& c = content.Get();
        c.levels = requests->Load<LevelTable>(A::AssetId(kLevelsId));
        c.nodes = requests->Load<NodeTable>(A::AssetId(kNodesId));
        c.uiFont = requests->Load<GYO::Engine::Text::FontData>(A::AssetId(kUiFontId));
        for (std::size_t index = 0; index < kCursorIds.size(); ++index) {
            c.cursors[index] = requests->Load<GYO::Engine::Image::ImageData>(A::AssetId(kCursorIds[index]));
        }
        for (std::size_t index = 0; index < kSoundIds.size(); ++index) {
            c.sounds[index] = requests->Load<GYO::Engine::Audio::Clip>(A::AssetId(kSoundIds[index]));
        }
    }
    const GameContent& c = content.Read();
    const std::array<WA::UntypedHandle, 3> needed{c.levels, c.nodes, c.uiFont};
    const WA::AssetReadiness ready = view->Ready(needed);
    // The pictures are optional: a node table's or a map table's textures are their only dependencies (GameData's
    // loaders), so a failure under one of them is a picture's, and the drawing makes its own for it. The tables, the
    // maps and the font are not.
    std::vector<A::AssetId> pictureParents{c.nodes.Id()};
    if (const LevelTable* levels = view->Get(c.levels)) {
        for (const NamedFile<MapTable>& map : levels->maps) pictureParents.push_back(map.asset.Id());
    }
    std::vector<WA::AssetReadyFailure> required, pictures;
    for (const WA::AssetReadyFailure& failure : ready.failures) {
        const bool picture = std::find(pictureParents.begin(), pictureParents.end(), failure.parent) != pictureParents.end();
        (picture ? pictures : required).push_back(failure);
    }
    if (!required.empty()) {
        return Failed("the game's content did not load: " + Describe(required));
    }
    // Every loader is registered in the product's configure, before any request: a wait for one never ends.
    if (!ready.waitingForLoader.empty() || !ready.skipped.empty()) {
        std::string ids;
        for (const auto* list : {&ready.waitingForLoader, &ready.skipped}) {
            for (const A::AssetId& id : *list) ids += (ids.empty() ? "" : ", ") + id.Text();
        }
        return Failed("the game's content has no loader for: " + ids);
    }
    // The cursor pictures and the sounds are optional (the sounds as GameAudio::Initialize): wait for them, warn about
    // the ones that failed.
    const WA::AssetReadiness cursors = view->Ready({c.cursors[0], c.cursors[1], c.cursors[2]});
    const WA::AssetReadiness sounds =
        view->Ready({c.sounds[0], c.sounds[1], c.sounds[2], c.sounds[3]});
    if (ready.loaded != needed.size() || !ready.dependenciesFinished || !cursors.allFinished || !sounds.allFinished) {
        generation->Hold();
        return {};
    }
    if (!pictures.empty()) {
        LogWarning("some pictures did not load and are drawn by the game: " + Describe(pictures));
    }
    if (!cursors.failures.empty()) {
        LogWarning("some cursor pictures did not load; the system's cursor shows for them: " + Describe(cursors.failures));
    }
    if (!sounds.failures.empty()) {
        LogWarning("some sounds did not load and stay silent: " + Describe(sounds.failures));
    }
    for (std::size_t index = 0; index < kCursorIds.size(); ++index) {
        const auto* image = view->Get(c.cursors[index]);
        content->cursorShown[index] = image != nullptr && image->Width() > 0 && image->Height() > 0;
    }

    const LevelTable& levels = *view->Get(c.levels);
    const NodeTable& nodes = *view->Get(c.nodes);
    std::vector<PuzzleMapCsvSource> maps;
    maps.reserve(levels.maps.size());
    for (const NamedFile<MapTable>& map : levels.maps) {
        const MapTable* contents = view->Get(map.asset);
        if (contents == nullptr) {
            return Failed("the map '" + map.path + "' is not loaded with its level table");
        }
        maps.push_back({map.path, contents->csv});
    }
    world::Catalog parsed;
    std::string error;
    std::vector<std::string> warnings;
    if (!PuzzleCatalogLoader::Parse({levels.csv, nodes.csv, maps}, parsed.puzzles, error, &warnings)) {
        return Failed("the level data is not valid: " + error);
    }
    for (const std::string& warning : warnings) {
        LogWarning(warning);
    }
    if (parsed.puzzles.Empty()) {
        return Failed("the level data must contain at least one level");
    }
    auto font = text->context.AddFont(*view->Get(c.uiFont), 0);
    if (!font) {
        return Failed("the UI font did not open: " + GYO::Engine::Base::Describe(font.error()));
    }
    text->font = *font;
    for (std::size_t index = 0; index < kSoundIds.size(); ++index) {
        if (const GYO::Engine::Audio::Clip* clip = view->Get(c.sounds[index])) {
            content->clips[index] = *clip;
        }
    }
    catalog.Get() = std::move(parsed);
    content->loaded = true;
    return {};
}

// Keyboard state of one frame as the original InputSystem gave it.
struct Keys final {
    bool previous = false;
    bool next = false;
    bool enter = false;
    bool escape = false;
};

[[nodiscard]] Keys ReadKeys(const I::ButtonInput<I::KeyCode>& keys) {
    return {
        keys.JustPressed(I::KeyCode::W) || keys.JustPressed(I::KeyCode::ArrowUp),
        keys.JustPressed(I::KeyCode::S) || keys.JustPressed(I::KeyCode::ArrowDown),
        keys.JustPressed(I::KeyCode::Enter) || keys.JustPressed(I::KeyCode::NumpadEnter),
        keys.JustPressed(I::KeyCode::Escape),
    };
}

// The window's input as the game's FrameInput: the original InputSystem::Sample
// and the start of Game::Impl::Update up to GameFlow.
K::SystemResult ReadPlayerInput(K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<I::ButtonInput<I::MouseButton>> mouse,
                                K::Res<I::CursorPosition> cursor, K::Res<I::AccumulatedMouseMotion> motion,
                                K::Res<I::AccumulatedMouseScroll> scroll, K::Res<W::WindowState> window,
                                K::Res<world::ScreenState> screen, K::Res<world::Catalog> catalog,
                                K::Res<world::Session> session, K::Res<world::Playfield> playfield,
                                K::ResMut<PointerState> pointer, K::ResMut<MenuPagesState> pages,
                                K::ResMut<world::FrameInput> frame, K::ResMut<W::WindowRequest> request,
                                K::MessageWriter<W::WarpCursor> warp) {
    PointerState& state = pointer.Get();
    const GameScreen screenBeforeInput = screen->Current().value_or(GameScreen::MainMenu);
    const bool wrapPointer = session->board && screenBeforeInput == GameScreen::Playing &&
                             session->board->GetDefinition().wrapEdges && session->board->IsDragging();

    const AxisAlignedBox& bounds = playfield->bounds;
    const Vec2 clientSize = window->known
                                ? Vec2{window->LogicalSize().x, window->LogicalSize().y}
                                : Vec2{bounds.maximum.x - bounds.minimum.x, bounds.maximum.y - bounds.minimum.y};
    state.focused = window->focused;
    // The playfield's rectangle in the window (letterboxed when the window has another shape).
    state.fit = window->known ? FitPlayfield(window->physicalSize, window->scaleFactor) : std::nullopt;
    const Vec2 viewOrigin = state.fit ? state.fit->logicalOrigin : Vec2{};
    const Vec2 viewSize = state.fit ? state.fit->logicalSize : clientSize;
    const bool mapped = input::CanMapPointer(bounds, viewSize);
    // Locked while a vessel is dragged on a wrapEdges level (see PointerState::locked): the place the OS reports is
    // held, so the pointer follows the device's motion instead.
    const bool lock = wrapPointer && state.focused && mapped;
    if (lock && state.locked) {
        // In logical pixels with the OS's pointer speed: the product sets sdl_window's MouseMotionUnit::LogicalPixels.
        state.virtualClient += Vec2{motion->delta.x, motion->delta.y};
        state.lastClient = state.virtualClient;
    } else if (cursor->position) {
        state.lastClient = {cursor->position->x, cursor->position->y};
    }
    if (lock && !state.locked) {
        state.locked = true;
        state.virtualClient = state.lastClient;
    } else if (!lock && state.locked) {
        // Unlocked: the system's cursor comes back where the game's was.
        state.locked = false;
        const Vec2 back{std::clamp(state.virtualClient.x, 0.0f, (std::max)(clientSize.x - 1.0f, 0.0f)),
                        std::clamp(state.virtualClient.y, 0.0f, (std::max)(clientSize.y - 1.0f, 0.0f))};
        warp.Send(W::WarpCursor{{back.x, back.y}});
        state.lastClient = back;
    }
    const W::CursorGrab grab = lock ? W::CursorGrab::Locked : W::CursorGrab::None;
    if (request.Read().cursorGrab != grab) {
        request->cursorGrab = grab;
    }
    // Inside the client as the original's PtInRect: a held button keeps reporting places outside the window. A locked
    // pointer is the game's own and always counts as inside.
    state.insideClient = state.locked || (cursor->position.has_value() && state.lastClient.x >= 0.0f &&
                                          state.lastClient.y >= 0.0f && state.lastClient.x < clientSize.x &&
                                          state.lastClient.y < clientSize.y);
    const bool focusLost = state.previousFocused && !state.focused;
    state.previousFocused = state.focused;

    // Unfocused, the original read nothing but the focus (InputSystem::Sample),
    // and the frame still went through the UI with that (Game::Impl::Update).
    const Keys pressed = state.focused ? ReadKeys(*keys) : Keys{};
    // The pointer relative to the playfield's rectangle (the original mapped the whole client).
    const Vec2 local = state.lastClient - viewOrigin;
    Vec2 position = mapped ? input::ClientToPlayfield(local, bounds, viewSize) : local;
    std::optional<Vec2> unwrapped;

    bool leftHeld = false;
    bool leftPressed = false;
    bool leftReleased = false;
    int wheelDelta = 0;
    if (state.focused) {
        leftHeld = mouse->Pressed(I::MouseButton::Left);
        leftPressed = mouse->JustPressed(I::MouseButton::Left) || (leftHeld && !state.previousLeftHeld);
        leftReleased = mouse->JustReleased(I::MouseButton::Left) || (!leftHeld && state.previousLeftHeld);
        wheelDelta = static_cast<int>(std::lround(scroll->delta.y * static_cast<float>(ui::kWheelDeltaPerPage)));
    }
    state.previousLeftHeld = leftHeld;

    if (state.locked) {
        // The locked pointer is not stopped by any edge, so no relative motion is needed to tell a push; a crossing
        // moves the pointer itself (the OS cursor is held, nothing to warp).
        const input::PointerWrapResult wrapped = state.wrap.Sample({local, viewSize, Vec2{}, true}, bounds);
        position = wrapped.position;
        unwrapped = wrapped.unwrappedPosition;
        if (wrapped.warpTo) {
            state.virtualClient = *wrapped.warpTo + viewOrigin;
            state.lastClient = state.virtualClient;
        }
    } else {
        state.wrap.Reset();
    }

    // The UI before GameFlow (Game::Impl::Update): the hit test, then the page arrows.
    const std::size_t puzzleCount = catalog->puzzles.GetPuzzles().size();
    const bool hasNext = world::HasNextPuzzle(*catalog, *session);
    const bool solvedMenuReady = session->solvedElapsedSeconds >= world::kSolvedMenuDelaySeconds;
    // The menus see the cursor only over the window (the original's mouse place followed the cursor outside it).
    const ui::UiPoint point = state.focused && state.insideClient
                                  ? ui::UiPoint{position.x, position.y}
                                  : ui::UiPoint{std::numeric_limits<float>::quiet_NaN(),
                                                std::numeric_limits<float>::quiet_NaN()};
    ui::MenuPages& menuPages = pages->pages;
    const std::optional<std::size_t> hoveredItem =
        menuPages.HitTest(screenBeforeInput, point, puzzleCount, hasNext, solvedMenuReady);
    const bool keyboardNavigated = pressed.previous || pressed.next;
    const bool activationRequested =
        pressed.enter || pressed.escape || focusLost || (leftPressed && hoveredItem.has_value());
    const std::optional<std::size_t> pageSelection = menuPages.ApplyLevelSelectNavigation(
        point, leftPressed, wheelDelta, keyboardNavigated, activationRequested, screenBeforeInput);
    const bool finalResultsPageChanged = menuPages.ApplyFinalResultsNavigation(
        point, leftPressed, wheelDelta, keyboardNavigated, activationRequested, screenBeforeInput);
    const bool pageNavigationHandled = pageSelection.has_value() || finalResultsPageChanged;

    state.pointer = position;
    world::FrameInput input;
    input.menu.previousPressed = pressed.previous && !pageNavigationHandled;
    input.menu.nextPressed = pressed.next && !pageNavigationHandled;
    input.menu.confirmPressed = pressed.enter && !pageNavigationHandled;
    input.menu.escapePressed = pressed.escape;
    input.menu.focusLost = focusLost;
    input.menu.mousePrimaryPressed = leftPressed && !pageNavigationHandled;
    input.menu.hoveredItem = pageSelection ? pageSelection : hoveredItem;

    input.pointer.position = position;
    input.pointer.unwrappedPosition = unwrapped;
    input.pointer.leftPressed = leftPressed;
    input.pointer.leftHeld = leftHeld;
    input.pointer.leftReleased = leftReleased;
    frame.Get() = input;
    return {};
}

// The end of the frame: the cursor (Game::Impl::FinishFrame), the pages as
// shown (the paging half of GameUiRenderer::Draw) and quitting.
K::SystemResult PresentMenus(K::Res<world::ScreenState> screen, K::Res<world::ScreenRequest> request,
                             K::Res<world::MenuSelection> selection, K::Res<world::Catalog> catalog,
                             K::Res<world::Session> session, K::Res<world::RunResults> results,
                             K::Res<world::FrameInput> frame, K::ResMut<PointerState> pointer,
                             K::Res<GameContent> content, K::ResMut<MenuPagesState> pages, K::ResMut<CursorAppearance> cursor,
                             K::ResMut<W::WindowRequest> window, K::MessageReader<world::QuitChosen> quit) {
    const GameScreen shown = world::EffectiveScreen(*screen, *request);
    const std::size_t puzzleCount = catalog->puzzles.GetPuzzles().size();
    const bool hasNext = world::HasNextPuzzle(*catalog, *session);
    const bool solvedMenuReady = session->solvedElapsedSeconds >= world::kSolvedMenuDelaySeconds;
    const bool dragging = session->board && session->board->IsDragging();

    if (!session->board || shown != GameScreen::Playing || !dragging) {
        pointer->wrap.Reset();
    }

    const ui::UiPoint point{frame->pointer.position.x, frame->pointer.position.y};
    const bool overAction = pointer.Read().insideClient &&
                            pages.Read().pages.IsPointerOverAction(shown, point, puzzleCount, hasNext, solvedMenuReady);
    // The game's cursor where it replaces the system's, if the icon's picture loaded (else the system's shows).
    const MouseCursorIcon icon = ResolveMouseCursorIcon(shown, dragging, overAction);
    CursorAppearance next{icon, ShouldUseCustomMouseCursor(pointer.Read().focused, pointer.Read().insideClient) &&
                                    content->cursorShown[static_cast<std::size_t>(icon)]};
    if (cursor.Read().icon != next.icon || cursor.Read().custom != next.custom) {
        cursor.Get() = next;
    }
    // The game draws its own cursor (DrawFrame) where it replaces the system's.
    if (window.Read().cursorVisible == next.custom) {
        window->cursorVisible = !next.custom;
    }

    pages->pages.Present(shown, selection->item, puzzleCount, results->summary.stages.size());

    if (!quit.Read().empty() && !window.Read().close) {
        window->close = true;
    }
    return {};
}

K::SystemOptions InUpdate(std::string name, std::vector<K::OrderTarget> before, std::vector<K::OrderTarget> after,
                          std::vector<K::ConditionRef> conditions) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    mount.before = std::move(before);
    mount.after = std::move(after);
    mount.conditions = std::move(conditions);
    options.mounts.push_back(std::move(mount));
    return options;
}

} // namespace

void BuildRuntime(O::WorldSetup& setup) {
    world::BuildWorld(setup, world::WorldOptions{{O::AfterGenerating()}});
    BuildSound(setup);
    BuildDrawing(setup);
    K::Registrar& r = setup.Registrar();
    r.Resource<GameContent>({.name = "object_connect.GameContent"});
    r.Resource<UiText>({.name = "object_connect.UiText"});
    r.Resource<PointerState>({.name = "object_connect.PointerState"});
    r.Resource<MenuPagesState>({.name = "object_connect.MenuPages"});
    r.Resource<CursorAppearance>({.name = "object_connect.CursorAppearance"});
    r.AddSystem<&LoadGameData>(InUpdate("object_connect.LoadGameData", {}, {}, {O::WhileGenerating()}));
    r.AddSystem<&ReadPlayerInput>(InUpdate("object_connect.ReadPlayerInput", {world::CancelDragOnLeaveSystem{}},
                                           {}, {O::AfterGenerating()}));
    r.AddSystem<&PresentMenus>(
        InUpdate(std::string(PresentMenusSystem::kName), {}, {world::TickSolvedTimerSystem{}}, {O::AfterGenerating()}));
    setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(GameContent{});
        world.SetResource(UiText{});
        world.SetResource(PointerState{});
        world.SetResource(MenuPagesState{});
        world.SetResource(CursorAppearance{});
        return {};
    });
}

} // namespace object_connect::runtime
