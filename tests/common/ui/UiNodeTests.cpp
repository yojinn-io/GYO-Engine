// The elements of a root's canvas as entities (docs/architecture/target/v2/ui-node-entities-declaration.zh-Hant.md,
// sections 3.1 to 3.5; Design Invariants UI-3, UI-8, UI-9): world_ui in a World of its own, a root put by the test as a
// host puts it, its elements read back through the World. Tags "[ui-nodes-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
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
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/window_camera/WindowCameraModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_ui/WorldUiModule.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"

namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace T = GYO::Engine::Transform;
namespace Ui = GYO::Engine::Ui;

namespace {

// An author's own components: one put on an element by hand, one put by an Add<UiNode> observer.
struct ByHand final {
    static constexpr bool kInSummary = false;
};
struct Tagged final {
    static constexpr bool kInSummary = false;
};

// The author's way to keep something on an element across reloads (declaration 3.5): put it whenever the element's
// UiNode is added.
K::SystemResult TagDrop(K::On<K::Add<Ui::UiNode>> on, K::Query<K::Read<Ui::UiNode>> nodes, K::Commands commands) {
    const Ui::UiNode* node = nodes.Get<Ui::UiNode>(*on.Target());
    if (node != nullptr && node->element->id == "drop") commands.Insert(*on.Target(), Tagged{});
    return {};
}

O::RegisterRow Row(std::string name, bool library, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = library;
    row.defaultOn = !library;
    row.depends = std::move(depends);
    return row;
}

template <class M>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    units.rows.push_back(Row(name, false, std::move(depends)));
    units.modules.push_back({std::move(name), std::make_unique<M>()});
}

std::unique_ptr<O::Product> Make() {
    O::RegisteredUnits units;
    units.rows.push_back(Row("ui", true));
    Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
    Add<T::TransformModule>(units, "transform");
    Add<C::CameraModule>(units, "camera", {"transform"});
    Add<GYO::Engine::Input::InputModule>(units, "input");
    Add<GYO::Engine::Window::WindowModule>(units, "window");
    Add<GYO::Engine::WindowCamera::WindowCameraModule>(units, "window_camera", {"window", "camera"});
    Add<GYO::Engine::WorldPicking::WorldPickingModule>(units, "world_picking", {"input", "world_asset"});
    Add<GYO::Engine::WorldUi::WorldUiModule>(units, "world_ui", {"ui", "input", "window", "camera", "world_asset", "world_picking"});
    O::ProductDescription d;
    d.name = "ui_nodes";
    O::WorldDescription game;
    game.name = "Game";
    game.units = {"entity_ids", "world_asset", "transform", "camera", "input", "window", "window_camera", "world_picking", "world_ui"};
    game.options.Set(GYO::Test::UiSupport::TestEntityIds());
    game.build = [](O::WorldSetup& s) {
        s.Registrar().Component<ByHand>({.name = "TestByHand"});
        s.Registrar().Component<Tagged>({.name = "TestTagged"});
        s.Registrar().Observer<K::Add<Ui::UiNode>, &TagDrop>({.name = "TestTagDrop"});
    };
    d.worlds.push_back(std::move(game));
    auto built = O::Product::Build(std::move(d), std::move(units));
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

K::World& GameOf(O::Product& p) { return p.World("Game").GetWorld(); }

void Frames(O::Product& p, int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

// A panel holding a title and a list (a row: a name; below the rows, a footer), then a button; a second canvas.
constexpr std::string_view kInventory = R"json({
  "schema": "gyo.ui", "version": 1,
  "design_canvas": {"size": [100, 100], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "n": "#202020FF"},
  "actions": [{"id": "drop", "payload": "none"}, {"id": "back", "payload": "none"}],
  "bindings": [{"id": "items", "type": "list<object>", "item_fields": {"name": "string"}}],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "default_focus": "drop", "focus_order": ["drop"],
    "children": [
      {"type": "panel", "id": "left", "color": {"color": "n"}, "children": [
        {"type": "text", "id": "title", "text": {"literal": "bag"}},
        {"type": "fixed_step_list", "id": "list", "binding": "items", "max_items": 4, "item_step": [0, 5],
         "template": [{"type": "text", "id": "name", "text": {"item_field": "name"}}],
         "children": [{"type": "text", "id": "footer", "text": {"literal": "end"}}]}
      ]},
      {"type": "button", "id": "drop", "text": {"literal": "drop"}, "action": "drop"}
    ]
  }, {
    "id": "other", "backdrop_color": "bg", "default_focus": "back", "focus_order": ["back"],
    "children": [{"type": "button", "id": "back", "text": {"literal": "back"}, "action": "back"}]
  }]
})json";

