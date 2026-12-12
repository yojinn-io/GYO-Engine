// The pointer of a gyo.ui document goes through picking (docs/architecture/target/v2/picking-p4-declaration.zh-Hant.md,
// section 4; Design Invariant UI-14): a button acts on its click (or on its press when it says so), a press focuses
// the element and hides the focus, a held slider follows the pointer, the hover and the press are drawn, Escape while
// dragging cancels the drag and not the canvas. A Game World with world_ui and world_picking; the test writes the
// mouse's PointerInput (picking's default mapping off) and the frame's UiInput. Tags "[ui-...]" are the mutants'
// expectations (docs/architecture/target/v2/scripts/ui_mutations.json).
#include <doctest/doctest.h>

#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/os/FileWatch.hpp"
#include "engine/ui/UiPointerDefaults.hpp"
#include "engine/world_ui/WorldUiModule.hpp"

#include "StoreSupport.hpp"
#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"
#include "WorldAssetSupport.hpp"

namespace GYO::Test::Ui {
using namespace GYO::Engine::Ui;
using UiSupport::UiWorld;
namespace {

// Pixels are design units (the viewport is the canvas's size); each canvas's focus starts at the first of its
// focus_order. main: a with every colour, b with no hovered colour,
// c acting on its press, a panel, a slider, a text field. merged: the focus follows the pointer; m2 is placed by a
// binding. zero: a slider as wide as a text read from a binding. child: a button with a panel in it. blocks: a panel
// over a button.
constexpr std::string_view kDocument = R"json({
  "schema": "gyo.ui", "version": 6,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "n": "#101010FF", "h": "#202020FF", "f": "#303030FF", "p": "#404040FF", "pad": "#505050FF"},
  "actions": [{"id": "a", "payload": "none"}, {"id": "b", "payload": "none"}, {"id": "c", "payload": "none"},
              {"id": "set_v", "payload": "number"}, {"id": "submit", "payload": "string"}, {"id": "back", "payload": "none"}],
  "bindings": [{"id": "v", "type": "number"}, {"id": "name", "type": "string"}, {"id": "m2x", "type": "number"},
               {"id": "label", "type": "string"}],
  "canvases": [
    {"id": "main", "backdrop_color": "bg", "focus_order": ["c", "a", "b", "s", "t"], "cancel_action": "back",
     "children": [
      {"type": "button", "id": "a", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 10]},
       "text": {"literal": ""}, "action": "a", "background": {"normal": "n", "hovered": "h", "focused": "f", "pressed": "p"}},
      {"type": "button", "id": "b", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [30, 0], "size_delta": [20, 10]},
       "text": {"literal": ""}, "action": "b", "background": {"normal": "n", "focused": "f", "pressed": "p"}},
      {"type": "button", "id": "c", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [60, 0], "size_delta": [20, 10]},
       "text": {"literal": ""}, "action": "c", "activate_on": "press", "background": {"normal": "n"}},
      {"type": "panel", "id": "pad", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 20], "size_delta": [20, 10]},
       "color": {"color": "pad"}},
      {"type": "horizontal_slider", "id": "s", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 35], "size_delta": [50, 10]},
       "text": {"literal": ""}, "action": "set_v", "binding": "v", "minimum": 0, "maximum": 1, "step": 0.01,
       "value_format": {"decimals": 2, "show_plus": false}},
      {"type": "text_field", "id": "t", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [60, 20], "size_delta": [30, 10]},
       "binding": "name", "max_length": 8, "action": "submit", "background": {"normal": "n", "pressed": "p"}}
     ]},
    {"id": "other", "backdrop_color": "bg", "focus_order": ["z"],
     "children": [
      {"type": "button", "id": "z", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 10]},
       "text": {"literal": ""}, "action": "a", "background": {"normal": "n", "focused": "f"}}
     ]},
    {"id": "merged", "backdrop_color": "bg", "focus_order": ["m2", "m1", "mt"], "hover_moves_focus": true,
     "children": [
      {"type": "button", "id": "m1", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 10]},
       "text": {"literal": ""}, "action": "a", "background": {"normal": "n", "hovered": "h", "focused": "f"}},
      {"type": "button", "id": "m2", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [{"binding": "m2x"}, 0], "size_delta": [20, 10]},
       "text": {"literal": ""}, "action": "b", "background": {"normal": "n", "hovered": "h", "focused": "f"}},
      {"type": "text_field", "id": "mt", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 20], "size_delta": [30, 10]},
       "binding": "name", "max_length": 8, "action": "submit"}
     ]},
    {"id": "zero", "backdrop_color": "bg", "focus_order": [],
     "children": [
      {"type": "container", "id": "row", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [0, 10], "fit_content": [true, false]},
       "children": [
        {"type": "text", "id": "label", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [0, 10], "fit_content": [true, false]},
         "text": {"binding": "label"}},
        {"type": "horizontal_slider", "id": "zs", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [0, 10]},
         "text": {"literal": ""}, "action": "set_v", "binding": "v", "minimum": 0, "maximum": 1, "step": 0.01,
         "value_format": {"decimals": 2, "show_plus": false}}
       ]}
     ]},
    {"id": "child", "backdrop_color": "bg", "focus_order": ["parent"],
     "children": [
      {"type": "button", "id": "parent", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [40, 20]},
       "text": {"literal": ""}, "action": "a",
       "children": [
        {"type": "panel", "id": "kid", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [10, 10]},
         "color": {"color": "pad"}}
       ]}
     ]},
    {"id": "blocks", "backdrop_color": "bg", "focus_order": ["under"],
     "children": [
      {"type": "button", "id": "under", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 10]},
       "text": {"literal": ""}, "action": "a"},
      {"type": "panel", "id": "over", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 10]},
       "color": {"color": "pad"}}
     ]}
  ]
})json";

