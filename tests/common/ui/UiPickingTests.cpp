// world_ui as picking's UI backend (docs/architecture/target/v2/picking-p3-declaration.zh-Hant.md, section 7): each
// pointer's hits on the element entities of the roots that take input, from the layout last drawn, and gyo.ui's
// pickable as picking's Pickable. A Game World with world_ui and world_picking; the test writes the pointers'
// PointerInput (picking's default mapping off) and reads PointerHits and PickingMessage. Tags "[ui-...]" are the
// mutants' expectations (docs/architecture/target/v2/scripts/ui_mutations.json).
#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/picking/Events.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"
#include "engine/world_ui/WorldUiModule.hpp"

#include "StoreSupport.hpp"
#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"
#include "WorldAssetSupport.hpp"

namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace P = GYO::Engine::Picking;
namespace T = GYO::Engine::Transform;
namespace Ui = GYO::Engine::Ui;
namespace WP = GYO::Engine::WorldPicking;
using GYO::Engine::Math::Vec2;

namespace {

constexpr P::PointerId kMouse{P::PointerId::Kind::Mouse, 0};
constexpr P::PointerId kOther{P::PointerId::Kind::Custom, 1};

// 200 x 100 design pixels, drawn at scale 1 in a 200 x 100 viewport unless a case says otherwise:
// - back: a panel over the whole canvas, under everything;
// - ok: a button at (10, 10), 40 x 20;
// - here, there: panels at (60, 10) and (90, 10), 20 x 20, shown by the bindings "here" and "there";
// - rows: a list at (10, 40), 60 x 60, of one cell per row (60 x 18, the rows 20 apart);
// - narrow: a list at (100, 40), 60 x 30, of cells 80 x 18 wider than it (the rows 20 apart): its first cell's right
//   end, its second cell's top and its third cell are outside it;
// - lid: a container at (170, 40), 20 x 40, "pickable": false, with a panel over all of it (cover), over a panel
//   at (170, 40), 20 x 40 (under_lid);
// - sealed: a list at (170, 85) of "pickable": false, 20 x 10, of the binding "sealed" (cells 20 x 5);
// - outside: a panel at (-50, 10), 40 x 20, left of the design canvas (wholly clipped).
constexpr std::string_view kBoard = R"json({
  "schema": "gyo.ui", "version": 5,
  "design_canvas": {"size": [200, 100], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "n": "#202020FF", "white": "#FFFFFFFF"},
  "actions": [{"id": "ok", "payload": "none"}],
  "bindings": [{"id": "here", "type": "boolean", "preview": true}, {"id": "there", "type": "boolean", "preview": false},
               {"id": "items", "type": "list<object>", "item_fields": {"n": "integer"}},
               {"id": "sealed", "type": "list<object>", "item_fields": {"n": "integer"}}],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "default_focus": "ok", "focus_order": ["ok"],
    "children": [
      {"type": "panel", "id": "back", "color": {"color": "n"}},
      {"type": "button", "id": "ok", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [10, 10], "size_delta": [40, 20]},
       "text": {"literal": "ok"}, "text_color": {"color": "white"}, "action": "ok", "background": {"normal": "n", "focused": "n", "pressed": "n"}},
      {"type": "panel", "id": "here", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [60, 10], "size_delta": [20, 20]},
       "visible": {"binding": "here"}, "color": {"color": "n"}},
      {"type": "panel", "id": "there", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [90, 10], "size_delta": [20, 20]},
       "visible": {"binding": "there"}, "color": {"color": "n"}},
      {"type": "fixed_step_list", "id": "rows", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [10, 40], "size_delta": [60, 60]},
       "binding": "items", "max_items": 3, "item_step": [0, 20],
       "template": [{"type": "panel", "id": "cell", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [60, 18]},
                     "color": {"color": "n"}}]},
      {"type": "fixed_step_list", "id": "narrow", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [100, 40], "size_delta": [60, 30]},
       "binding": "items", "max_items": 3, "item_step": [0, 20],
       "template": [{"type": "panel", "id": "wide", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [80, 18]},
                     "color": {"color": "n"}}]},
      {"type": "panel", "id": "under_lid", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [170, 40], "size_delta": [20, 40]},
       "color": {"color": "n"}},
      {"type": "container", "id": "lid", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [170, 40], "size_delta": [20, 40]},
       "pickable": false,
       "children": [{"type": "panel", "id": "cover", "pickable": true, "color": {"color": "n"}}]},
      {"type": "panel", "id": "outside", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [-50, 10], "size_delta": [40, 20]},
       "color": {"color": "n"}},
      {"type": "container", "id": "sealed_box", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [170, 85], "size_delta": [20, 15]},
       "pickable": false,
       "children": [{"type": "fixed_step_list", "id": "sealed", "binding": "sealed", "max_items": 3, "item_step": [0, 5],
                     "template": [{"type": "panel", "id": "seal", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 5]},
                                   "color": {"color": "n"}}]}]}
    ]
  }]
})json";

// One panel at (0, 0), 100 x 50: over kBoard's ok.
constexpr std::string_view kTop = R"json({
  "schema": "gyo.ui", "version": 5,
  "design_canvas": {"size": [200, 100], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "n": "#202020FF"},
  "actions": [], "bindings": [],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "panel", "id": "top", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [100, 50]},
       "color": {"color": "n"}}
    ]
  }]
})json";