Ui::UiList Items(const std::vector<std::string>& names) {
    Ui::UiList list;
    for (const std::string& name : names) list.items.push_back({{{"name", name}}});
    return list;
}

// A 2D camera (entity 1) on target 0 of 100 x 100 pixels: the layout System lays the roots out on it (and resolves
// what their elements read).
void Camera(K::World& world) {
    const K::EntityId id{1};
    world.Insert(id, C::Camera{});
    world.Insert(id, C::Camera2d{});
    world.Insert(id, C::CameraTarget{});
    world.Insert(id, C::Projection{C::OrthographicProjection::Default2d()});
    world.Insert(id, C::ComputedCamera{});
    world.Insert(id, C::CameraView{});
    T::Transform transform;
    world.Insert(id, transform);
    world.Insert(id, T::GlobalTransform{T::ToMatrix(transform)});
    world.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{100, 100}, 1.0F});
}

K::EntityId Root(K::World& world, const K::EntityId id, std::shared_ptr<const Ui::UiDocument> document,
                 const std::vector<std::string>& names) {
    Camera(world);
    Ui::UiRoot root;
    root.document = std::move(document);
    root.canvas = "main";
    world.Insert(id, root);
    world.Insert(id, Ui::UiRootState{});
    world.Insert(id, Ui::UiBindings{{{"items", Items(names)}}});
    return id;
}

const Ui::UiRootState& StateOf(K::World& world, const K::EntityId id) {
    const Ui::UiRootState* state = world.Get<Ui::UiRootState>(id);
    REQUIRE(state != nullptr);
    return *state;
}

K::EntityId NodeOf(K::World& world, const K::EntityId root, const std::string_view id) {
    const std::optional<K::EntityId> node = StateOf(world, root).Node(id);
    REQUIRE_MESSAGE(node.has_value(), id);
    return *node;
}

std::vector<K::EntityId> ChildrenOf(K::World& world, const K::EntityId id) {
    const K::Children* children = world.Get<K::Children>(id);
    return children == nullptr ? std::vector<K::EntityId>{} : std::vector<K::EntityId>(children->begin(), children->end());
}

K::EntityId ParentOf(K::World& world, const K::EntityId id) {
    const K::ChildOf* parent = world.Get<K::ChildOf>(id);
    REQUIRE(parent != nullptr);
    return parent->parent;
}

// The rows of the list element: the children of its first child, the container.
std::vector<K::EntityId> RowsOf(K::World& world, const K::EntityId list) {
    const std::vector<K::EntityId> below = ChildrenOf(world, list);
    REQUIRE_FALSE(below.empty());
    REQUIRE(world.Get<Ui::UiListItems>(below.front()) != nullptr);
    return ChildrenOf(world, below.front());
}

std::string ReadText(K::World& world, const K::EntityId row) {
    const std::vector<K::EntityId> below = ChildrenOf(world, row);
    REQUIRE(below.size() == 1);
    const Ui::UiNodeReads* reads = world.Get<Ui::UiNodeReads>(below.front());
    REQUIRE(reads != nullptr);
    return reads->text;
}

} // namespace