struct Values final {
    double v = 0.5;
    std::string name;
    double m2x = 60.0;
    std::string label = "WWWW";

    [[nodiscard]] UiBindingTable Table() const {
        return {{"v", v}, {"name", name}, {"m2x", m2x}, {"label", label}};
    }
};

UiWorld World(const std::string_view canvas = "main", const std::string_view json = kDocument) {
    return UiWorld(UiSupport::Parse(json), canvas, {100.0F, 50.0F}, UiSupport::TextWithFont());
}

UiColor ColorNamed(const std::string_view name) {
    const auto document = UiSupport::Parse(kDocument);
    return document->colors.at(std::string(name));
}

// The element's laid out entry after the last frame.
UiEvaluatedElement Element(UiWorld& ui, const std::string_view id) {
    auto laid = ui.Laid();
    REQUIRE(laid);
    for (const UiEvaluatedElement& element : laid.value().elements) {
        if (element.id == id) return element;
    }
    FAIL("no element " << id);
    return {};
}

// The fill the last frame drew over the element's box last (its background, the one on top where two share a box).
std::optional<UiColor> FillOf(UiWorld& ui, const std::string_view id) {
    const Engine::Math::Rect box = Element(ui, id).boundsPixels;
    auto frame = ui.Frame();
    REQUIRE(frame);
    std::optional<UiColor> fill;
    for (const UiQuadDraw& quad : UiSupport::All<UiQuadDraw>(frame.value().drawList)) {
        if (quad.rect.x == box.x && quad.rect.y == box.y && quad.rect.width == box.width && quad.rect.height == box.height) {
            fill = quad.color;
        }
    }
    return fill;
}

// One frame with values and input; the actions sent.
std::vector<UiAction> Step(UiWorld& ui, const Values& values = {}, const UiInput& input = {}) {
    auto acted = ui.Update(input, values.Table());
    REQUIRE_MESSAGE(static_cast<bool>(acted), (acted ? std::string() : acted.error().message));
    return std::move(acted).value();
}

std::vector<std::string> Names(const std::vector<UiAction>& actions) {
    std::vector<std::string> names;
    for (const UiAction& action : actions) names.push_back(action.action);
    return names;
}

UiInput Key(bool UiInput::*key) {
    UiInput input;
    input.*key = true;
    return input;
}

double Number(const UiAction& action) {
    REQUIRE(std::holds_alternative<double>(action.payload));
    return std::get<double>(action.payload);
}

using Names_ = std::vector<std::string>;

} // namespace