// 200 x 100 design pixels: a list at (10, 10), 100 x 60, whose rows do not step ("item_step" [0, 0]): each cell (20 x 20)
// is where its item's x and y say, so the cells make a grid.
constexpr std::string_view kGrid = R"json({
  "schema": "gyo.ui", "version": 5,
  "design_canvas": {"size": [200, 100], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "n": "#202020FF"},
  "actions": [],
  "bindings": [{"id": "places", "type": "list<object>", "item_fields": {"x": "number", "y": "number"}}],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "fixed_step_list", "id": "grid", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [10, 10], "size_delta": [100, 60]},
       "binding": "places", "max_items": 8, "item_step": [0, 0],
       "template": [{"type": "panel", "id": "place", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0],
                                                              "position": [{"item_field": "x"}, {"item_field": "y"}], "size_delta": [20, 20]},
                     "color": {"color": "n"}}]}
    ]
  }]
})json";

Ui::UiList Items(const std::size_t count) {
    Ui::UiList list;
    for (std::size_t i = 0; i < count; ++i) list.items.push_back({{{"n", static_cast<std::int64_t>(i)}}});
    return list;
}

Ui::UiBindings BoardBindings(const bool here = true, const bool there = false, const std::size_t sealed = 1) {
    Ui::UiBindings bindings;
    bindings.Set("here", here);
    bindings.Set("there", there);
    bindings.Set("items", Items(3));
    bindings.Set("sealed", Items(sealed));
    return bindings;
}

// ---- The test's Systems: the pointers' input (an author's writer in PickingInputSet) and the record of a frame.

struct PointerQueue final {
    static constexpr bool kInSummary = false;
    std::vector<P::PointerInput> inputs;
};

struct Record final {
    static constexpr bool kInSummary = false;
    std::vector<P::PointerHits> hits;
    std::vector<P::PickingEvent> events;
};

K::SystemResult WritePointers(K::ResMut<PointerQueue> queue, K::MessageWriter<P::PointerInput> out) {
    for (P::PointerInput& input : queue->inputs) out.Send(std::move(input));
    queue->inputs.clear();
    return {};
}

K::SystemResult RecordFrame(K::MessageReader<P::PointerHits> hits, K::MessageReader<P::PickingMessage> messages,
                            K::ResMut<Record> record) {
    for (const P::PointerHits* hit : hits.Read()) record->hits.push_back(*hit);
    for (const P::PickingMessage* message : messages.Read()) record->events.push_back(message->event);
    return {};
}

template <class E>
std::vector<E> All(const std::vector<P::PickingEvent>& events) {
    std::vector<E> out;
    for (const P::PickingEvent& event : events) {
        if (const E* found = std::get_if<E>(&event)) out.push_back(*found);
    }
    return out;
}

template <class M>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = name;
    row.kind = O::UnitKind::Module;
    row.libraryOnly = false;
    row.defaultOn = true;
    row.depends = std::move(depends);
    units.rows.push_back(std::move(row));
    units.modules.push_back({std::move(name), std::make_unique<M>()});
}

K::SystemOptions Mounted(std::string name, std::string stage, std::vector<K::SetTarget> sets = {}) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::move(stage);
    mount.sets = std::move(sets);
    options.mounts.push_back(std::move(mount));
    return options;
}

// A Game World with world_ui and world_picking (UiOptions and PickingOptions at their defaults but the input
// mappings, which the test writes); the cameras and roots are the case's.
class PickWorld final {
public:
    // composeStage: picking in world_ui's compose stage (Main / PostUpdate) instead of its input stage.
    explicit PickWorld(const GYO::Test::UiSupport::UiWorldAppearance* appearance = nullptr, const bool composeStage = false)
        : product_(Make(appearance, composeStage)) {
        World().SetResource(GYO::Test::UiSupport::TextWithFont());
        World().SetResource(PointerQueue{});
        World().SetResource(Record{});
    }

    [[nodiscard]] K::World& World() { return product_->World("Game").GetWorld(); }

    // A 2D camera of order on target, drawing in viewport (none: the whole target).
    void AddCamera(const K::EntityId id, const std::int32_t order = 0, const std::uint32_t target = 0,
                   const std::optional<C::Viewport> viewport = std::nullopt) {
        C::Camera camera;
        camera.order = order;
        camera.viewport = viewport;
        World().Insert(id, camera);
        World().Insert(id, C::Camera2d{});
        World().Insert(id, C::CameraTarget{target});
        World().Insert(id, C::Projection{C::OrthographicProjection::Default2d()});
        World().Insert(id, C::ComputedCamera{});
        World().Insert(id, C::CameraView{});
        T::Transform transform;
        World().Insert(id, transform);
        World().Insert(id, T::GlobalTransform{T::ToMatrix(transform)});
    }