TEST_CASE("ui_nodes: each element of the canvas is an entity under its parent, in document order") {
    auto p = Make();
    K::World& game = GameOf(*p);
    const K::EntityId root = Root(game, 2, GYO::Test::UiSupport::Parse(kInventory), {"a"});
    Frames(*p);

    const Ui::UiRootState& state = StateOf(game, root);
    std::vector<std::string> ids;
    for (const auto& entry : state.nodes) ids.push_back(entry.first);
    const std::vector<std::string> inOrder{"left", "title", "list", "footer", "drop"};
    CHECK_MESSAGE(ids == inOrder, "[ui-nodes-tree]");

    const K::EntityId left = NodeOf(game, root, "left");
    const K::EntityId list = NodeOf(game, root, "list");
    const std::vector<K::EntityId> top{left, NodeOf(game, root, "drop")};
    CHECK_MESSAGE(ChildrenOf(game, root) == top, "[ui-nodes-tree]");
    CHECK_MESSAGE(ParentOf(game, NodeOf(game, root, "title")) == left, "[ui-nodes-tree]");
    CHECK_MESSAGE(ParentOf(game, list) == left, "[ui-nodes-tree]");
    CHECK_MESSAGE(ParentOf(game, NodeOf(game, root, "footer")) == list, "[ui-nodes-tree]");
    // The rows' container comes before the list's own children (the rows are drawn under them).
    const std::vector<K::EntityId> belowList = ChildrenOf(game, list);
    REQUIRE(belowList.size() == 2);
    CHECK_MESSAGE(game.Get<Ui::UiListItems>(belowList[0]) != nullptr, "[ui-nodes-list-container-first]");
    CHECK(belowList[1] == NodeOf(game, root, "footer"));

    // A node holds its element without what is below it, and its root.
    const Ui::UiNode* node = game.Get<Ui::UiNode>(left);
    REQUIRE(node != nullptr);
    CHECK(node->root == root);
    CHECK(node->element->id == "left");
    CHECK(node->element->children.empty());
    CHECK_FALSE(node->listItem.has_value());
    const Ui::UiNode* listNode = game.Get<Ui::UiNode>(list);
    REQUIRE(listNode != nullptr);
    // A list keeps its template: what its rows are spawned from.
    CHECK(listNode->element->itemTemplate.size() == 1);
}

TEST_CASE("ui_nodes: a document that does not validate spawns no element") {
    auto p = Make();
    K::World& game = GameOf(*p);
    auto bad = std::make_shared<Ui::UiDocument>(*GYO::Test::UiSupport::Parse(kInventory));
    bad->canvases[0].children[1].id = "left";  // two elements with one id
    const K::EntityId root = Root(game, 2, bad, {"a"});
    Frames(*p);
    CHECK_MESSAGE(StateOf(game, root).nodes.empty(), "[ui-nodes-invalid]");
    CHECK_MESSAGE(ChildrenOf(game, root).empty(), "[ui-nodes-invalid]");
    CHECK(StateOf(game, root).failure.has_value());
}

TEST_CASE("ui_nodes: a list's rows follow its binding at the tail; a row stays the same entity") {
    auto p = Make();
    K::World& game = GameOf(*p);
    const K::EntityId root = Root(game, 2, GYO::Test::UiSupport::Parse(kInventory), {"a", "b", "c"});
    Frames(*p);
    const K::EntityId list = NodeOf(game, root, "list");
    const std::vector<K::EntityId> three = RowsOf(game, list);
    REQUIRE(three.size() == 3);
    CHECK(ReadText(game, three[0]) == "a");
    CHECK(ReadText(game, three[2]) == "c");
    const Ui::UiNode* name = game.Get<Ui::UiNode>(ChildrenOf(game, three[2]).front());
    REQUIRE(name != nullptr);
    CHECK(name->listItem == std::optional<std::size_t>{2});
    CHECK(game.Get<Ui::UiListRow>(three[2])->index == 2);

    // Five items, four rows at most: one row more at the tail, the first three unchanged.
    game.GetMut<Ui::UiBindings>(root)->Set("items", Items({"a", "b", "x", "d", "e"}));
    Frames(*p);
    const std::vector<K::EntityId> four = RowsOf(game, list);
    REQUIRE(four.size() == 4);
    CHECK_MESSAGE(std::vector<K::EntityId>(four.begin(), four.begin() + 3) == three, "[ui-nodes-list-tail]");
    CHECK_MESSAGE(ReadText(game, four[2]) == "x", "[ui-nodes-list-reads]");
    CHECK(ReadText(game, four[3]) == "d");

    // Two items: the rows after the second go, with their elements.
    const K::EntityId thirdName = ChildrenOf(game, four[2]).front();
    game.GetMut<Ui::UiBindings>(root)->Set("items", Items({"p", "q"}));
    Frames(*p);
    const std::vector<K::EntityId> two = RowsOf(game, list);
    const std::vector<K::EntityId> firstTwo{three[0], three[1]};
    CHECK_MESSAGE(two == firstTwo, "[ui-nodes-list-tail]");
    CHECK_FALSE(game.Alive(four[3]));
    CHECK_FALSE(game.Alive(thirdName));
    CHECK(ReadText(game, two[0]) == "p");
}