TEST_CASE("ui_pointer: a button acts on its click: a press, a release over it, and no drag between") {
    UiWorld ui = World();
    (void)Step(ui);
    const Kernel::EntityId a = Element(ui, "a").node;

    ui.Press(5.0F, 5.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-press-release-click] the press does not act");
    ui.Release(5.0F, 5.0F);
    const std::vector<UiAction> released = Step(ui);
    REQUIRE_MESSAGE(released.size() == 1, "[ui-press-release-click]");
    CHECK(released.front().action == "a");
    CHECK(released.front().node == a);

    // Pressed, moved off, released off: nothing.
    ui.Press(5.0F, 5.0F);
    (void)Step(ui);
    ui.Move(25.0F, 5.0F);
    (void)Step(ui);
    ui.Release(25.0F, 5.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-press-release-click] released off the button");

    // Dragged past the threshold and back: no click after a drag (Q5).
    ui.Press(5.0F, 5.0F);
    (void)Step(ui);
    ui.Move(45.0F, 25.0F);
    (void)Step(ui);
    ui.Move(5.0F, 5.0F);
    (void)Step(ui);
    ui.Release(5.0F, 5.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-press-release-click] no click after a drag");

    // Released over nothing: the button is not left pressed.
    ui.Press(5.0F, 5.0F);
    (void)Step(ui);
    ui.Move(95.0F, 48.0F);
    (void)Step(ui);
    ui.Release(95.0F, 48.0F);
    (void)Step(ui);
    ui.Move(5.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "a") == ColorNamed("h"), "[ui-press-release-click] not stuck pressed after a release elsewhere");

    // The pointer left the window while pressed: not left pressed either.
    ui.Press(5.0F, 5.0F);
    (void)Step(ui);
    ui.Leave();
    (void)Step(ui);
    ui.Move(5.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "a") == ColorNamed("h"), "[ui-press-release-click] not stuck pressed after a leave");
    ui.Release(5.0F, 5.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-press-release-click] the press before the leave does not click");
}

TEST_CASE("ui_pointer: a button that acts on its press acts on the press only; the others on the release") {
    UiWorld ui = World();
    (void)Step(ui);
    ui.Press(65.0F, 5.0F);
    CHECK_MESSAGE(Names(Step(ui)) == Names_{"c"}, "[ui-activate-on-press]");
    ui.Release(65.0F, 5.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-activate-on-press] not again on the release");

    ui.Press(5.0F, 5.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-activate-on-press] a button that does not write it");
    ui.Release(5.0F, 5.0F);
    CHECK_MESSAGE(Names(Step(ui)) == Names_{"a"}, "[ui-activate-on-press]");
}

TEST_CASE("ui_pointer: the hovered button is drawn hovered and keeps the focus where it is; pressed while over it") {
    UiWorld ui = World();
    (void)Step(ui);
    const std::string focused = ui.Focused();

    ui.Move(5.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "a") == ColorNamed("h"), "[ui-hover-look]");
    CHECK_MESSAGE(ui.Focused() == focused, "[ui-hover-look] the hover does not focus");
    ui.Move(35.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "b") == ColorNamed("n"), "[ui-hover-look] no hovered colour: the normal one");
    CHECK(FillOf(ui, "a") == ColorNamed("n"));
    CHECK_MESSAGE(ui.Focused() == focused, "[ui-hover-not-focus]");

    ui.Press(35.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "b") == ColorNamed("p"), "[ui-hover-look] pressed while over it");
    ui.Move(5.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "b") == ColorNamed("n"), "[ui-hover-look] held off it: not pressed");
    CHECK_MESSAGE(FillOf(ui, "a") == ColorNamed("h"), "[ui-hover-look] the one it points at is hovered");
    ui.Release(5.0F, 5.0F);
    (void)Step(ui);
}