    void Target(const std::uint32_t target, const int width, const int height, const float scale = 1.0F) {
        World().ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{target}, C::TargetSize{{width, height}, scale});
    }

    // A root showing json's canvas "main" on camera (none: the default UI camera).
    void AddRoot(const K::EntityId id, std::string_view json, Ui::UiBindings bindings,
                 const std::optional<K::EntityId> camera = std::nullopt, const std::int32_t order = 0,
                 const bool acceptsInput = true) {
        Ui::UiRoot root;
        root.document = GYO::Test::UiSupport::Parse(json);
        root.canvas = "main";
        root.camera = camera;
        root.order = order;
        root.acceptsInput = acceptsInput;
        World().Insert(id, std::move(root));
        World().Insert(id, Ui::UiRootState{});
        World().Insert(id, std::move(bindings));
    }

    Ui::UiRoot& RootOf(const K::EntityId id) {
        Ui::UiRoot* root = World().GetMut<Ui::UiRoot>(id);
        REQUIRE(root != nullptr);
        return *root;
    }

    // pointer moves to position (logical pixels) on target in the next frame.
    void Move(const P::PointerId pointer, const float x, const float y, const std::uint32_t target = 0) {
        Queue(pointer, P::PointerInput::Action::Move, x, y, target);
    }
    void Press(const P::PointerId pointer, const float x, const float y) { Queue(pointer, P::PointerInput::Action::Press, x, y, 0); }
    void Release(const P::PointerId pointer, const float x, const float y) {
        Queue(pointer, P::PointerInput::Action::Release, x, y, 0);
    }

    // One frame; the record holds its PointerHits and events.
    Record& Frame() {
        Record& record = *World().ResourceMut<Record>();
        record = {};
        auto ran = product_->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
        return *World().ResourceMut<Record>();
    }

    // The element entity id of root's element (not in a list's rows).
    K::EntityId Node(const K::EntityId root, const std::string_view id) {
        const Ui::UiRootState* state = World().Get<Ui::UiRootState>(root);
        REQUIRE(state != nullptr);
        const std::optional<K::EntityId> node = state->Node(id);
        REQUIRE_MESSAGE(node.has_value(), id);
        return *node;
    }

    // The element entity of id in row index of root's list (the template's element of that row).
    K::EntityId RowNode(const K::EntityId root, const std::string_view id, const std::size_t index) {
        std::optional<K::EntityId> found;
        for (const K::EntityId e : World().Entities()) {
            const Ui::UiNode* node = World().Get<Ui::UiNode>(e);
            if (node != nullptr && node->root == root && node->element->id == id && node->listItem == index) found = e;
        }
        REQUIRE_MESSAGE(found.has_value(), id << " row " << index);
        return *found;
    }

    // The row entity (UiListRow) of index above element.
    std::optional<K::EntityId> RowOf(const std::vector<K::EntityId>& path, const std::size_t index) {
        for (const K::EntityId e : path) {
            const Ui::UiListRow* row = World().Get<Ui::UiListRow>(e);
            if (row != nullptr && row->index == index) return e;
        }
        return std::nullopt;
    }

private:
    void Queue(const P::PointerId pointer, const P::PointerInput::Action action, const float x, const float y,
               const std::uint32_t target) {
        P::PointerInput input;
        input.pointer = pointer;
        input.location = P::PointerLocation{C::CameraTarget{target}, Vec2{x, y}};
        input.action = action;
        input.time = GYO::Engine::Time::TimePoint{} + std::chrono::milliseconds(++time_);
        // A Move says how far it went (picking drags on a Move by more than its threshold).
        const auto last = last_.find(pointer);
        if (action == P::PointerInput::Action::Move) {
            input.delta = last != last_.end() ? Vec2{x - last->second.x, y - last->second.y} : Vec2{x, y};
        }
        last_[pointer] = Vec2{x, y};
        World().ResourceMut<PointerQueue>()->inputs.push_back(input);
    }

    static std::unique_ptr<O::Product> Make(const GYO::Test::UiSupport::UiWorldAppearance* appearance,
                                            const bool composeStage) {
        O::RegisteredUnits units;
        O::RegisterRow ui;
        ui.name = "ui";
        ui.kind = O::UnitKind::Module;
        ui.libraryOnly = true;
        units.rows.push_back(std::move(ui));
        Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
        Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
        Add<T::TransformModule>(units, "transform");
        Add<C::CameraModule>(units, "camera", {"transform"});
        Add<GYO::Engine::Input::InputModule>(units, "input");
        Add<GYO::Engine::Window::WindowModule>(units, "window");
        Add<WP::WorldPickingModule>(units, "world_picking", {"input", "world_asset"});
        Add<GYO::Engine::WorldUi::WorldUiModule>(units, "world_ui",
                                                 {"ui", "input", "window", "camera", "world_asset", "world_picking"});
        O::ProductDescription description;
        description.name = "ui_picking";
        O::WorldDescription game;
        game.name = "Game";
        game.units = {"entity_ids", "world_asset", "transform", "camera", "input", "window", "world_picking", "world_ui"};
        game.options.Set(GYO::Test::UiSupport::TestEntityIds());
        GYO::Engine::WorldUi::UiOptions uiOptions;
        uiOptions.defaultInputMapping = false;
        if (appearance != nullptr) {
            uiOptions.appearance = appearance->asset;
            description.options.Set(appearance->content);
        }
        game.options.Set(std::move(uiOptions));
        WP::PickingOptions picking;
        picking.defaultInputMapping = false;
        if (composeStage) picking.stage = std::string(O::DefaultSchedules::postUpdate);
        game.options.Set(picking);
        game.build = [stage = picking.stage](O::WorldSetup& setup) {
            K::Registrar& r = setup.Registrar();
            r.Resource<PointerQueue>({.name = "TestPointerQueue"});
            r.Resource<Record>({.name = "TestRecord"});
            r.AddSystem<&WritePointers>(Mounted("TestWritePointers", stage, {WP::PickingInputSet{}}));
            r.AddSystem<&RecordFrame>(Mounted("TestRecordFrame", std::string(O::DefaultSchedules::last)));
        };
        description.worlds.push_back(std::move(game));
        auto built = O::Product::Build(std::move(description), std::move(units));
        REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
        return std::move(*built);
    }

    std::unique_ptr<O::Product> product_;
    int time_ = 0;
    std::map<P::PointerId, Vec2> last_;
};

constexpr K::EntityId kCamera = 1;
constexpr K::EntityId kRoot = 10;
constexpr K::EntityId kUpper = 11;

// A camera of order 3 on target 0 (200 x 100 at scale 1) and kBoard on kRoot (order 2), drawn once.
void Board(PickWorld& world) {
    world.Target(0, 200, 100);
    world.AddCamera(kCamera, 3);
    world.AddRoot(kRoot, kBoard, BoardBindings(), kCamera, 2);
    (void)world.Frame();
}