TEST_CASE("ui_nodes: another document, another canvas or no root spawns the elements again; the author's own go") {
    auto p = Make();
    K::World& game = GameOf(*p);
    const K::EntityId root = Root(game, 2, GYO::Test::UiSupport::Parse(kInventory), {"a"});
    Frames(*p);
    const K::EntityId oldDrop = NodeOf(game, root, "drop");
    const K::EntityId oldTitle = NodeOf(game, root, "title");
    CHECK(game.Get<Tagged>(oldDrop) != nullptr);
    game.Insert(oldDrop, ByHand{});

    // The document reloaded: a new document (the same text) is a new tree.
    game.GetMut<Ui::UiRoot>(root)->document = GYO::Test::UiSupport::Parse(kInventory);
    Frames(*p);
    const K::EntityId newDrop = NodeOf(game, root, "drop");
    CHECK_MESSAGE(newDrop != oldDrop, "[ui-nodes-reload]");
    CHECK_MESSAGE(!game.Alive(oldDrop), "[ui-nodes-reload]");
    CHECK_MESSAGE(!game.Alive(oldTitle), "[ui-nodes-reload]");
    CHECK_MESSAGE(game.Get<ByHand>(newDrop) == nullptr, "[ui-nodes-reload-author]");
    CHECK_MESSAGE(game.Get<Tagged>(newDrop) != nullptr, "[ui-nodes-reload-author]");
    CHECK(StateOf(game, root).nodes.size() == 5);

    // The same document again: nothing is spawned again.
    Frames(*p);
    CHECK(NodeOf(game, root, "drop") == newDrop);

    // Another canvas: its elements only.
    game.GetMut<Ui::UiRoot>(root)->canvas = "other";
    Frames(*p);
    CHECK_FALSE_MESSAGE(game.Alive(newDrop), "[ui-nodes-canvas]");
    REQUIRE_MESSAGE(StateOf(game, root).nodes.size() == 1, "[ui-nodes-canvas]");
    const K::EntityId back = NodeOf(game, root, "back");
    const std::vector<K::EntityId> onlyBack{back};
    CHECK_MESSAGE(ChildrenOf(game, root) == onlyBack, "[ui-nodes-canvas]");

    // No longer a root: its elements go; the entity stays.
    const Ui::UiRoot was = *game.Get<Ui::UiRoot>(root);
    game.Remove<Ui::UiRoot>(root);
    Frames(*p);
    CHECK_MESSAGE(!game.Alive(back), "[ui-nodes-unrooted]");
    CHECK(game.Alive(root));
    CHECK_MESSAGE(StateOf(game, root).nodes.empty(), "[ui-nodes-unrooted]");

    // A root again, with the same document and canvas: its elements are spawned again.
    game.Insert(root, was);
    Frames(*p);
    REQUIRE_MESSAGE(StateOf(game, root).nodes.size() == 1, "[ui-nodes-rooted-again]");
    CHECK_MESSAGE(game.Alive(NodeOf(game, root, "back")), "[ui-nodes-rooted-again]");
    CHECK_MESSAGE(ChildrenOf(game, root).size() == 1, "[ui-nodes-rooted-again]");
}
