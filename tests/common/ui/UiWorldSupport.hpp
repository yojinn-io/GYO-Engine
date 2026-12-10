#pragma once

// A gyo.ui document laid out and drawn the way a Product shows it (docs/architecture/target/v2/
// ui-node-entities-declaration.zh-Hant.md, section 8.2 (a)): a Game World with world_ui, the document's canvas on a
// root, a 2D camera on a target of the viewport's size, the bindings in the root's UiBindings. Each call runs one frame
// and reads what world_ui left: the draw list from the root's state, the layout from the element entities'
// UiComputedNode (what the layout System wrote), or from the same-frame query a System of the test asks in Update.

#include <doctest/doctest.h>

#include <algorithm>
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
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_ui/WorldUiModule.hpp"

#include "UiTestSupport.hpp"

namespace GYO::Test::UiSupport {

// Each binding at its preview value (an editor's preview: the bindings a tool fills the small World with).
inline Ui::UiBindingTable PreviewBindings(const Ui::UiDocument& document) {
    Ui::UiBindingTable bindings;
    for (const Ui::UiBindingDeclaration& declaration : document.bindings) {
        if (declaration.preview) bindings.emplace(declaration.id, *declaration.preview);
    }
    return bindings;
}

class UiWorld final {
public:
    // json's canvas in a viewport of viewport's size; text is the World's UiText (the fonts the test gives it).
    UiWorld(std::string_view json, std::string_view canvas, Ui::UiViewport viewport, Ui::UiText text)
        : UiWorld(Parse(json), canvas, viewport, std::move(text)) {}

    UiWorld(std::shared_ptr<const Ui::UiDocument> document, std::string_view canvas, Ui::UiViewport viewport,
            Ui::UiText text)
        : product_(Make()) {
        Kernel::World& world = World();
        world.SetResource(std::move(text));
        world.SetResource(LayoutAsk{});
        Resize(viewport);
        Camera(world);
        Ui::UiRoot root;
        root.document = std::move(document);
        root.canvas = std::string(canvas);
        world.Insert(kRoot, root);
        world.Insert(kRoot, Ui::UiRootState{});
        world.Insert(kRoot, Ui::UiBindings{});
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

    [[nodiscard]] Kernel::World& World() { return product_->World("Game").GetWorld(); }
    [[nodiscard]] Ui::UiText& Text() { return *World().ResourceMut<Ui::UiText>(); }
    [[nodiscard]] const Ui::UiRootState& State() {
        const Ui::UiRootState* state = World().Get<Ui::UiRootState>(kRoot);
        REQUIRE(state != nullptr);
        return *state;
    }

    // One frame with bindings; the frame drawn, or the root's failure.
    [[nodiscard]] Ui::UiResult<Ui::UiFrame> Compose(const Ui::UiBindingTable& bindings) {
        Run(bindings);
        const Ui::UiRootState& state = State();
        if (state.failure) return Engine::Base::Err(*state.failure);
        return Ui::UiFrame{state.drawList, state.editArea, state.skipped};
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
                                       type == Ui::UiElementType::Button || type == Ui::UiElementType::HorizontalSlider ||
                                           type == Ui::UiElementType::TextField,
                                       node->listItem, id});
        }
        std::sort(layout.elements.begin(), layout.elements.end(),
                  [](const Ui::UiEvaluatedElement& a, const Ui::UiEvaluatedElement& b) { return a.drawOrder < b.drawOrder; });
        layout.skipped = state.skipped;
        return layout;
    }

private:
    static constexpr Kernel::EntityId kCamera = 1;
    static constexpr Kernel::EntityId kRoot = 2;

    // What LayoutNow asks of the test's System, and its answer.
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

    void Run(const Ui::UiBindingTable& bindings) {
        Ui::UiBindings values;
        for (const auto& [id, value] : bindings) values.Set(id, value);
        World().Insert(kRoot, std::move(values));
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

    static std::unique_ptr<Engine::Orchestration::Product> Make() {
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
        Add<Engine::WorldUi::WorldUiModule>(units, "world_ui", {"ui", "input", "window", "camera", "world_asset"});
        O::ProductDescription description;
        description.name = "ui_world";
        O::WorldDescription game;
        game.name = "Game";
        game.units = {"entity_ids", "world_asset", "transform", "camera", "input", "window", "world_ui"};
        // The test's camera and root take small ids; the element entities come from the allotter above them.
        game.options.Set(Engine::EntityIds::EntityIdsOptions{1'000'000, 0xFFFF'FFFFULL});
        game.build = [](O::WorldSetup& setup) {
            setup.Registrar().Resource<LayoutAsk>({.name = "TestLayoutAsk"});
            Kernel::SystemOptions options;
            options.name = "TestAskLayout";
            Kernel::Mount mount;
            mount.schedule = "Main";
            mount.stage = std::string(O::DefaultSchedules::update);
            options.mounts.push_back(std::move(mount));
            setup.Registrar().AddSystem<&AskLayout>(std::move(options));
        };
        description.worlds.push_back(std::move(game));
        auto built = O::Product::Build(std::move(description), std::move(units));
        REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
        return std::move(*built);
    }

    std::unique_ptr<Engine::Orchestration::Product> product_;
};

} // namespace GYO::Test::UiSupport