TEST_CASE("ui_pointer: a press focuses the element and hides the focus; a focus key shows it") {
    UiWorld ui = World();
    (void)Step(ui);
    REQUIRE(ui.Click(5.0F, 5.0F, Values{}.Table()));
    CHECK_MESSAGE(ui.Focused() == "a", "[ui-press-focus]");
    CHECK_MESSAGE(!ui.FocusVisible(), "[ui-press-focus] the press hides the focus");
    ui.Move(95.0F, 48.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "a") == ColorNamed("n"), "[ui-press-focus] not drawn focused");

    REQUIRE(ui.Click(5.0F, 25.0F, Values{}.Table()));
    CHECK_MESSAGE(ui.Focused() == "a", "[ui-press-focus] a press on a panel leaves the focus");

    (void)Step(ui, {}, Key(&UiInput::focusNextPressed));
    CHECK(ui.Focused() == "b");
    CHECK_MESSAGE(ui.FocusVisible(), "[ui-press-focus] a focus key shows the focus");
    CHECK_MESSAGE(FillOf(ui, "b") == ColorNamed("f"), "[ui-press-focus]");

    REQUIRE(ui.Click(35.0F, 5.0F, Values{}.Table()));
    CHECK_FALSE(ui.FocusVisible());
    ui.Activate("other");
    (void)Step(ui);
    CHECK_MESSAGE(ui.FocusVisible(), "[ui-press-focus] another canvas shows the focus");
    ui.Activate("main");
    (void)Step(ui);

    // The field being edited is drawn pressed.
    REQUIRE(ui.Click(65.0F, 25.0F, Values{}.Table()));
    REQUIRE(ui.Editing() == "t");
    ui.Move(95.0F, 48.0F);
    (void)Step(ui);
    CHECK_MESSAGE(FillOf(ui, "t") == ColorNamed("p"), "[ui-press-focus] the field edited");
}