std::vector<K::EntityId> Entities(const P::PointerHits& hits) {
    std::vector<K::EntityId> out;
    for (const auto& [entity, hit] : hits.picks) out.push_back(entity);
    return out;
}

bool Has(const std::vector<K::EntityId>& entities, const K::EntityId entity) {
    for (const K::EntityId e : entities) {
        if (e == entity) return true;
    }
    return false;
}

// The entities the mouse's hits of the frame report (every group).
std::vector<K::EntityId> MouseHits(const Record& record) {
    std::vector<K::EntityId> out;
    for (const P::PointerHits& hits : record.hits) {
        if (hits.pointer != kMouse) continue;
        for (const K::EntityId e : Entities(hits)) out.push_back(e);
    }
    return out;
}

// The target the mouse went over in the frame; none when it went over nothing.
std::optional<K::EntityId> WentOver(const Record& record) {
    std::optional<K::EntityId> target;
    for (const P::PointerWentOver& over : All<P::PointerWentOver>(record.events)) {
        if (over.pointer == kMouse && !target) target = over.target;
    }
    return target;
}

} // namespace

TEST_CASE("ui_picking: ToViewportPixels takes a pointer's logical pixels to its root's viewport's physical pixels") {
    Ui::UiRootState state;
    state.scaleFactor = 2.0F;
    state.viewportPosition = {100.0F, 50.0F};
    const Vec2 in = Ui::ToViewportPixels(state, {60.0F, 40.0F});
    CHECK_MESSAGE(in.x == 20.0F, "[ui-viewport-pixels]");
    CHECK_MESSAGE(in.y == 30.0F, "[ui-viewport-pixels]");
    // Not kept in the viewport.
    const Vec2 out = Ui::ToViewportPixels(state, {10.0F, 10.0F});
    CHECK_MESSAGE(out.x == -80.0F, "[ui-viewport-pixels]");
    CHECK_MESSAGE(out.y == -30.0F, "[ui-viewport-pixels]");
}

TEST_CASE("ui_picking: the elements under a pointer are reported top first, in one group of the root's camera and order") {
    PickWorld world;
    Board(world);
    const K::EntityId ok = world.Node(kRoot, "ok");
    const K::EntityId back = world.Node(kRoot, "back");

    world.Move(kMouse, 30.0F, 20.0F);
    const Record& record = world.Frame();
    REQUIRE_MESSAGE(record.hits.size() == 1, "[ui-pick-hit]");
    const P::PointerHits& hits = record.hits[0];
    CHECK(hits.pointer == kMouse);
    CHECK_MESSAGE(hits.order.camera == 3, "[ui-pick-hit]");
    CHECK_MESSAGE(hits.order.layer == 1, "[ui-pick-layer-zero]");
    CHECK_MESSAGE(hits.order.within == 2, "[ui-pick-within-zero]");
    REQUIRE_MESSAGE(hits.picks.size() == 2, "[ui-pick-hit]");
    CHECK_MESSAGE(hits.picks[0].first == ok, "[ui-pick-hit]");
    CHECK_MESSAGE(hits.picks[1].first == back, "[ui-pick-hit]");
    CHECK_MESSAGE(hits.picks[0].second.depth == 0.0F, "[ui-pick-depth-reversed]");
    CHECK_MESSAGE(hits.picks[1].second.depth == 1.0F, "[ui-pick-depth-reversed]");
    CHECK_MESSAGE(hits.picks[0].second.camera == kCamera, "[ui-pick-hit]");
    REQUIRE(hits.picks[0].second.position.has_value());
    CHECK_MESSAGE(hits.picks[0].second.position->x == 0.0F, "[ui-pick-hit]");
    CHECK_MESSAGE(hits.picks[0].second.position->y == 0.0F, "[ui-pick-hit]");
    // The button blocks what is under it: the mouse is over it alone.
    CHECK_MESSAGE(WentOver(record) == ok, "[ui-pick-hit]");

    // Its top-left corner.
    world.Move(kMouse, 10.0F, 10.0F);
    const Record& corner = world.Frame();
    REQUIRE(corner.hits.size() == 1);
    REQUIRE(!corner.hits[0].picks.empty());
    REQUIRE(corner.hits[0].picks[0].first == ok);
    CHECK_MESSAGE(corner.hits[0].picks[0].second.position->x == -0.5F, "[ui-pick-hit]");
    CHECK_MESSAGE(corner.hits[0].picks[0].second.position->y == -0.5F, "[ui-pick-hit]");
}

TEST_CASE("ui_picking: a pointer's logical pixels are taken to the viewport's physical pixels; outside it nothing is hit") {
    PickWorld world;
    // A target of 600 x 300 physical pixels at scale 2; the camera draws in (200, 100), 400 x 200: the design canvas
    // at scale 2, ok at (220, 120) to (300, 160) on the target, (110, 60) to (150, 80) in logical pixels.
    world.Target(0, 600, 300, 2.0F);
    world.AddCamera(kCamera, 0, 0, C::Viewport{{200, 100}, {400, 200}});
    world.AddRoot(kRoot, kBoard, BoardBindings(), kCamera);
    (void)world.Frame();
    const K::EntityId ok = world.Node(kRoot, "ok");

    world.Move(kMouse, 130.0F, 70.0F);
    const Record& record = world.Frame();
    REQUIRE_MESSAGE(record.hits.size() == 1, "[ui-pick-scale]");
    REQUIRE_MESSAGE(!record.hits[0].picks.empty(), "[ui-pick-scale]");
    CHECK_MESSAGE(record.hits[0].picks[0].first == ok, "[ui-pick-scale]");
    CHECK_MESSAGE(record.hits[0].picks[0].second.position->x == 0.0F, "[ui-pick-scale]");
    CHECK_MESSAGE(record.hits[0].picks[0].second.position->y == 0.0F, "[ui-pick-scale]");

    // On the target, left of and above the camera's viewport: nothing of the root.
    world.Move(kMouse, 60.0F, 30.0F);
    CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-pick-viewport]");
    // In the bounds of outside (design (-50, 10) to (-10, 30): (70, 60) to (90, 70) in logical pixels), left of the
    // viewport: its clip is in the design canvas, so not it.
    world.Move(kMouse, 80.0F, 70.0F);
    CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-pick-viewport]");
}

