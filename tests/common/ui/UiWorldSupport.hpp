#pragma once

// A gyo.ui document laid out, drawn and updated the way a Product shows it (docs/architecture/target/v2/
// ui-node-entities-declaration.zh-Hant.md, section 8.2 (a)): a Game World with world_ui, the document's canvas on a
// root, a 2D camera on a target of the viewport's size, the bindings in the root's UiBindings, the frame's UiInput
// written by the test (world_ui's default mapping off), and the mouse's PointerInput too (picking's default mapping
// off; Press, Release and Move queue them for the next frame, Click runs two). Each call runs one frame and reads what
// world_ui left: the
// actions it sent, the draw list from the root's state, the focus and the edit from the root's state and the element
// entities, the layout from their UiComputedNode (what the layout System wrote), or from the same-frame query a
// System of the test asks in Update.

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/picking/PickingState.hpp"
#include "engine/picking/Pointer.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/asset/AssetStore.hpp"
#include "engine/ui/UiAppearanceLoader.hpp"
#include "engine/ui/UiPointerDefaults.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_ui/WorldUiModule.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

#include "UiTestSupport.hpp"

namespace GYO::Test::UiSupport {

namespace Picking = GYO::Engine::Picking;

// The test's own entities take small ids (put by the test as a host puts them); the allotter, which gives world_ui its
// element entities, takes ids above them (as a Product keeps its fixed ids out of its range).
[[nodiscard]] inline Engine::EntityIds::EntityIdsOptions TestEntityIds() { return {1'000'000, 0xFFFF'FFFFULL}; }

// An author's file for the World and the content it is in: the appearance (UiOptions::appearance, ui's
// UiAppearanceLoader registered) or the pointer defaults (UiOptions::pointerDefaults, UiPointerDefaultsLoader).
struct UiWorldAppearance final {
    std::string asset;
    Engine::WorldAsset::AssetOptions content;
};

class UiWorld final {
public:
    // json's canvas in a viewport of viewport's size; text is the World's UiText (the fonts the test gives it).
    UiWorld(std::string_view json, std::string_view canvas, Ui::UiViewport viewport, Ui::UiText text)
        : UiWorld(Parse(json), canvas, viewport, std::move(text)) {}

    // appearance: an author's appearance file (UiOptions::appearance); oneStage: input in composition's stage (Main /
    // PostUpdate) too; pointerDefaults: an author's ui_pointer file (UiOptions::pointerDefaults; its content replaces
    // appearance's when both are given).
    UiWorld(std::shared_ptr<const Ui::UiDocument> document, std::string_view canvas, Ui::UiViewport viewport,
            Ui::UiText text, const UiWorldAppearance* appearance = nullptr, const bool oneStage = false,
            const UiWorldAppearance* pointerDefaults = nullptr)
        : product_(Make(appearance, oneStage, pointerDefaults)) {
        Kernel::World& world = World();
        world.SetResource(std::move(text));
        world.SetResource(LayoutAsk{});
        world.SetResource(ShowAsk{});
        world.SetResource(ActionLog{});
        world.SetResource(PointerQueue{});
        world.SetResource(Hooks{});
        Resize(viewport);
        Camera(world);
        Ui::UiRoot root;
        root.document = std::move(document);
        root.canvas = std::string(canvas);
        world.Insert(kRoot, root);
        world.Insert(kRoot, Ui::UiRootState{});
        world.Insert(kRoot, Ui::UiBindings{});
        // One frame without input or bindings: the camera's viewport is computed (in the compose stage) and the
        // canvas shown, its focus at default_focus, so the first frame the test runs takes its input.
        Run({});
    }

    // The camera's target is viewport's size (whole pixels) from the next frame.
    void Resize(const Ui::UiViewport viewport) {
        World().ResourceMut<Engine::Camera::CameraTargetSizes>()->Set(
            Engine::Camera::CameraTarget{0},
            Engine::Camera::TargetSize{{static_cast<int>(viewport.width), static_cast<int>(viewport.height)}, 1.0F});
    }

    // The root shows canvas from the next frame.
    void Activate(std::string_view canvas) {
        Ui::UiRoot root = *World().Get<Ui::UiRoot>(kRoot);
        root.canvas = std::string(canvas);
        World().Insert(kRoot, std::move(root));
    }

    // The root shows json from the next frame (the same canvas; world_ui spawns its elements again).
    void Show(std::string_view json) {
        Ui::UiRoot root = *World().Get<Ui::UiRoot>(kRoot);
        root.document = Parse(json);
        World().Insert(kRoot, std::move(root));
    }

    // One frame with no input in which a System of the test shows json and writes bindings in Update (after the
    // update of the frame's input, before its layout: what a game's System may do).
    void ShowInUpdate(std::string_view json, const Ui::UiBindingTable& bindings) {
        ShowAsk& ask = *World().ResourceMut<ShowAsk>();
        ask.document = Parse(json);
        ask.bindings = bindings;
        *World().ResourceMut<Ui::UiInput>() = {};
        World().ResourceMut<ActionLog>()->actions.clear();
        auto ran = product_->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }

    // The root's text fields keep what filter returns (UiRoot::filter) from the next frame.
    void SetFilter(Ui::UiTextFilter filter) {
        Ui::UiRoot root = *World().Get<Ui::UiRoot>(kRoot);
        root.filter = std::move(filter);
        World().Insert(kRoot, std::move(root));
    }

    [[nodiscard]] Kernel::World& World() { return product_->World("Game").GetWorld(); }
    [[nodiscard]] Ui::UiText& Text() { return *World().ResourceMut<Ui::UiText>(); }
    [[nodiscard]] const Ui::UiRootState& State() {
        const Ui::UiRootState* state = World().Get<Ui::UiRootState>(kRoot);
        REQUIRE(state != nullptr);
        return *state;
    }

    // One frame with bindings and no input; the frame drawn, or the root's failure.
    [[nodiscard]] Ui::UiResult<Ui::UiFrame> Compose(const Ui::UiBindingTable& bindings) {
        Run(bindings);
        return Frame();
    }

    // One frame with input and bindings; the actions the root sent, in order, or the root's failure.
    [[nodiscard]] Ui::UiResult<std::vector<Ui::UiAction>> Update(const Ui::UiInput& input,
                                                                 const Ui::UiBindingTable& bindings) {
        Run(bindings, input);
        const Ui::UiRootState& state = State();
        if (state.failure) return Engine::Base::Err(*state.failure);
        return std::move(World().ResourceMut<ActionLog>()->actions);
    }

    // What the last frame drew, or the root's failure (no frame is run).
    [[nodiscard]] Ui::UiResult<Ui::UiFrame> Frame() {
        const Ui::UiRootState& state = State();
        if (state.failure) return Engine::Base::Err(*state.failure);
        return Ui::UiFrame{state.drawList, state.editArea, state.skipped};
    }

    // The mouse at (x, y) (logical pixels of the window, the viewport's here) in the next frame: its button pressed,
    // released, or a move there.
    void Press(const float x, const float y) { Queue(Picking::PointerInput::Action::Press, x, y); }
    void Release(const float x, const float y) { Queue(Picking::PointerInput::Action::Release, x, y); }
    void Move(const float x, const float y) { Queue(Picking::PointerInput::Action::Move, x, y); }

    // A click at (x, y) with bindings: pressed in one frame, released in the next (picking's release and click go to
    // the hover of the frame before, as Bevy's); the actions of both frames in order, or the root's failure.
    [[nodiscard]] Ui::UiResult<std::vector<Ui::UiAction>> Click(const float x, const float y,
                                                                const Ui::UiBindingTable& bindings) {
        Press(x, y);
        auto pressed = Update({}, bindings);
        if (!pressed) return pressed;
        Release(x, y);
        auto released = Update({}, bindings);
        if (!released) return released;
        std::vector<Ui::UiAction> both = std::move(pressed).value();
        for (Ui::UiAction& action : released.value()) both.push_back(std::move(action));
        return both;
    }
    // The mouse leaves the window in the next frame.
    void Leave() { Queue(Picking::PointerInput::Action::Leave, last_.x, last_.y); }
    // The mouse's drags cancelled in the next frame where it is (picking's default mapping does this on Escape).
    void CancelDrag() { Queue(Picking::PointerInput::Action::CancelDrag, last_.x, last_.y); }

    // The id of the focused element, of the slider the mouse holds (picking hovers it alone while it holds it), of the
    // text field being edited; empty: none.
    [[nodiscard]] std::string Focused() { return IdOf(State().focused); }
    [[nodiscard]] bool FocusVisible() { return State().focusVisible; }
    // The elements picking's hover holds for the mouse after the last frame, the one on top first.
    [[nodiscard]] std::vector<std::string> Hovered() {
        const auto* picking = World().Resource<Picking::PickingState>();
        REQUIRE(picking != nullptr);
        std::vector<std::string> ids;
        for (const Picking::Hover& hover : picking->Hovered(kMouse)) {
            if (const Ui::UiNode* node = World().Get<Ui::UiNode>(hover.entity)) ids.push_back(node->element->id);
        }
        return ids;
    }
    // The slider the mouse holds: pressed, and the one element it hovers (whether picking captured it is told by the
    // hover staying on it off its box).
    [[nodiscard]] std::string HeldSlider() {
        const auto* picking = World().Resource<Picking::PickingState>();
        REQUIRE(picking != nullptr);
        const auto hovered = picking->Hovered(kMouse);
        if (hovered.size() != 1 || !picking->IsPressed(hovered.front().entity)) return {};
        const Ui::UiNode* node = World().Get<Ui::UiNode>(hovered.front().entity);
        if (node == nullptr || node->element->type != Ui::UiElementType::HorizontalSlider) return {};
        return node->element->id;
    }
    [[nodiscard]] std::string Editing() {
        const std::optional<Kernel::EntityId> focused = State().focused;
        return focused && World().Get<Ui::UiEditing>(*focused) != nullptr ? IdOf(focused) : std::string();
    }

    // One frame with bindings; the layout of the root's element entities, in draw order, or the root's failure.
    [[nodiscard]] Ui::UiResult<Ui::UiLayout> EvaluateLayout(const Ui::UiBindingTable& bindings) {
        Run(bindings);
        return Laid();
    }

    // One frame in which a System of the test writes bindings in Update and asks for the layout right after (the
    // same-frame query, Ui::LayoutUiNodes); its answer. The frame then runs on (Laid() reads what it laid out).
    [[nodiscard]] Ui::UiResult<Ui::UiLayout> LayoutNow(const Ui::UiBindingTable& bindings) {
        World().ResourceMut<LayoutAsk>()->bindings = bindings;
        auto ran = product_->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
        LayoutAsk& ask = *World().ResourceMut<LayoutAsk>();
        REQUIRE(ask.answer.has_value());
        Ui::UiResult<Ui::UiLayout> answer = std::move(*ask.answer);
        ask.answer.reset();
        return answer;
    }

    // The layout the last frame left in the element entities' UiComputedNode, in draw order, or the root's failure.
    [[nodiscard]] Ui::UiResult<Ui::UiLayout> Laid() {
        const Ui::UiRootState& state = State();
        if (state.failure) return Engine::Base::Err(*state.failure);
        Ui::UiLayout layout;
        Kernel::World& world = World();
        for (const Kernel::EntityId id : world.Entities()) {
            const Ui::UiNode* node = world.Get<Ui::UiNode>(id);
            const Ui::UiComputedNode* computed = world.Get<Ui::UiComputedNode>(id);
            if (node == nullptr || computed == nullptr || node->root != kRoot || !computed->shown) continue;
            const Ui::UiElementType type = node->element->type;
            layout.elements.push_back({node->element->id, type, computed->boundsPixels, computed->clipPixels,
                                       computed->drawOrder,
                                       Ui::IsInteractive(type), node->listItem, id, computed->radiusPixels});
        }
        std::sort(layout.elements.begin(), layout.elements.end(),
                  [](const Ui::UiEvaluatedElement& a, const Ui::UiEvaluatedElement& b) { return a.drawOrder < b.drawOrder; });
        layout.skipped = state.skipped;
        return layout;
    }

    // The root's entity (the actions' UiAction::root).
    static constexpr Kernel::EntityId kRoot = 2;

    static constexpr Picking::PointerId kMouse{Picking::PointerId::Kind::Mouse, 0};

    // What Systems of the test run in every Update, and within UiSet: between world_ui's second sync and its layout,
    // between its layout and its drawing.
    using Hook = std::function<void(Kernel::ExclusiveWorld<>&)>;
    struct Hooks final {
        static constexpr bool kInSummary = false;
        Hook update;
        Hook beforeLayout;
        Hook beforeCompose;
    };

private:
    struct SyncLabel final { static constexpr std::string_view kName = "SyncUiNodesForLayout"; };
    struct LayoutLabel final { static constexpr std::string_view kName = "LayoutUi"; };
    struct ComposeLabel final { static constexpr std::string_view kName = "ComposeUi"; };
    template <Hook Hooks::*kHook>
    static Kernel::SystemResult RunHook(Kernel::ExclusiveWorld<> world) {
        auto hook = world.Read<Hooks>([](const Hooks& hooks) { return hooks.*kHook; });
        if (hook && *hook.value()) (*hook.value())(world);
        return {};
    }

    static constexpr Kernel::EntityId kCamera = 1;

    // The mouse's input the test queued for the next frame (an author's writer in picking's PickingInputSet).
    struct PointerQueue final {
        static constexpr bool kInSummary = false;
        std::vector<Picking::PointerInput> inputs;
    };

    static Kernel::SystemResult WritePointers(Kernel::ResMut<PointerQueue> queue,
                                              Kernel::MessageWriter<Picking::PointerInput> out) {
        for (Picking::PointerInput& input : queue->inputs) out.Send(std::move(input));
        queue->inputs.clear();
        return {};
    }

    void Queue(const Picking::PointerInput::Action action, const float x, const float y) {
        Picking::PointerInput input;
        input.pointer = kMouse;
        input.location = Picking::PointerLocation{Engine::Camera::CameraTarget{0}, Engine::Math::Vec2{x, y}};
        input.action = action;
        input.time = Engine::Time::TimePoint{} + std::chrono::milliseconds(++time_);
        // A Move says how far it went (picking drags on a Move further than its threshold).
        if (action == Picking::PointerInput::Action::Move) input.delta = Engine::Math::Vec2{x - last_.x, y - last_.y};
        last_ = Engine::Math::Vec2{x, y};
        World().ResourceMut<PointerQueue>()->inputs.push_back(input);
    }

    [[nodiscard]] std::string IdOf(const std::optional<Kernel::EntityId> node) {
        if (!node) return {};
        const Ui::UiNode* element = World().Get<Ui::UiNode>(*node);
        REQUIRE(element != nullptr);
        return element->element->id;
    }

    // The actions of the frame (the test's System reads them in Update).
    struct ActionLog final {
        static constexpr bool kInSummary = false;
        std::vector<Ui::UiAction> actions;
    };

    static Kernel::SystemResult LogActions(Kernel::MessageReader<Ui::UiAction> actions, Kernel::ResMut<ActionLog> log) {
        for (const Ui::UiAction* action : actions.Read()) log->actions.push_back(*action);
        return {};
    }

    // What LayoutNow asks of the test's System, and its answer.
    struct ShowAsk final {
        static constexpr bool kInSummary = false;
        std::shared_ptr<const Ui::UiDocument> document;
        std::optional<Ui::UiBindingTable> bindings;
    };

    // A System of the test in Update: the document and the bindings asked for (ShowInUpdate).
    static Kernel::SystemResult ShowAsked(Kernel::ResMut<ShowAsk> ask, Kernel::Query<Kernel::Write<Ui::UiRoot>> roots,
                                          Kernel::Query<Kernel::Write<Ui::UiBindings>> bindings) {
        if (ask->document == nullptr) return {};
        roots.GetMut<Ui::UiRoot>(kRoot).Get().document = std::move(ask->document);
        Ui::UiBindings values;
        for (const auto& [id, value] : *ask->bindings) values.Set(id, value);
        bindings.GetMut<Ui::UiBindings>(kRoot).Get() = std::move(values);
        ask->document = nullptr;
        ask->bindings.reset();
        return {};
    }

    struct LayoutAsk final {
        static constexpr bool kInSummary = false;
        std::optional<Ui::UiBindingTable> bindings;
        std::optional<Ui::UiResult<Ui::UiLayout>> answer;
    };

    // A System of the test in Update (where a game writes bindings): the bindings asked for, then the layout now.
    static Kernel::SystemResult AskLayout(Kernel::ResMut<LayoutAsk> ask, Kernel::Query<Kernel::Write<Ui::UiBindings>> roots,
                                          Kernel::Query<Kernel::Read<Ui::UiRootState>> states,
                                          Kernel::Query<Kernel::Read<Kernel::Children>> children,
                                          Kernel::Query<Kernel::Read<Ui::UiNode>> nodes,
                                          Kernel::Query<Kernel::Read<Ui::UiListRow>> rows,
                                          Kernel::Query<Kernel::Read<Ui::UiListItems>> listItems,
                                          Kernel::ResMut<Ui::UiText> text) {
        if (!ask.Read().bindings) return {};
        const Ui::UiBindingTable bindings = *ask.Read().bindings;
        Ui::UiBindings values;
        for (const auto& [id, value] : bindings) values.Set(id, value);
        roots.GetMut<Ui::UiBindings>(kRoot).Get() = std::move(values);
        const Ui::UiRootState& state = *states.Get<Ui::UiRootState>(kRoot);
        ask->answer = Ui::LayoutUiNodes(Ui::UiNodeQueries{children, nodes, rows, listItems}, kRoot,
                                        *state.spawnedDocument, bindings, state.viewport, text.Get());
        ask->bindings.reset();
        return {};
    }

    void Run(const Ui::UiBindingTable& bindings, const Ui::UiInput& input = {}) {
        Ui::UiBindings values;
        for (const auto& [id, value] : bindings) values.Set(id, value);
        World().Insert(kRoot, std::move(values));
        *World().ResourceMut<Ui::UiInput>() = input;
        World().ResourceMut<ActionLog>()->actions.clear();
        auto ran = product_->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }

    static void Camera(Kernel::World& world) {
        namespace C = Engine::Camera;
        namespace T = Engine::Transform;
        world.Insert(kCamera, C::Camera{});
        world.Insert(kCamera, C::Camera2d{});
        world.Insert(kCamera, C::CameraTarget{});
        world.Insert(kCamera, C::Projection{C::OrthographicProjection::Default2d()});
        world.Insert(kCamera, C::ComputedCamera{});
        world.Insert(kCamera, C::CameraView{});
        T::Transform transform;
        world.Insert(kCamera, transform);
        world.Insert(kCamera, T::GlobalTransform{T::ToMatrix(transform)});
    }

    template <class M>
    static void Add(Engine::Orchestration::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
        Engine::Orchestration::RegisterRow row;
        row.name = name;
        row.kind = Engine::Orchestration::UnitKind::Module;
        row.libraryOnly = false;
        row.defaultOn = true;
        row.depends = std::move(depends);
        units.rows.push_back(std::move(row));
        units.modules.push_back({std::move(name), std::make_unique<M>()});
    }

    static std::unique_ptr<Engine::Orchestration::Product> Make(const UiWorldAppearance* appearance, const bool oneStage,
                                                                const UiWorldAppearance* pointerDefaults) {
        namespace O = Engine::Orchestration;
        O::RegisteredUnits units;
        O::RegisterRow ui;
        ui.name = "ui";
        ui.kind = O::UnitKind::Module;
        ui.libraryOnly = true;
        units.rows.push_back(std::move(ui));
        Add<Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
        Add<Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
        Add<Engine::Transform::TransformModule>(units, "transform");
        Add<Engine::Camera::CameraModule>(units, "camera", {"transform"});
        Add<Engine::Input::InputModule>(units, "input");
        Add<Engine::Window::WindowModule>(units, "window");
        Add<Engine::WorldPicking::WorldPickingModule>(units, "world_picking", {"input", "world_asset"});
        Add<Engine::WorldUi::WorldUiModule>(units, "world_ui", {"ui", "input", "window", "camera", "world_asset", "world_picking"});
        O::ProductDescription description;
        description.name = "ui_world";
        O::WorldDescription game;
        game.name = "Game";
        game.units = {"entity_ids", "world_asset", "transform", "camera", "input", "window", "world_picking", "world_ui"};
        // The test's camera and root take small ids; the element entities come from the allotter above them.
        game.options.Set(TestEntityIds());
        // The test writes the frame's UiInput.
        Engine::WorldUi::UiOptions uiOptions;
        uiOptions.defaultInputMapping = false;
        if (oneStage) uiOptions.inputStage = uiOptions.composeStage;
        if (appearance != nullptr) {
            uiOptions.appearance = appearance->asset;
            description.options.Set(appearance->content);
        }
        if (pointerDefaults != nullptr) {
            uiOptions.pointerDefaults = pointerDefaults->asset;
            description.options.Set(pointerDefaults->content);
        }
        game.options.Set(std::move(uiOptions));
        // The test writes the mouse's PointerInput.
        Engine::WorldPicking::PickingOptions pickingOptions;
        pickingOptions.defaultInputMapping = false;
        game.options.Set(std::move(pickingOptions));
        game.build = [](O::WorldSetup& setup) {
            setup.Registrar().Resource<LayoutAsk>({.name = "TestLayoutAsk"});
            setup.Registrar().Resource<ShowAsk>({.name = "TestShowAsk"});
            setup.Registrar().Resource<ActionLog>({.name = "TestActionLog"});
            setup.Registrar().Resource<PointerQueue>({.name = "TestPointerQueue"});
            setup.Registrar().Resource<Hooks>({.name = "TestHooks"});
            Kernel::SystemOptions pointers;
            pointers.name = "TestWritePointers";
            Kernel::Mount pointerMount;
            pointerMount.schedule = std::string(O::DefaultSchedules::frame);
            pointerMount.stage = std::string(O::DefaultSchedules::preUpdate);
            pointerMount.sets.push_back(Engine::WorldPicking::PickingInputSet{});
            pointers.mounts.push_back(std::move(pointerMount));
            setup.Registrar().AddSystem<&WritePointers>(std::move(pointers));
            Kernel::SystemOptions options;
            options.name = "TestAskLayout";
            Kernel::Mount mount;
            mount.schedule = std::string(O::DefaultSchedules::frame);
            mount.stage = std::string(O::DefaultSchedules::update);
            options.mounts.push_back(std::move(mount));
            setup.Registrar().AddSystem<&AskLayout>(options);
            options.name = "TestShowAsked";
            setup.Registrar().AddSystem<&ShowAsked>(options);
            options.name = "TestLogActions";
            setup.Registrar().AddSystem<&LogActions>(options);
            options.name = "TestUpdateHook";
            setup.Registrar().AddSystem<&RunHook<&Hooks::update>>(options);
            options.name = "TestBeforeLayoutHook";
            options.mounts.front().stage = std::string(O::DefaultSchedules::postUpdate);
            options.mounts.front().after = {SyncLabel{}};
            options.mounts.front().before = {LayoutLabel{}};
            setup.Registrar().AddSystem<&RunHook<&Hooks::beforeLayout>>(options);
            options.name = "TestBeforeComposeHook";
            options.mounts.front().after = {LayoutLabel{}};
            options.mounts.front().before = {ComposeLabel{}};
            setup.Registrar().AddSystem<&RunHook<&Hooks::beforeCompose>>(std::move(options));
        };
        description.worlds.push_back(std::move(game));
        auto built = O::Product::Build(std::move(description), std::move(units));
        REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
        if (appearance != nullptr || pointerDefaults != nullptr) {
            const auto* registry = std::as_const((*built)->Buffer()).Find<Engine::Asset::AssetLoaderRegistry>();
            REQUIRE(registry != nullptr);
            if (appearance != nullptr) REQUIRE(static_cast<bool>(registry->Register<Ui::UiAppearanceLoader>()));
            if (pointerDefaults != nullptr) REQUIRE(static_cast<bool>(registry->Register<Ui::UiPointerDefaultsLoader>()));
        }
        return std::move(*built);
    }

    std::unique_ptr<Engine::Orchestration::Product> product_;
    Engine::Math::Vec2 last_{};
    std::int64_t time_ = 0;
};

} // namespace GYO::Test::UiSupport