TEST_CASE("ui_pointer: a canvas whose focus follows the pointer moves it on a move only, and not while editing") {
    UiWorld ui = World("merged");
    (void)Step(ui);
    REQUIRE(ui.Focused() == "m2");
    ui.Move(5.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(ui.Focused() == "m1", "[ui-hover-moves-focus]");
    CHECK_MESSAGE(ui.FocusVisible(), "[ui-hover-moves-focus]");
    CHECK_MESSAGE(FillOf(ui, "m1") == ColorNamed("f"), "[ui-hover-moves-focus] focused, not hovered");
    // A press there keeps the focus shown: the item under the pointer stays lit (Godot's PopupMenu).
    REQUIRE(ui.Click(5.0F, 5.0F, Values{}.Table()));
    CHECK_MESSAGE(ui.Focused() == "m1", "[ui-hover-moves-focus-press]");
    CHECK_MESSAGE(ui.FocusVisible(), "[ui-hover-moves-focus-press] the focus stays shown");
    CHECK_MESSAGE(FillOf(ui, "m1") == ColorNamed("f"), "[ui-hover-moves-focus-press] still lit");

    // m2 placed under the still pointer: the focus stays.
    Values moved;
    moved.m2x = 0.0;
    (void)Step(ui, moved);
    (void)Step(ui, moved);
    REQUIRE(ui.Hovered().front() == "m2");
    CHECK_MESSAGE(ui.Focused() == "m1", "[ui-hover-moves-focus] the layout moving does not move the focus");
    CHECK_MESSAGE(FillOf(ui, "m2") == ColorNamed("n"), "[ui-hover-moves-focus] such a canvas draws no hover");

    ui.Leave();
    (void)Step(ui, moved);
    CHECK_MESSAGE(ui.Focused() == "m1", "[ui-hover-moves-focus] leaving keeps the focus");
    (void)Step(ui, moved, Key(&UiInput::focusNextPressed));
    CHECK_MESSAGE(ui.Focused() == "mt", "[ui-hover-moves-focus] the keys go on from there");

    REQUIRE(ui.Click(5.0F, 25.0F, moved.Table()));
    REQUIRE(ui.Editing() == "mt");
    ui.Move(5.0F, 5.0F);
    (void)Step(ui, moved);
    CHECK_MESSAGE(ui.Focused() == "mt", "[ui-hover-moves-focus] not while a field is edited");
    CHECK(ui.Editing() == "mt");
}

TEST_CASE("ui_pointer: the defaults: the engine's file writes them all; the canvas's and the button's own win") {
    const std::string engine = UiSupport::ReadFile(GYO_UI_TEST_POINTER_DEFAULTS);
    auto patch = ParseUiPointerDefaults(engine, "engine");
    REQUIRE(patch);
    auto complete = CompleteUiPointerDefaults(*patch);
    REQUIRE_MESSAGE(complete, "[ui-pointer-defaults] the engine's file writes every field");
    CHECK_FALSE(complete.value().hoverMovesFocus);
    CHECK(complete.value().activateOn == UiActivateOn::Release);
    for (const std::string_view field : {"\"hover_moves_focus\": false, ", "\"activate_on\": \"release\", "}) {
        CAPTURE(field);
        const std::string without = UiSupport::Replace(
            R"({"schema": "gyo.ui_pointer", "version": 1, "hover_moves_focus": false, "activate_on": "release", "x": 0})",
            field, "");
        auto partial = ParseUiPointerDefaults(UiSupport::Replace(without, R"(, "x": 0)", ""), "engine");
        REQUIRE(partial);
        CHECK_FALSE_MESSAGE(CompleteUiPointerDefaults(*partial), "[ui-pointer-defaults] a field missing");
    }

    // Changed at run time: from the next frame.
    UiWorld ui = World();
    (void)Step(ui);
    ui.World().ResourceMut<UiPointerDefaults>()->activateOn = UiActivateOn::Press;
    ui.Press(5.0F, 5.0F);
    CHECK_MESSAGE(Names(Step(ui)) == Names_{"a"}, "[ui-pointer-defaults] changed at run time");
    ui.Release(5.0F, 5.0F);
    (void)Step(ui);
    ui.World().ResourceMut<UiPointerDefaults>()->hoverMovesFocus = true;
    ui.Move(35.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(ui.Focused() == "b", "[ui-pointer-defaults] changed at run time");
}

namespace {

constexpr std::string_view kAuthor = "game.ui.pointer";
constexpr std::string_view kAuthorPath = "ui/pointer.json";

std::string AuthorFile(const std::string_view members) {
    return R"({"schema": "gyo.ui_pointer", "version": 1)" + std::string(members) + "}";
}

// The World with an author's pointer file, its changes told by the test.
struct AuthorPointer final {
    explicit AuthorPointer(const std::string& name, const std::string& bytes)
        : content(name), executor(AssetTest::ControlledExecutor::Mode::Hold) {
        content.Add(std::string(kAuthor), "ui_pointer", std::string(kAuthorPath), bytes);
        content.Write();
        file.asset = std::string(kAuthor);
        file.content.contentRoot = content.Root();
        file.content.executor = &executor;
        file.content.watch.enabled = true;
        file.content.watch.source = [changes = changes] {
            const std::lock_guard guard(changes->mutex);
            GYO::Engine::OS::FileWatchDrain drain;
            if (changes->paths.empty()) return drain;
            drain.changes.push_back({changes->paths.front(), GYO::Engine::OS::FileChangeKind::Changed});
            changes->paths.pop_front();
            return drain;
        };
    }
    void Change(const std::string& bytes) {
        std::ofstream(std::filesystem::path(content.Root()) / kAuthorPath, std::ios::binary | std::ios::trunc) << bytes;
        const std::lock_guard guard(changes->mutex);
        changes->paths.emplace_back(kAuthorPath);
    }
    UiWorld Make() {
        return UiWorld(UiSupport::Parse(kDocument), "main", {100.0F, 50.0F}, UiSupport::TextWithFont(), nullptr, false,
                       &file);
    }
    static const GYO::Engine::WorldUi::UiPointerDefaultsState& StateOf(UiWorld& ui) {
        return *ui.World().Resource<GYO::Engine::WorldUi::UiPointerDefaultsState>();
    }
    // Frames until the file is read, failed, or read again (status changes), at most eight; the actions sent.
    std::vector<UiAction> Until(UiWorld& ui, const GYO::Engine::WorldAsset::AuthorOverlayStatus status) {
        std::vector<UiAction> sent;
        for (int i = 0; i < 8 && StateOf(ui).status != status; ++i) {
            executor.RunAll();
            for (UiAction& action : Step(ui)) sent.push_back(std::move(action));
        }
        return sent;
    }
    struct Changes final {
        std::mutex mutex;
        std::deque<std::string> paths;
    };
    WorldAssetTest::Content content;
    AssetTest::ControlledExecutor executor;
    std::shared_ptr<Changes> changes = std::make_shared<Changes>();
    UiSupport::UiWorldAppearance file;
};

} // namespace

TEST_CASE("ui_pointer: an author's pointer file: read over the engine's, or refused at the field without falling back") {
    using Status = GYO::Engine::WorldAsset::AuthorOverlayStatus;
    AuthorPointer author("ui-pointer-author", AuthorFile(R"(, "activate_on": "press")"));
    UiWorld ui = author.Make();
    (void)author.Until(ui, Status::Ready);
    REQUIRE_MESSAGE(AuthorPointer::StateOf(ui).status == Status::Ready, "[ui-pointer-defaults]");
    ui.Press(5.0F, 5.0F);
    CHECK_MESSAGE(Names(Step(ui)) == Names_{"a"}, "[ui-pointer-defaults] the author's activate_on");
    ui.Release(5.0F, 5.0F);
    (void)Step(ui);

    // Only the fields it writes: activate_on stays the engine's (on the release).
    AuthorPointer focusOnly("ui-pointer-focus-only", AuthorFile(R"(, "hover_moves_focus": true)"));
    UiWorld follows = focusOnly.Make();
    (void)focusOnly.Until(follows, Status::Ready);
    REQUIRE(AuthorPointer::StateOf(follows).status == Status::Ready);
    follows.Move(35.0F, 5.0F);
    (void)Step(follows);
    CHECK_MESSAGE(follows.Focused() == "b", "[ui-pointer-defaults] the author's hover_moves_focus");
    follows.Press(5.0F, 5.0F);
    CHECK_MESSAGE(Step(follows).empty(), "[ui-pointer-defaults] the engine's activate_on kept");
    follows.Release(5.0F, 5.0F);
    CHECK_MESSAGE(Names(Step(follows)) == Names_{"a"}, "[ui-pointer-defaults] the engine's activate_on kept");

    for (const auto& [members, pointer] : {std::pair<std::string_view, std::string_view>{R"(, "hover": true)", "/hover"},
                                           {R"(, "activate_on": "hold")", "/activate_on"}}) {
        CAPTURE(members);
        AuthorPointer wrong("ui-pointer-wrong", AuthorFile(members));
        UiWorld broken = wrong.Make();
        (void)wrong.Until(broken, Status::Failed);
        const auto& state = AuthorPointer::StateOf(broken);
        REQUIRE_MESSAGE(state.status == Status::Failed, "[ui-pointer-defaults]");
        REQUIRE(state.failure.has_value());
        CHECK_MESSAGE(state.failure->detail.find(std::string(kAuthor)) != std::string::npos, "[ui-pointer-defaults] " << state.failure->detail);
        CHECK_MESSAGE(state.failure->detail.find(std::string(pointer)) != std::string::npos, "[ui-pointer-defaults] " << state.failure->detail);
        // No input while it is wrong, and nothing of it sent once it is right.
        broken.Press(5.0F, 5.0F);
        CHECK_MESSAGE(Step(broken).empty(), "[ui-pointer-defaults] no input while wrong");
        broken.Release(5.0F, 5.0F);
        CHECK_MESSAGE(Step(broken).empty(), "[ui-pointer-defaults] no input while wrong");
        CHECK_MESSAGE(broken.Focused() == "c", "[ui-pointer-defaults] the press while wrong does not focus");
        (void)Step(broken, {}, Key(&UiInput::focusNextPressed));
        CHECK_MESSAGE(broken.Focused() == "c", "[ui-pointer-defaults] no key while wrong");
        wrong.Change(AuthorFile(""));
        CHECK_MESSAGE(wrong.Until(broken, Status::Ready).empty(), "[ui-pointer-defaults] the clicks while wrong are not sent");
        CHECK(AuthorPointer::StateOf(broken).status == Status::Ready);
    }
}

TEST_CASE("ui_pointer: a press on a button's child acts on the button; the press and the release on one target") {
    UiWorld ui = World("child");
    (void)Step(ui);
    REQUIRE(Element(ui, "kid").boundsPixels.width > 0.0F);
    auto clicked = ui.Click(5.0F, 5.0F, Values{}.Table());
    REQUIRE(clicked);
    CHECK_MESSAGE(Names(clicked.value()) == Names_{"a"}, "[ui-press-child]");
    CHECK(clicked.value().front().element == "parent");

    ui.Press(5.0F, 5.0F);
    (void)Step(ui);
    ui.Move(30.0F, 15.0F);
    (void)Step(ui);
    ui.Release(30.0F, 15.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-press-child] pressed on the child, released on the button: no click (Bevy)");
}

TEST_CASE("ui_pointer: a held slider follows the pointer outside its box and holds it alone until released") {
    UiWorld ui = World();
    (void)Step(ui);
    ui.Press(10.0F, 40.0F);
    std::vector<UiAction> pressed = Step(ui);
    REQUIRE_MESSAGE(pressed.size() == 1, "[ui-slider-capture] the press sets the value");
    CHECK(Number(pressed.front()) == doctest::Approx(0.2));
    CHECK_MESSAGE(ui.HeldSlider() == "s", "[ui-slider-capture] held");

    ui.Move(80.0F, 40.0F);
    std::vector<UiAction> outside = Step(ui);
    REQUIRE_MESSAGE(outside.size() == 1, "[ui-slider-capture] followed outside its box");
    CHECK(Number(outside.front()) == doctest::Approx(1.0));
    ui.Move(65.0F, 5.0F);
    (void)Step(ui);
    CHECK_MESSAGE(ui.Hovered() == Names_{"s"}, "[ui-slider-capture] the button under it is not hovered while held");

    ui.Release(65.0F, 5.0F);
    (void)Step(ui);
    ui.Move(40.0F, 40.0F);  // 0.8: a value the binding (0.5) does not hold
    CHECK_MESSAGE(Step(ui).empty(), "[ui-slider-capture] released: it stops");

    // Moved off its box and released in one frame: the release is its last move (picking lets the capture go first).
    ui.Press(10.0F, 40.0F);
    REQUIRE(Step(ui).size() == 1);
    ui.Move(80.0F, 5.0F);
    ui.Release(80.0F, 5.0F);
    std::vector<UiAction> last = Step(ui);
    REQUIRE_MESSAGE(last.size() == 1, "[ui-slider-release-move] the move of the release frame is taken");
    CHECK_MESSAGE(Number(last.front()) == doctest::Approx(1.0), "[ui-slider-release-move] where it was let go");
    ui.Move(40.0F, 40.0F);  // 0.8: a value the binding (0.5) does not hold
    CHECK_MESSAGE(Step(ui).empty(), "[ui-slider-release-move] then it stops");
    // A release on a slider not held (pressed elsewhere, released on it) moves nothing.
    ui.Press(80.0F, 5.0F);
    (void)Step(ui);
    ui.Move(40.0F, 40.0F);
    (void)Step(ui);
    REQUIRE(ui.Hovered() == Names_{"s"});
    ui.Release(40.0F, 40.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-slider-release-move] not held: the release moves nothing");

    // Pressed and released in one frame: the value jumps and nothing stays held.
    ui.Press(10.0F, 40.0F);
    ui.Release(10.0F, 40.0F);
    std::vector<UiAction> once = Step(ui);
    REQUIRE_MESSAGE(once.size() == 1, "[ui-slider-capture] a press and release in one frame");
    CHECK(Number(once.front()) == doctest::Approx(0.2));
    CHECK_MESSAGE(ui.HeldSlider().empty(), "[ui-slider-capture] nothing held after one frame's press and release");
    ui.Press(65.0F, 5.0F);
    CHECK_MESSAGE(Names(Step(ui)) == Names_{"c"}, "[ui-slider-capture] the next press goes to the button");
}

TEST_CASE("ui_pointer: Escape while dragging cancels the drag, not the canvas") {
    UiWorld ui = World();
    (void)Step(ui);
    ui.Press(10.0F, 40.0F);
    (void)Step(ui);
    ui.Move(30.0F, 40.0F);
    REQUIRE(Step(ui).size() == 1);
    ui.CancelDrag();
    CHECK_MESSAGE(Step(ui, {}, Key(&UiInput::cancelPressed)).empty(), "[ui-esc-drag] no cancel_action while dragging");
    ui.Move(45.0F, 40.0F);
    CHECK_MESSAGE(Step(ui).empty(), "[ui-esc-drag] the slider stops");
    ui.Release(45.0F, 40.0F);
    (void)Step(ui);
    CHECK_MESSAGE(Names(Step(ui, {}, Key(&UiInput::cancelPressed))) == Names_{"back"}, "[ui-esc-drag] not dragging");
}

TEST_CASE("ui_pointer: a press where no element is ends the edit") {
    UiWorld ui = World();
    (void)Step(ui);
    REQUIRE(ui.Click(65.0F, 25.0F, Values{}.Table()));
    REQUIRE(ui.Editing() == "t");
    ui.Press(95.0F, 48.0F);
    (void)Step(ui);
    CHECK_MESSAGE(ui.Editing().empty(), "[ui-press-elsewhere-ends-edit]");
}

TEST_CASE("ui_pointer: a button hidden by the frame's bindings takes no press though the last drawn layout has it") {
    constexpr std::string_view kHidden = R"json({
      "schema": "gyo.ui", "version": 6,
      "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
      "fonts": {"ui": "test.font"}, "default_font": "ui",
      "colors": {"bg": "#00000000"},
      "actions": [{"id": "a", "payload": "none"}],
      "bindings": [{"id": "show", "type": "boolean"}],
      "canvases": [{"id": "main", "backdrop_color": "bg", "focus_order": [], "children": [
        {"type": "button", "id": "a", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 10]},
         "visible": {"binding": "show"}, "text": {"literal": ""}, "action": "a", "activate_on": "press"}
      ]}]
    })json";
    UiWorld ui(UiSupport::Parse(kHidden), "main", {100.0F, 50.0F}, UiSupport::TextWithFont());
    REQUIRE(ui.Update({}, {{"show", true}}));
    ui.Press(5.0F, 5.0F);
    auto hidden = ui.Update({}, {{"show", false}});
    REQUIRE(hidden);
    CHECK_MESSAGE(hidden.value().empty(), "[ui-pointer-last-frame] hidden this frame: not hit");
    CHECK(ui.Focused().empty());
}