TEST_CASE("ui_picking: an expanded canvas is hit up to its viewport's edges, where fit leaves bars, and not outside it") {
    std::string board = GYO::Test::UiSupport::Replace(std::string(kBoard), "\"version\": 5", "\"version\": 7");
    board = GYO::Test::UiSupport::Replace(std::move(board), R"("scale_mode": "fit")", R"("scale_mode": "expand")");
    PickWorld world;
    // A target of 600 x 400 physical pixels at scale 2; the camera draws in (200, 100), 400 x 300: the canvas at scale 2
    // is 200 x 150, ok at (110, 60) to (150, 80) in logical pixels. Fitted, the viewport's first and last 50 physical
    // pixels would be bars.
    world.Target(0, 600, 400, 2.0F);
    world.AddCamera(kCamera, 0, 0, C::Viewport{{200, 100}, {400, 300}});
    world.AddRoot(kRoot, board, BoardBindings(), kCamera);
    (void)world.Frame();

    world.Move(kMouse, 130.0F, 70.0F);
    CHECK_MESSAGE(WentOver(world.Frame()) == world.Node(kRoot, "ok"), "[ui-expand-pick] a button in the top bar");
    world.Move(kMouse, 200.0F, 199.0F);
    CHECK_MESSAGE(WentOver(world.Frame()) == world.Node(kRoot, "back"), "[ui-expand-pick] the last row of logical pixels");

    world.Move(kMouse, 130.0F, 49.0F);
    CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-expand-pick] above the viewport");
    // In the bounds of outside, left of the viewport.
    world.Move(kMouse, 80.0F, 70.0F);
    CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-expand-pick] left of the viewport");
}

TEST_CASE("ui_picking: a pointer on another render target hits nothing of the roots on target 0") {
    PickWorld world;
    Board(world);
    world.Move(kMouse, 30.0F, 20.0F, 7);
    CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-pick-target]");
    // Back on target 0.
    world.Move(kMouse, 30.0F, 20.0F, 0);
    CHECK(world.Frame().hits.size() == 1);
}

TEST_CASE("ui_picking: an element is hit inside its clip only") {
    PickWorld world;
    Board(world);
    const K::EntityId first = world.RowNode(kRoot, "wide", 0);
    const K::EntityId second = world.RowNode(kRoot, "wide", 1);
    const K::EntityId third = world.RowNode(kRoot, "wide", 2);

    // In the first cell and the list.
    world.Move(kMouse, 150.0F, 45.0F);
    CHECK(Has(MouseHits(world.Frame()), first));
    // In the first cell, right of the list.
    world.Move(kMouse, 170.0F, 45.0F);
    CHECK_MESSAGE(!Has(MouseHits(world.Frame()), first), "[ui-pick-clip]");
    // In the second cell (60 to 78), below the list (40 to 70).
    world.Move(kMouse, 120.0F, 75.0F);
    CHECK_MESSAGE(!Has(MouseHits(world.Frame()), second), "[ui-pick-clip]");
    // In the third cell (80 to 98), wholly out of the list.
    world.Move(kMouse, 120.0F, 85.0F);
    CHECK_MESSAGE(!Has(MouseHits(world.Frame()), third), "[ui-pick-clip]");
}

TEST_CASE("ui_picking: what was not drawn is not hit") {
    SUBCASE("an element not visible") {
        PickWorld world;
        Board(world);
        const K::EntityId there = world.Node(kRoot, "there");
        world.Move(kMouse, 100.0F, 20.0F);
        const std::vector<K::EntityId> hit = MouseHits(world.Frame());
        CHECK_MESSAGE(!Has(hit, there), "[ui-pick-shown]");
        CHECK(Has(hit, world.Node(kRoot, "back")));
    }
    SUBCASE("a root laid out but not drawn") {
        // What a failure after the layout leaves (a font not added): the elements in stack, the root not shown.
        PickWorld world;
        Board(world);
        world.Move(kMouse, 30.0F, 20.0F);
        REQUIRE(world.Frame().hits.size() == 1);
        Ui::UiRootState* state = world.World().GetMut<Ui::UiRootState>(kRoot);
        REQUIRE(state != nullptr);
        REQUIRE(!state->stack.empty());
        state->shown = false;
        CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-pick-shown]");
    }
    SUBCASE("a root whose camera is not a camera") {
        PickWorld world;
        world.Target(0, 200, 100);
        world.AddRoot(kRoot, kBoard, BoardBindings(), K::EntityId{5});
        (void)world.Frame();
        world.Move(kMouse, 30.0F, 20.0F);
        CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-pick-shown]");
    }
    SUBCASE("a root whose camera was despawned") {
        PickWorld world;
        Board(world);
        world.Move(kMouse, 30.0F, 20.0F);
        REQUIRE(world.Frame().hits.size() == 1);
        // The root's state still names the camera when the backend runs (UpdateUi has not run yet this frame).
        REQUIRE(world.World().Despawn(kCamera));
        CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-pick-dead-camera]");
    }
    SUBCASE("the author's appearance not read yet") {
        WorldAssetTest::Content content("ui-picking-appearance");
        content.Write();
        AssetTest::ControlledExecutor executor(AssetTest::ControlledExecutor::Mode::Hold);
        GYO::Test::UiSupport::UiWorldAppearance appearance;
        appearance.asset = "game.ui.appearance";
        appearance.content.contentRoot = content.Root();
        appearance.content.executor = &executor;
        PickWorld world(&appearance);
        Board(world);
        world.Move(kMouse, 30.0F, 20.0F);
        CHECK_MESSAGE(world.Frame().hits.empty(), "[ui-pick-shown]");
    }
}

TEST_CASE("ui_picking: a root that does not take input is not hit and does not block the roots under it") {
    PickWorld world;
    Board(world);
    world.AddRoot(kUpper, kTop, Ui::UiBindings{}, kCamera, 5, false);
    (void)world.Frame();
    const K::EntityId ok = world.Node(kRoot, "ok");

    world.Move(kMouse, 30.0F, 20.0F);
    const Record& record = world.Frame();
    REQUIRE_MESSAGE(record.hits.size() == 1, "[ui-pick-accepts-input]");
    CHECK_MESSAGE(record.hits[0].order.within == 2, "[ui-pick-accepts-input]");
    CHECK_MESSAGE(WentOver(record) == ok, "[ui-pick-accepts-input]");
}

TEST_CASE("ui_picking: roots on one camera are one group per order; of one order, the later drawn is on top") {
    PickWorld world;
    Board(world);
    world.AddRoot(kUpper, kTop, Ui::UiBindings{}, kCamera, 5);
    (void)world.Frame();
    const K::EntityId top = world.Node(kUpper, "top");
    const K::EntityId ok = world.Node(kRoot, "ok");

    world.Move(kMouse, 30.0F, 20.0F);
    const Record& two = world.Frame();
    REQUIRE_MESSAGE(two.hits.size() == 2, "[ui-pick-roots]");
    for (const P::PointerHits& hits : two.hits) {
        CHECK(hits.order.camera == 3);
        if (hits.order.within == 5) {
            CHECK_MESSAGE(Entities(hits) == std::vector<K::EntityId>{top}, "[ui-pick-within-zero]");
        } else {
            CHECK_MESSAGE(hits.order.within == 2, "[ui-pick-within-zero]");
            CHECK(Has(Entities(hits), ok));
        }
    }
    CHECK_MESSAGE(WentOver(two) == top, "[ui-pick-roots]");

    // Both of order 2: one group; kUpper (the larger entity) is drawn later, its element first.
    world.RootOf(kUpper).order = 2;
    world.Move(kMouse, 31.0F, 20.0F);
    const Record& one = world.Frame();
    REQUIRE_MESSAGE(one.hits.size() == 1, "[ui-pick-roots]");
    const std::vector<K::EntityId> picked = Entities(one.hits[0]);
    REQUIRE(picked.size() == 3);
    CHECK_MESSAGE(picked[0] == top, "[ui-pick-same-order-entity]");
    CHECK_MESSAGE(picked[1] == ok, "[ui-pick-same-order-entity]");
    CHECK(one.hits[0].picks[0].second.depth == 0.0F);
    CHECK_MESSAGE(one.hits[0].picks[1].second.depth == 1.0F, "[ui-pick-roots]");
    CHECK_MESSAGE(one.hits[0].picks[2].second.depth == 2.0F, "[ui-pick-roots]");
}

TEST_CASE("ui_picking: a list's rows are picked as their own element entities") {
    PickWorld world;
    Board(world);
    const K::EntityId cell0 = world.RowNode(kRoot, "cell", 0);
    const K::EntityId cell1 = world.RowNode(kRoot, "cell", 1);
    const K::EntityId cell2 = world.RowNode(kRoot, "cell", 2);

    // The second row's cell is at (10, 60), 60 x 18.
    world.Move(kMouse, 40.0F, 70.0F);
    const Record& over = world.Frame();
    const std::vector<P::PointerEntered> entered = All<P::PointerEntered>(over.events);
    std::optional<P::PointerEntered> onCell;
    for (const P::PointerEntered& e : entered) {
        if (e.directlyHovered) onCell = e;
    }
    REQUIRE_MESSAGE(onCell.has_value(), "[ui-pick-list-rows]");
    CHECK_MESSAGE(onCell->target == cell1, "[ui-pick-list-rows]");
    const Ui::UiNode* node = world.World().Get<Ui::UiNode>(onCell->target);
    REQUIRE(node != nullptr);
    CHECK_MESSAGE(node->listItem == std::optional<std::size_t>(1), "[ui-pick-list-rows]");
    CHECK_MESSAGE(world.RowOf(onCell->path, 1).has_value(), "[ui-pick-list-rows]");

    // Dragged from the first row's cell to the third's.
    world.Move(kMouse, 40.0F, 50.0F);
    world.Press(kMouse, 40.0F, 50.0F);
    (void)world.Frame();
    world.Move(kMouse, 40.0F, 90.0F);
    const Record& dragging = world.Frame();
    const std::vector<P::DragStarted> started = All<P::DragStarted>(dragging.events);
    REQUIRE_MESSAGE(started.size() == 1, "[ui-pick-list-rows]");
    CHECK_MESSAGE(started[0].target == cell0, "[ui-pick-list-rows]");
    world.Release(kMouse, 40.0F, 90.0F);
    const Record& released = world.Frame();
    const std::vector<P::Dropped> dropped = All<P::Dropped>(released.events);
    REQUIRE_MESSAGE(dropped.size() == 1, "[ui-pick-list-rows]");
    CHECK_MESSAGE(dropped[0].target == cell2, "[ui-pick-list-rows]");
    CHECK_MESSAGE(dropped[0].dropped == cell0, "[ui-pick-list-rows]");
}