TEST_CASE("ui_pointer: a held slider laid out with no width keeps its value and fails nothing") {
    UiWorld ui = World("zero");
    (void)Step(ui);
    const float width = Element(ui, "zs").boundsPixels.width;
    REQUIRE(width > 4.0F);
    ui.Press(1.0F, 5.0F);
    REQUIRE(Step(ui).size() == 1);
    REQUIRE(ui.HeldSlider() == "zs");
    Values empty;
    empty.label.clear();
    (void)Step(ui, empty);
    REQUIRE(Element(ui, "zs").boundsPixels.width == 0.0F);
    ui.Move(width, 5.0F);
    auto moved = ui.Update({}, empty.Table());
    REQUIRE_MESSAGE(moved, "[ui-slider-zero-width] no failure");
    CHECK_MESSAGE(moved.value().empty(), "[ui-slider-zero-width] no value");
    CHECK_FALSE(ui.State().failure.has_value());
}

TEST_CASE("ui_pointer: a panel over a button takes its pointer unless it is not pickable") {
    UiWorld ui = World("blocks");
    (void)Step(ui);
    auto blocked = ui.Click(5.0F, 5.0F, Values{}.Table());
    REQUIRE(blocked);
    CHECK_MESSAGE(blocked.value().empty(), "[ui-pointer-panel-blocks]");

    const std::string through = UiSupport::Replace(std::string(kDocument),
        R"("color": {"color": "pad"}}
     ]}
  ])", R"("pickable": false, "color": {"color": "pad"}}
     ]}
  ])");
    UiWorld open = World("blocks", through);
    (void)Step(open);
    auto clicked = open.Click(5.0F, 5.0F, Values{}.Table());
    REQUIRE(clicked);
    CHECK_MESSAGE(Names(clicked.value()) == Names_{"a"}, "[ui-pointer-panel-blocks] not pickable: through to the button");
}

} // namespace GYO::Test::Ui