TEST_CASE("ui_picking: rows that do not step, each cell placed by its item's fields, make a grid whose cells are picked and dragged apart") {
    PickWorld world;
    world.Target(0, 200, 100);
    world.AddCamera(kCamera, 3);
    // Two columns, 24 apart, and two rows; the last item stands off the grid.
    const std::vector<Vec2> places{{0.0F, 0.0F}, {24.0F, 0.0F}, {0.0F, 24.0F}, {24.0F, 24.0F}, {70.0F, 10.0F}};
    Ui::UiList list;
    for (const Vec2 place : places) {
        list.items.push_back({{{"x", static_cast<double>(place.x)}, {"y", static_cast<double>(place.y)}}});
    }
    Ui::UiBindings bindings;
    bindings.Set("places", std::move(list));
    world.AddRoot(kRoot, kGrid, std::move(bindings), kCamera, 2);
    (void)world.Frame();

    // Over the middle of each cell: that cell, and no other (every row covers the whole list, so only the cells count).
    for (std::size_t index = 0; index < places.size(); ++index) {
        CAPTURE(index);
        world.Move(kMouse, 10.0F + places[index].x + 10.0F, 10.0F + places[index].y + 10.0F);
        const std::vector<K::EntityId> hits = MouseHits(world.Frame());
        for (std::size_t other = 0; other < places.size(); ++other) {
            CHECK_MESSAGE(Has(hits, world.RowNode(kRoot, "place", other)) == (other == index), "[ui-pick-list-placed] " << other);
        }
    }
    // Between two cells: none of them.
    world.Move(kMouse, 32.0F, 20.0F);
    const std::vector<K::EntityId> between = MouseHits(world.Frame());
    for (std::size_t index = 0; index < places.size(); ++index) {
        CHECK_MESSAGE(!Has(between, world.RowNode(kRoot, "place", index)), "[ui-pick-list-placed] between, " << index);
    }

    // Dragged from the first cell to the one in the other row and column.
    world.Move(kMouse, 20.0F, 20.0F);
    world.Press(kMouse, 20.0F, 20.0F);
    (void)world.Frame();
    world.Move(kMouse, 44.0F, 44.0F);
    const std::vector<P::DragStarted> started = All<P::DragStarted>(world.Frame().events);
    REQUIRE_MESSAGE(started.size() == 1, "[ui-pick-list-placed]");
    CHECK_MESSAGE(started[0].target == world.RowNode(kRoot, "place", 0), "[ui-pick-list-placed]");
    world.Release(kMouse, 44.0F, 44.0F);
    const std::vector<P::Dropped> dropped = All<P::Dropped>(world.Frame().events);
    REQUIRE_MESSAGE(dropped.size() == 1, "[ui-pick-list-placed]");
    CHECK_MESSAGE(dropped[0].target == world.RowNode(kRoot, "place", 3), "[ui-pick-list-placed]");
}

TEST_CASE("ui_picking: \"pickable\": false keeps an element and what is under it out of the pointer's hover") {
    PickWorld world;
    Board(world);
    const K::EntityId lid = world.Node(kRoot, "lid");
    const K::EntityId cover = world.Node(kRoot, "cover");
    const K::EntityId underLid = world.Node(kRoot, "under_lid");

    // The container and its child (which writes true) neither hover nor block; nothing else carries Pickable.
    for (const K::EntityId e : {lid, cover, world.Node(kRoot, "sealed_box"), world.Node(kRoot, "sealed")}) {
        const P::Pickable* pickable = world.World().Get<P::Pickable>(e);
        REQUIRE_MESSAGE(pickable != nullptr, "[ui-pickable-not-inherited]");
        CHECK(!pickable->blocksLower);
        CHECK(!pickable->hoverable);
    }
    for (const K::EntityId e : world.World().Entities()) {
        const Ui::UiNode* node = world.World().Get<Ui::UiNode>(e);
        if (node == nullptr && world.World().Get<Ui::UiListItems>(e) == nullptr && world.World().Get<Ui::UiListRow>(e) == nullptr) {
            continue;
        }
        const bool sealed = node != nullptr && (node->element->id == "sealed_box" || node->element->id == "sealed" ||
                                                node->element->id == "seal");
        if (e == lid || e == cover || sealed) continue;
        CHECK_MESSAGE(world.World().Get<P::Pickable>(e) == nullptr, "[ui-pick-pickable] " << e);
    }

    // The backend reports them; the hover is the panel under them.
    world.Move(kMouse, 180.0F, 60.0F);
    const Record& record = world.Frame();
    const std::vector<K::EntityId> hit = MouseHits(record);
    CHECK_MESSAGE(Has(hit, cover), "[ui-pick-pickable]");
    CHECK_MESSAGE(Has(hit, lid), "[ui-pick-pickable]");
    CHECK_MESSAGE(WentOver(record) == underLid, "[ui-pick-pickable]");

    // The sealed list's rows grown from one to three: their elements are out too; the container and the rows not
    // tagged.
    Ui::UiBindings grown = BoardBindings(true, false, 3);
    world.World().Insert(kRoot, std::move(grown));
    (void)world.Frame();
    for (std::size_t index = 0; index < 3; ++index) {
        const K::EntityId seal = world.RowNode(kRoot, "seal", index);
        const P::Pickable* pickable = world.World().Get<P::Pickable>(seal);
        // The first row was spawned with the list; the others grew from its container.
        const std::string tag = index == 0 ? "[ui-pickable-not-inherited]" : "[ui-pickable-not-on-grown-rows]";
        REQUIRE_MESSAGE(pickable != nullptr, tag);
        CHECK(!pickable->hoverable);
        CHECK(!pickable->blocksLower);
    }
    for (const K::EntityId e : world.World().Entities()) {
        if (world.World().Get<Ui::UiListItems>(e) != nullptr || world.World().Get<Ui::UiListRow>(e) != nullptr) {
            CHECK_MESSAGE(world.World().Get<P::Pickable>(e) == nullptr, "[ui-pick-pickable] container or row " << e);
        }
    }
}

TEST_CASE("ui_picking: the hits are those of the layout last drawn") {
    PickWorld world;
    Board(world);
    const K::EntityId here = world.Node(kRoot, "here");
    const K::EntityId there = world.Node(kRoot, "there");
    world.Move(kMouse, 100.0F, 20.0F);  // on there (not drawn)
    world.Move(kOther, 70.0F, 20.0F);   // on here (drawn)
    (void)world.Frame();

    // Before the next frame (before its backend), here is hidden and there shown.
    world.World().Insert(kRoot, BoardBindings(false, true));
    const Record& now = world.Frame();
    std::vector<K::EntityId> other;
    for (const P::PointerHits& hits : now.hits) {
        if (hits.pointer == kOther) other = Entities(hits);
    }
    CHECK_MESSAGE(Has(other, here), "[ui-pick-last-frame]");
    CHECK_MESSAGE(!Has(MouseHits(now), there), "[ui-pick-last-frame]");

    // The frame after: what that frame drew.
    const Record& next = world.Frame();
    other.clear();
    for (const P::PointerHits& hits : next.hits) {
        if (hits.pointer == kOther) other = Entities(hits);
    }
    CHECK_MESSAGE(!Has(other, here), "[ui-pick-last-frame]");
    CHECK_MESSAGE(Has(MouseHits(next), there), "[ui-pick-last-frame]");
}

TEST_CASE("ui_picking: the frame a root's elements are spawned again, no hit names one despawned") {
    PickWorld world;
    Board(world);
    const K::EntityId old = world.Node(kRoot, "ok");
    world.Move(kMouse, 30.0F, 20.0F);
    REQUIRE(WentOver(world.Frame()) == old);

    // A new document (the same text): its elements are spawned again in this frame, before the backend.
    world.RootOf(kRoot).document = GYO::Test::UiSupport::Parse(kBoard);
    const Record& respawned = world.Frame();
    for (const K::EntityId e : MouseHits(respawned)) {
        CHECK_MESSAGE(world.World().Get<Ui::UiNode>(e) != nullptr, "[ui-pick-respawn] " << e);
    }
    // What the mouse was on is left (picking does not ask whether it still exists); every new event's target is there.
    bool left = false;
    for (const P::PointerWentOut& out : All<P::PointerWentOut>(respawned.events)) left = left || out.target == old;
    CHECK_MESSAGE(left, "[ui-pick-respawn]");
    for (const P::PointerWentOver& over : All<P::PointerWentOver>(respawned.events)) {
        CHECK_MESSAGE(world.World().Get<Ui::UiNode>(over.target) != nullptr, "[ui-pick-respawn]");
    }
    for (const P::PointerEntered& entered : All<P::PointerEntered>(respawned.events)) {
        CHECK_MESSAGE(world.World().Get<Ui::UiNode>(entered.target) != nullptr, "[ui-pick-respawn]");
    }

    // The frame after: the new button.
    const Record& after = world.Frame();
    const K::EntityId now = world.Node(kRoot, "ok");
    CHECK(now != old);
    CHECK_MESSAGE(WentOver(after) == now, "[ui-pick-respawn]");
}

TEST_CASE("ui_picking: the camera of the hits is the one the layout was drawn on") {
    PickWorld world;
    Board(world);
    world.AddCamera(K::EntityId{3}, 7);
    (void)world.Frame();
    world.Move(kMouse, 30.0F, 20.0F);
    REQUIRE(world.Frame().hits.size() == 1);

    // Before the next frame the root moves to the other camera: UpdateUi takes it this frame, the layout draws on it.
    world.RootOf(kRoot).camera = K::EntityId{3};
    const Record& now = world.Frame();
    REQUIRE_MESSAGE(now.hits.size() == 1, "[ui-pick-last-frame]");
    CHECK_MESSAGE(now.hits[0].order.camera == 3, "[ui-pick-last-frame]");
    REQUIRE(!now.hits[0].picks.empty());
    CHECK_MESSAGE(now.hits[0].picks[0].second.camera == kCamera, "[ui-pick-last-frame]");
    const Record& next = world.Frame();
    REQUIRE(next.hits.size() == 1);
    CHECK_MESSAGE(next.hits[0].order.camera == 7, "[ui-pick-last-frame]");
    CHECK_MESSAGE(next.hits[0].picks[0].second.camera == K::EntityId{3}, "[ui-pick-last-frame]");
}

TEST_CASE("ui_picking: with picking in the compose stage, the hits are those of the layout drawn in the frame") {
    PickWorld world(nullptr, true);
    Board(world);
    const K::EntityId there = world.Node(kRoot, "there");
    world.Move(kMouse, 100.0F, 20.0F);  // on there (not drawn)
    CHECK(!Has(MouseHits(world.Frame()), there));

    // there shown before the frame: drawn in it, and hit after it is drawn.
    world.World().Insert(kRoot, BoardBindings(false, true));
    CHECK_MESSAGE(Has(MouseHits(world.Frame()), there), "[ui-pick-compose-stage]");
}
