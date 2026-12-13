#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "engine/picking/StepPicking.hpp"

// The picking Module's library (picking.zh-Hant.md; declaration picking-p1-declaration.zh-Hant.md section 7):
// StepPicking frame by frame on pointers, hits and ChildOf trees written here. Each case writes the events it expects
// in the order they come, as short words: Over/Out/Enter/Leave(target), Press/Click(target count), Release, Move,
// DragStart, Drag, DragEnd(target [cancel]), DragEnter/DragOver/DragLeave/Drop(target<dragged), Cancel. Bevy:
// ~/Code/GitHome/bevy 6a911653f crates/bevy_picking/src.

using namespace GYO::Engine;
using namespace GYO::Engine::Picking;
using namespace std::chrono_literals;
namespace Kernel = GYO::Kernel;

namespace {

constexpr PointerId kMouse{};
constexpr PointerId kTouch{.kind = PointerId::Kind::Touch, .index = 7};
constexpr Pickable kSeeThrough{.blocksLower = false, .hoverable = true};

std::string Id(Kernel::EntityId e) { return std::to_string(e); }

std::string Word(const PickingEvent& event) {
    return std::visit(
        [](const auto& e) -> std::string {
            using T = std::decay_t<decltype(e)>;
            const std::string t = Id(e.target);
            if constexpr (std::is_same_v<T, PointerWentOver>) {
                return "Over(" + t + ")";
            } else if constexpr (std::is_same_v<T, PointerWentOut>) {
                return "Out(" + t + ")";
            } else if constexpr (std::is_same_v<T, PointerEntered>) {
                return "Enter(" + t + ")";
            } else if constexpr (std::is_same_v<T, PointerLeft>) {
                return "Leave(" + t + ")";
            } else if constexpr (std::is_same_v<T, PointerPressed>) {
                return "Press(" + t + " " + std::to_string(e.count) + ")";
            } else if constexpr (std::is_same_v<T, PointerReleased>) {
                return "Release(" + t + ")";
            } else if constexpr (std::is_same_v<T, PointerClicked>) {
                return "Click(" + t + " " + std::to_string(e.count) + ")";
            } else if constexpr (std::is_same_v<T, PointerMoved>) {
                return "Move(" + t + ")";
            } else if constexpr (std::is_same_v<T, DragStarted>) {
                return "DragStart(" + t + ")";
            } else if constexpr (std::is_same_v<T, Dragged>) {
                return "Drag(" + t + ")";
            } else if constexpr (std::is_same_v<T, DragEnded>) {
                return "DragEnd(" + t + (e.cancelled ? " cancel)" : ")");
            } else if constexpr (std::is_same_v<T, DragEntered>) {
                return "DragEnter(" + t + "<" + Id(e.dragged) + ")";
            } else if constexpr (std::is_same_v<T, DraggedOver>) {
                return "DragOver(" + t + "<" + Id(e.dragged) + ")";
            } else if constexpr (std::is_same_v<T, DragLeft>) {
                return "DragLeave(" + t + "<" + Id(e.dragged) + ")";
            } else if constexpr (std::is_same_v<T, Dropped>) {
                return "Drop(" + t + "<" + Id(e.dropped) + ")";
            } else {
                static_assert(std::is_same_v<T, PointerCancelled>);
                return "Cancel(" + t + ")";
            }
        },
        event);
}

std::vector<std::string> Words(const std::vector<PickingEvent>& events) {
    std::vector<std::string> words;
    for (const PickingEvent& event : events) {
        words.push_back(Word(event));
    }
    return words;
}

// A ChildOf tree, the Pickable components, a pointer's frames and the gesture values.
struct Rig {
    std::map<Kernel::EntityId, Kernel::EntityId> parent;
    std::map<Kernel::EntityId, Pickable> pickable;
    EntityLookup lookup{
        .parentOf = [this](Kernel::EntityId e) -> std::optional<Kernel::EntityId> {
            const auto it = parent.find(e);
            return it != parent.end() ? std::optional(it->second) : std::nullopt;
        },
        .pickableOf = [this](Kernel::EntityId e) -> std::optional<Pickable> {
            const auto it = pickable.find(e);
            return it != pickable.end() ? std::optional(it->second) : std::nullopt;
        },
    };
    GestureSettings settings{.dragThreshold = 10.0F, .multiClickInterval = 500ms};
    PickingState state;
    Time::TimePoint now{};
    Math::Vec2 position{};

    // One frame: the inputs and the hits of the mouse on `under` (depth in the order written, one group).
    std::vector<std::string> Frame(std::vector<PointerInput> inputs, std::initializer_list<Kernel::EntityId> under,
        PointerId pointer = kMouse) {
        std::vector<PointerHits> hits;
        hits.push_back(HitsOf(pointer, {}, under));
        return Step(inputs, hits);
    }

    std::vector<std::string> Step(const std::vector<PointerInput>& inputs, const std::vector<PointerHits>& hits) {
        return Words(StepPicking(state, {.inputs = inputs, .hits = hits, .lookup = lookup, .settings = settings}));
    }

    static PointerHits HitsOf(PointerId pointer, PickOrder order, std::initializer_list<Kernel::EntityId> under) {
        PointerHits hits{.pointer = pointer, .order = order, .picks = {}};
        float depth = 0.0F;
        for (const Kernel::EntityId e : under) {
            hits.picks.push_back({e, HitData{.camera = 0, .depth = depth, .position = {}, .normal = {}}});
            depth += 1.0F;
        }
        return hits;
    }

    PointerInput At(PointerInput::Action action, PointerId pointer = kMouse) const {
        return {.pointer = pointer,
            .location = {.target = Camera::kMainTarget, .position = position},
            .action = action,
            .button = PointerButton::Primary,
            .delta = {},
            .modifiers = {},
            .time = now};
    }
    // Places the pointer without moving it (a zero delta makes no events): the pointer exists from its first input.
    PointerInput Place(PointerId pointer = kMouse) const { return At(PointerInput::Action::Move, pointer); }
    PointerInput Press(PointerId pointer = kMouse) const { return At(PointerInput::Action::Press, pointer); }
    PointerInput Release(PointerId pointer = kMouse) const { return At(PointerInput::Action::Release, pointer); }
    PointerInput Cancel(PointerId pointer = kMouse) const { return At(PointerInput::Action::Cancel, pointer); }
    PointerInput CancelDrag(PointerId pointer = kMouse) const { return At(PointerInput::Action::CancelDrag, pointer); }
    PointerInput Leave(PointerId pointer = kMouse) const { return At(PointerInput::Action::Leave, pointer); }
    PointerInput MoveTo(Math::Vec2 to, PointerId pointer = kMouse) {
        const Math::Vec2 from = position;
        position = to;
        PointerInput input = At(PointerInput::Action::Move, pointer);
        input.delta = to - from;
        return input;
    }
};

using W = std::vector<std::string>;

} // namespace

TEST_CASE("[pk-enter-leave] Enter and Leave follow Bevy's enter_leave_events step by step") {
    // Bevy events.rs:1384-1570: child_one (1), child_two (2), parent (3); hits on several at once need see-through
    // entities (Bevy writes its HoverMap directly).
    Rig rig;
    rig.parent = {{1, 3}, {2, 3}};
    rig.pickable = {{1, kSeeThrough}, {2, kSeeThrough}, {3, kSeeThrough}};
    const auto directness = [&](const std::vector<PickingEvent>& events) {
        std::vector<std::string> out;
        for (const PickingEvent& event : events) {
            if (const auto* enter = std::get_if<PointerEntered>(&event)) {
                out.push_back("Enter(" + Id(enter->target) + (enter->directlyHovered ? " in)" : " out)"));
            } else if (const auto* leave = std::get_if<PointerLeft>(&event)) {
                out.push_back("Leave(" + Id(leave->target) + (leave->directlyHovered ? " in)" : " out)"));
            }
        }
        return out;
    };
    const auto frame = [&](std::initializer_list<Kernel::EntityId> under) {
        std::vector<PointerHits> hits{Rig::HitsOf(kMouse, {}, under)};
        std::vector<PointerInput> inputs{rig.Place()};
        return directness(
            StepPicking(rig.state, {.inputs = inputs, .hits = hits, .lookup = rig.lookup, .settings = rig.settings}));
    };
    // FIRST: child_one; the parent gets an indirect Enter.
    CHECK(frame({1}) == W{"Enter(3 out)", "Enter(1 in)"});
    // SECOND: child_two and the parent directly; child_one leaves; the parent, shared, gets nothing.
    CHECK(frame({2, 3}) == W{"Leave(1 in)", "Enter(2 in)"});
    // THIRD: the parent alone.
    CHECK(frame({3}) == W{"Leave(2 in)"});
    // FOURTH: child_two again; the parent stays entered through it.
    CHECK(frame({2}) == W{"Enter(2 in)"});
    // FIFTH: nothing; child_two leaves, then the parent, indirectly.
    CHECK(frame({}) == W{"Leave(2 in)", "Leave(3 out)"});
    // FINAL: the parent and child_one directly; the parent's Enter is direct and sent once.
    CHECK(frame({3, 1}) == W{"Enter(3 in)", "Enter(1 in)"});
}

TEST_CASE("[pk-leave-cached] Leave uses the ancestors the entity had while hovered, so a gone entity's parents leave") {
    // Bevy events.rs:876-915 (the ancestors kept for the hovered entities, events.rs:644).
    Rig rig;
    rig.parent = {{1, 3}};
    CHECK(rig.Frame({rig.Place()}, {1}) == W{"Enter(3)", "Enter(1)", "Over(1)"});
    rig.parent.clear(); // 1 is despawned: no ChildOf any more, no hit
    CHECK(rig.Frame({rig.Place()}, {}) == W{"Out(1)", "Leave(1)", "Leave(3)"});
}

TEST_CASE("[pk-siblings] Between siblings the parent gets no Enter or Leave, but Over and Out carry it in path") {
    // Bevy events.rs:799-804: parents may receive redundant Out and Over, never Enter and Leave of a shared parent.
    Rig rig;
    rig.parent = {{1, 3}, {2, 3}, {3, 9}};
    CHECK(rig.Frame({rig.Place()}, {1}) == W{"Enter(9)", "Enter(3)", "Enter(1)", "Over(1)"});
    const std::vector<PickingEvent> events = StepPicking(rig.state,
        {.inputs = std::vector<PointerInput>{rig.Place()},
            .hits = std::vector<PointerHits>{Rig::HitsOf(kMouse, {}, {2})},
            .lookup = rig.lookup,
            .settings = rig.settings});
    CHECK(Words(events) == W{"Out(1)", "Leave(1)", "Enter(2)", "Over(2)"});
    CHECK(std::get<PointerWentOut>(events[0]).path == std::vector<Kernel::EntityId>{3, 9});
    CHECK(std::get<PointerWentOver>(events[3]).path == std::vector<Kernel::EntityId>{3, 9});
}

TEST_CASE("[pk-hover-order] In a frame: Out, Leave, DragLeave, then DragEnter, Enter, Over") {
    // Bevy events.rs:769-770.
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.Frame({rig.MoveTo({20.0F, 0.0F})}, {2}) ==
          W{"Out(1)", "Leave(1)", "Enter(2)", "Over(2)", "DragStart(1)", "DragEnter(2<1)", "Drag(1)",
              "DragOver(2<1)", "Move(2)"});
    CHECK(rig.Frame({rig.Place()}, {3}) ==
          W{"Out(2)", "Leave(2)", "DragLeave(2<1)", "DragEnter(3<1)", "Enter(3)", "Over(3)"});
}

TEST_CASE("[pk-move-order] Each move: DragStart, Drag, DragOver, Move") {
    // Bevy events.rs:772.
    Rig rig;
    rig.pickable = {{1, kSeeThrough}};
    rig.Frame({rig.Place()}, {1, 2});
    rig.Frame({rig.Press()}, {1, 2});
    CHECK(rig.Frame({rig.MoveTo({11.0F, 0.0F}), rig.MoveTo({12.0F, 0.0F})}, {1, 2}) ==
          W{"DragStart(1)", "DragEnter(2<1)", "DragStart(2)", "DragEnter(1<2)", "Drag(1)", "DragOver(2<1)", "Drag(2)",
              "DragOver(1<2)", "Move(1)", "Move(2)", "Drag(1)", "DragOver(2<1)", "Drag(2)", "DragOver(1<2)", "Move(1)",
              "Move(2)"});
}

TEST_CASE("[pk-button-order] Each press and release: Press; Click, Release; Release, Drop, DragEnd, DragLeave") {
    // Bevy events.rs:773.
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    CHECK(rig.Frame({rig.Press()}, {1}) == W{"Press(1 1)"});
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Click(1 1)", "Release(1)"});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.MoveTo({30.0F, 0.0F})}, {2});
    CHECK(rig.Frame({rig.Release()}, {2}) == W{"Release(2)", "Drop(2<1)", "DragEnd(1)", "DragLeave(2<1)"});
}

TEST_CASE("[pk-release-previous] Click and Release go to the previous frame's hover") {
    // Bevy events.rs:805-809: a touch hovers nothing on the frame it ends.
    Rig rig;
    rig.Frame({rig.Place(kTouch)}, {1}, kTouch);
    rig.Frame({rig.Press(kTouch)}, {1}, kTouch);
    CHECK(rig.Frame({rig.Release(kTouch)}, {}, kTouch) == W{"Out(1)", "Leave(1)", "Click(1 1)", "Release(1)"});
}

TEST_CASE("[pk-multi-click] Presses within the interval count up, in Press and Click; the interval uses the input time") {
    // Bevy events.rs:1055-1066, :1098-1101.
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    CHECK(rig.Frame({rig.Press()}, {1}) == W{"Press(1 1)"});
    rig.now += 100ms;
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Click(1 1)", "Release(1)"});
    rig.now += 500ms; // exactly the interval from the click: still counts
    CHECK(rig.Frame({rig.Press()}, {1}) == W{"Press(1 2)"});
    rig.now += 50ms;
    const std::vector<PickingEvent> events = StepPicking(rig.state,
        {.inputs = std::vector<PointerInput>{rig.Release()},
            .hits = std::vector<PointerHits>{Rig::HitsOf(kMouse, {}, {1})},
            .lookup = rig.lookup,
            .settings = rig.settings});
    CHECK(Words(events) == W{"Click(1 2)", "Release(1)"});
    CHECK(std::get<PointerClicked>(events[0]).duration == 50ms);
    rig.now += 501ms;
    CHECK(rig.Frame({rig.Press()}, {1}) == W{"Press(1 1)"});
}

TEST_CASE("[pk-threshold] A press becomes a drag only past the threshold; a drag ends without a click") {
    // Q5 A; Godot viewport.cpp:2072 (len > drag_threshold).
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.Frame({rig.MoveTo({6.0F, 8.0F})}, {1}) == W{"Move(1)"}); // 10 from the press: not further
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Click(1 1)", "Release(1)"});

    rig.position = {};
    rig.now += 1s;
    rig.Frame({rig.Press()}, {1});
    const std::vector<PickingEvent> events = StepPicking(rig.state,
        {.inputs = std::vector<PointerInput>{rig.MoveTo({6.0F, 8.5F})},
            .hits = std::vector<PointerHits>{Rig::HitsOf(kMouse, {}, {1})},
            .lookup = rig.lookup,
            .settings = rig.settings});
    CHECK(Words(events) == W{"DragStart(1)", "Drag(1)", "Move(1)"});
    CHECK(std::get<Dragged>(events[1]).distance.y == doctest::Approx(8.5F));
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Release(1)", "DragEnd(1)"});
}

TEST_CASE("[pk-threshold-zero] With the threshold at 0 the first move drags, as in Bevy") {
    // Bevy events.rs:1167-1195.
    Rig rig;
    rig.settings.dragThreshold = 0.0F;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.Frame({rig.MoveTo({0.5F, 0.0F})}, {1}) == W{"DragStart(1)", "Drag(1)", "Move(1)"});
}

TEST_CASE("[pk-drag-forgets-clicks] A press right after a drag counts from 1") {
    // Declaration D4.
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.MoveTo({20.0F, 0.0F})}, {1});
    rig.Frame({rig.Release()}, {1});
    rig.now += 10ms;
    CHECK(rig.Frame({rig.Press()}, {1}) == W{"Press(1 1)"});
}

TEST_CASE("[pk-zero-move] A move with a zero delta makes no events") {
    // Bevy events.rs:1168-1170.
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.position = {30.0F, 0.0F};
    CHECK(rig.Frame({rig.Place()}, {1}).empty());
}

TEST_CASE("[pk-sort] Hits are merged: the larger PickOrder first, member by member, then depth, ties as reported") {
    // Bevy hover.rs:226-262.
    Rig rig;
    rig.pickable = {{1, kSeeThrough}, {2, kSeeThrough}, {3, kSeeThrough}, {4, kSeeThrough}, {5, kSeeThrough}};
    std::vector<PointerHits> hits;
    hits.push_back(Rig::HitsOf(kMouse, {.camera = 0, .layer = 1, .within = 0}, {1}));
    hits.push_back(Rig::HitsOf(kMouse, {.camera = 0, .layer = 1, .within = 2}, {2}));
    hits.push_back(Rig::HitsOf(kMouse, {.camera = 1, .layer = 0, .within = 0}, {3}));
    PointerHits sameGroup = Rig::HitsOf(kMouse, {.camera = 0, .layer = 0, .within = 0}, {});
    sameGroup.picks.push_back({4, HitData{.camera = 0, .depth = 2.0F, .position = {}, .normal = {}}});
    sameGroup.picks.push_back({5, HitData{.camera = 0, .depth = 1.0F, .position = {}, .normal = {}}});
    sameGroup.picks.push_back({6, HitData{.camera = 0, .depth = 1.0F, .position = {}, .normal = {}}});
    hits.push_back(sameGroup);
    rig.Step({rig.Place()}, hits);
    std::vector<Kernel::EntityId> order;
    for (const Hover& h : rig.state.Hovered(kMouse)) {
        order.push_back(h.entity);
    }
    CHECK(order == std::vector<Kernel::EntityId>{3, 2, 1, 5, 6});
}

TEST_CASE("[pk-block] Pickable: see-through lets lower ones hover, not hoverable still blocks, none hovers and blocks") {
    // Bevy hover.rs:265-299.
    Rig rig;
    rig.pickable = {{1, kSeeThrough}, {2, Pickable{.blocksLower = true, .hoverable = false}}};
    rig.Frame({rig.Place()}, {1, 2, 3});
    CHECK(rig.state.Hovered(kMouse).size() == 1);
    CHECK(rig.state.IsDirectlyHovered(1));
    CHECK_FALSE(rig.state.IsDirectlyHovered(2));
    CHECK_FALSE(rig.state.IsDirectlyHovered(3));
    rig.Frame({rig.Place()}, {3, 4});
    CHECK(rig.state.Hovered(kMouse).size() == 1);
    CHECK(rig.state.IsDirectlyHovered(3));
    CHECK_FALSE(rig.state.IsDirectlyHovered(4));
}

TEST_CASE("[pk-capture] A captured pointer hovers the captured entity alone; other pointers are untouched") {
    // Bevy hover.rs: capture_overrides_hover_map, capture_does_not_affect_uncaptured_pointers,
    // capture_creates_entry_for_pointer_absent_from_hover_map (:690-770).
    Rig rig;
    rig.Step({rig.Place(), rig.Place(kTouch)},
        {Rig::HitsOf(kMouse, {}, {1}), Rig::HitsOf(kTouch, {}, {2})});
    rig.state.Capture(kTouch, 1, HitData{});
    rig.Step({rig.Place(), rig.Place(kTouch)},
        {Rig::HitsOf(kMouse, {}, {1}), Rig::HitsOf(kTouch, {}, {2})});
    REQUIRE(rig.state.Hovered(kTouch).size() == 1);
    CHECK(rig.state.Hovered(kTouch)[0].entity == 1);
    REQUIRE(rig.state.Hovered(kMouse).size() == 1);
    CHECK(rig.state.Hovered(kMouse)[0].entity == 1);

    rig.state.Capture(kMouse, 5, HitData{});
    rig.Step({rig.Place()}, {});
    REQUIRE(rig.state.Hovered(kMouse).size() == 1);
    CHECK(rig.state.Hovered(kMouse)[0].entity == 5);
}

TEST_CASE("[pk-capture-api] ReleaseCapture gives back what was captured, once") {
    // Bevy hover.rs: pointer_capture_map_api (:770-793).
    PickingState state;
    CHECK_FALSE(state.ReleaseCapture(kMouse).has_value());
    state.Capture(kMouse, 4, HitData{.camera = 2, .depth = 0.0F, .position = {}, .normal = {}});
    const std::optional<Hover> released = state.ReleaseCapture(kMouse);
    REQUIRE(released.has_value());
    CHECK(released->entity == 4);
    CHECK(released->hit.camera == 2);
    CHECK_FALSE(state.ReleaseCapture(kMouse).has_value());
}

TEST_CASE("[pk-capture-ends] A Release or a Cancel of the pointer ends its capture that frame") {
    // Bevy hover.rs: release_action_releases_capture, cancel_action_releases_capture (:808-840).
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.state.Capture(kMouse, 1, HitData{});
    rig.Frame({rig.Press()}, {2});
    CHECK(rig.state.Hovered(kMouse)[0].entity == 1);
    rig.Frame({rig.Release()}, {2});
    CHECK(rig.state.Hovered(kMouse)[0].entity == 2);

    rig.state.Capture(kMouse, 1, HitData{});
    rig.Frame({rig.Place()}, {2});
    CHECK(rig.state.Hovered(kMouse)[0].entity == 1);
    rig.Frame({rig.Cancel()}, {2});
    rig.Frame({rig.Place()}, {2});
    CHECK(rig.state.Hovered(kMouse)[0].entity == 2);
}

TEST_CASE("[pk-cancel] A cancel: no hover that frame, the drag ends cancelled without a drop, Cancel comes last") {
    // Declaration D5; Bevy events.rs:786-787 (nothing follows the cancel). Bevy's tests do not cover the cancel.
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.MoveTo({20.0F, 0.0F})}, {2});
    CHECK(rig.Frame({rig.Cancel()}, {2}) ==
          W{"Out(2)", "Leave(2)", "DragEnd(1 cancel)", "DragLeave(2<1)", "Cancel(2)"});
    CHECK_FALSE(rig.state.IsPressed(1));
    // The hits count again the next frame; the press is gone, so a release clicks nothing.
    CHECK(rig.Frame({rig.Release()}, {2}) == W{"Enter(2)", "Over(2)"});
}

TEST_CASE("[pk-pressed] IsPressed: the press started on it and is held, inside or out; a press elsewhere does not count") {
    // Q3 A (CSS :active).
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.state.IsPressed(1));
    rig.Frame({rig.MoveTo({5.0F, 0.0F})}, {2});
    CHECK(rig.state.IsPressed(1));
    CHECK_FALSE(rig.state.IsDirectlyHovered(1));
    CHECK_FALSE(rig.state.IsPressed(2));
    rig.Frame({rig.Release()}, {2});
    CHECK_FALSE(rig.state.IsPressed(1));
}

TEST_CASE("[pk-hovered] IsHovered counts the descendants, IsDirectlyHovered the entity alone") {
    // Bevy hover.rs: update_is_hovered_direct_self, update_is_hovered_direct_child (:578-678).
    Rig rig;
    rig.parent = {{1, 2}};
    rig.Frame({rig.Place()}, {1});
    CHECK(rig.state.IsHovered(2));
    CHECK(rig.state.IsHovered(1));
    CHECK_FALSE(rig.state.IsDirectlyHovered(2));
    CHECK(rig.state.IsDirectlyHovered(1));
}

TEST_CASE("[pk-path] path: parent first, root last; it ends where an ancestor repeats; empty for a gone target") {
    // Declaration 4.3 step 5; the Kernel's propagation stops at the same place (#481 section 5.7).
    Rig rig;
    rig.parent = {{1, 2}, {2, 3}};
    const auto overPath = [&](Kernel::EntityId e) {
        rig.Frame({rig.Place()}, {});
        const std::vector<PickingEvent> events = StepPicking(rig.state,
            {.inputs = std::vector<PointerInput>{rig.Place()},
                .hits = std::vector<PointerHits>{Rig::HitsOf(kMouse, {}, {e})},
                .lookup = rig.lookup,
                .settings = rig.settings});
        return std::get<PointerWentOver>(events.back()).path;
    };
    CHECK(overPath(1) == std::vector<Kernel::EntityId>{2, 3});
    rig.parent[3] = 2; // 2 and 3 name each other
    CHECK(overPath(1) == std::vector<Kernel::EntityId>{2, 3});
    rig.parent[3] = 1; // back to the target
    CHECK(overPath(1) == std::vector<Kernel::EntityId>{2, 3});
    CHECK(overPath(7).empty());
}

TEST_CASE("[pk-deterministic-order] Enter outer to inner, Leave inner to outer; pointers in PointerId order") {
    // Declaration D3 (Bevy's order is a hash map's).
    Rig rig;
    rig.parent = {{1, 2}, {2, 3}};
    CHECK(rig.Frame({rig.Place()}, {1}) == W{"Enter(3)", "Enter(2)", "Enter(1)", "Over(1)"});
    CHECK(rig.Frame({rig.Place()}, {}) == W{"Out(1)", "Leave(1)", "Leave(2)", "Leave(3)"});
    CHECK(rig.Step({rig.Place(kTouch), rig.Place()}, {Rig::HitsOf(kTouch, {}, {5}), Rig::HitsOf(kMouse, {}, {4})}) ==
          W{"Enter(4)", "Over(4)", "Enter(5)", "Over(5)"});
}

TEST_CASE("[pk-not-onto-itself] The dragged entity is never its own drag target, frame after frame") {
    // Q1 A (declaration D6): Bevy excludes it at the start and in DragOver (events.rs:1197-1201, :1236-1240) but not in
    // its hover loop (:955-972).
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.Frame({rig.MoveTo({20.0F, 0.0F})}, {1}) == W{"DragStart(1)", "Drag(1)", "Move(1)"});
    CHECK(rig.Frame({rig.MoveTo({21.0F, 0.0F})}, {1}) == W{"Drag(1)", "Move(1)"});
    CHECK(rig.Frame({rig.Place()}, {}) == W{"Out(1)", "Leave(1)"});
    CHECK(rig.Frame({rig.Place()}, {1}) == W{"Enter(1)", "Over(1)"});
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Release(1)", "DragEnd(1)"});
}

TEST_CASE("[pk-modifiers] DragStarted carries the modifiers of the move that started it") {
    // Declaration D7 (Shift-drag splits a stack, #474).
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    PointerInput move = rig.MoveTo({20.0F, 0.0F});
    move.modifiers.Add(Input::KeyModifier::Shift);
    const std::vector<PickingEvent> events = StepPicking(rig.state,
        {.inputs = std::vector<PointerInput>{move},
            .hits = std::vector<PointerHits>{Rig::HitsOf(kMouse, {}, {1})},
            .lookup = rig.lookup,
            .settings = rig.settings});
    CHECK(std::get<DragStarted>(events[0]).modifiers.Has(Input::KeyModifier::Shift));
}

TEST_CASE("[pk-unknown-pointer] Hits of a pointer that never had an input do not count") {
    // Bevy events.rs:857-863, :941-947 (no location, no events).
    Rig rig;
    CHECK(rig.Step({}, {Rig::HitsOf(kMouse, {}, {1})}).empty());
    CHECK(rig.state.Hovered(kMouse).empty());
}

TEST_CASE("[pk-deterministic] The same state and input give the same events, whatever order the hit groups come in") {
    // Design Invariant PK-1.
    const auto run = [](bool reversed) {
        Rig rig;
        rig.parent = {{1, 3}, {2, 3}};
        rig.pickable = {{1, kSeeThrough}, {4, kSeeThrough}};
        const auto frame = [&](std::vector<PointerInput> inputs, std::initializer_list<Kernel::EntityId> under) {
            std::vector<PointerHits> hits{Rig::HitsOf(kMouse, {}, under), Rig::HitsOf(kMouse, {.camera = 1}, {4})};
            if (reversed) {
                std::swap(hits[0], hits[1]);
            }
            return rig.Step(inputs, hits);
        };
        W all;
        const auto add = [&](const W& words) { all.insert(all.end(), words.begin(), words.end()); };
        add(frame({rig.Place()}, {1, 2}));
        add(frame({rig.Press()}, {1, 2}));
        add(frame({rig.MoveTo({20.0F, 0.0F})}, {2}));
        add(frame({rig.Release()}, {}));
        return all;
    };
    const W first = run(false);
    CHECK_FALSE(first.empty());
    CHECK(run(true) == first);
}

TEST_CASE("[pk-drop-previous] A drag ending on a frame with no hits still drops on last frame's target") {
    // Release and Click go to the previous frame's hover (Bevy events.rs:805-809); the drop goes with them, and the
    // DragLeave comes after the DragEnd on every path.
    Rig rig;
    rig.Frame({rig.Place(kTouch)}, {1}, kTouch);
    rig.Frame({rig.Press(kTouch)}, {1}, kTouch);
    rig.Frame({rig.MoveTo({30.0F, 0.0F}, kTouch)}, {2}, kTouch);
    CHECK(rig.Frame({rig.Release(kTouch)}, {}, kTouch) ==
          W{"Out(2)", "Leave(2)", "Release(2)", "Drop(2<1)", "DragEnd(1)", "DragLeave(2<1)"});
}

TEST_CASE("[pk-drop-hit] Drop and DragLeave carry the target's hit of the last frame, not of the frame it was entered") {
    // Bevy inserts the target every frame (events.rs:955-960).
    Rig rig;
    const auto hitsAt = [](Kernel::EntityId e, float depth) {
        return std::vector<PointerHits>{{.pointer = kMouse,
            .order = {},
            .picks = {{e, HitData{.camera = 0, .depth = depth, .position = {}, .normal = {}}}}}};
    };
    rig.Step({rig.Place()}, hitsAt(1, 0.0F));
    rig.Step({rig.Press()}, hitsAt(1, 0.0F));
    rig.Step({rig.MoveTo({30.0F, 0.0F})}, hitsAt(2, 1.0F));
    rig.Step({rig.Place()}, hitsAt(2, 5.0F));
    const std::vector<PickingEvent> events = StepPicking(
        rig.state, {.inputs = std::vector<PointerInput>{rig.Release()}, .hits = hitsAt(2, 6.0F), .lookup = rig.lookup, .settings = rig.settings});
    REQUIRE(Words(events) == W{"Release(2)", "Drop(2<1)", "DragEnd(1)", "DragLeave(2<1)"});
    CHECK(std::get<Dropped>(events[1]).hit.depth == 5.0F);
    CHECK(std::get<DragLeft>(events[3]).hit.depth == 5.0F);
}

TEST_CASE("[pk-out-before-over] Every pointer's Out step comes before any pointer's Over step") {
    // Bevy events.rs:768-770: the touch leaving 5 sends its Out before the mouse coming onto 5 sends its Over.
    Rig rig;
    rig.Step({rig.Place(), rig.Place(kTouch)}, {Rig::HitsOf(kMouse, {}, {}), Rig::HitsOf(kTouch, {}, {5})});
    CHECK(rig.Step({rig.Place(), rig.Place(kTouch)}, {Rig::HitsOf(kMouse, {}, {5}), Rig::HitsOf(kTouch, {}, {})}) ==
          W{"Out(5)", "Leave(5)", "Enter(5)", "Over(5)"});
}

TEST_CASE("[pk-hovered-reparent] IsHovered follows ChildOf as it is this frame") {
    // Bevy update_is_hovered walks the ancestors every frame (hover.rs:470-474).
    Rig rig;
    rig.parent = {{1, 2}};
    rig.Frame({rig.Place()}, {1});
    rig.parent[1] = 3;
    rig.Frame({rig.Place()}, {1});
    CHECK(rig.state.IsHovered(3));
    CHECK_FALSE(rig.state.IsHovered(2));
}

TEST_CASE("[pk-click-count-held] The Click carries the count of its press, however long the press is held") {
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.Release()}, {1});
    rig.now += 100ms;
    CHECK(rig.Frame({rig.Press()}, {1}) == W{"Press(1 2)"});
    rig.now += 2s;
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Click(1 2)", "Release(1)"});
}

TEST_CASE("[pk-capture-unseen] A pointer captured before its first input hovers from that input on, with Enter and Over") {
    Rig rig;
    rig.state.Capture(kMouse, 1, HitData{});
    CHECK(rig.Step({}, {Rig::HitsOf(kMouse, {}, {2})}).empty());
    CHECK(rig.state.Hovered(kMouse).empty());
    CHECK(rig.Frame({rig.Place()}, {2}) == W{"Enter(1)", "Over(1)"});
}

TEST_CASE("[pk-cancel-drag] CancelDrag ends the drag cancelled and leaves the hover; the release then clicks nothing") {
    // Q2 B (Godot's ui_cancel, viewport.cpp:2310-2314): no PointerCancelled, no Out or Leave.
    Rig rig;
    rig.pickable = {{1, kSeeThrough}, {2, kSeeThrough}};
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.MoveTo({30.0F, 0.0F})}, {1, 2});
    CHECK(rig.Frame({rig.CancelDrag()}, {1, 2}) == W{"DragEnd(1 cancel)", "DragLeave(2<1)"});
    CHECK(rig.state.IsDirectlyHovered(1));
    CHECK(rig.state.IsDirectlyHovered(2));
    CHECK_FALSE(rig.state.IsPressed(1));
    CHECK(rig.Frame({rig.Release()}, {1, 2}) == W{"Release(1)", "Release(2)"});
}

TEST_CASE("[pk-cancel-drag-targets] The drag that CancelDrag ends leaves last frame's targets, after its DragEnd") {
    // As a Release or a Cancel (DragEnds): the hover changing in the same frame sends no DragLeave of its own.
    Rig rig;
    rig.pickable = {{1, kSeeThrough}, {2, kSeeThrough}};
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.MoveTo({30.0F, 0.0F})}, {1, 2});
    CHECK(rig.Frame({rig.CancelDrag()}, {1}) == W{"Out(2)", "Leave(2)", "DragEnd(1 cancel)", "DragLeave(2<1)"});
}

TEST_CASE("[pk-cancel-drag-no-drag] CancelDrag with no drag does nothing; the held press still clicks") {
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.Frame({rig.CancelDrag()}, {1}).empty());
    CHECK(rig.state.IsPressed(1));
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Click(1 1)", "Release(1)"});
}

TEST_CASE("[pk-cancel-drag-in-order] CancelDrag ends the drags going at it, in the order of the frame's inputs") {
    // A drag that starts earlier in the same frame ends; one that starts after it goes on.
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.Frame({rig.MoveTo({30.0F, 0.0F}), rig.CancelDrag()}, {1}) ==
          W{"DragStart(1)", "Drag(1)", "Move(1)", "DragEnd(1 cancel)"});
    rig.Frame({rig.Release()}, {1});
    rig.Frame({rig.MoveTo({0.0F, 0.0F})}, {1});
    rig.Frame({rig.Press()}, {1});
    CHECK(rig.Frame({rig.CancelDrag(), rig.MoveTo({30.0F, 0.0F})}, {1}) ==
          W{"DragStart(1)", "Drag(1)", "Move(1)"});
}

TEST_CASE("[pk-leave] Leave: the hover ends and the drag ends cancelled, no PointerCancelled; then the pointer is nowhere") {
    // Q3 B (Bevy's PointerLocation of None, pointer.rs:184-189; its touch pointer despawned, input.rs:285-303).
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.state.Capture(kMouse, 1, HitData{});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.MoveTo({30.0F, 0.0F})}, {2});
    CHECK(rig.Frame({rig.Leave()}, {2}) == W{"Out(1)", "Leave(1)", "DragEnd(1 cancel)"});
    CHECK_FALSE(rig.state.IsPressed(1));
    CHECK_FALSE(rig.state.LocationOf(kMouse).has_value());
    // Forgotten: its hits do not count, its capture is gone.
    CHECK(rig.Frame({}, {2}).empty());
    CHECK(rig.state.Hovered(kMouse).empty());
    // Its next input puts it back, hovering from the hits.
    CHECK(rig.Frame({rig.Place()}, {2}) == W{"Enter(2)", "Over(2)"});
    CHECK(rig.state.LocationOf(kMouse).has_value());
}

TEST_CASE("[pk-leave-drag-targets] The drag that a Leave ends leaves last frame's targets, after its DragEnd") {
    // As CancelDrag ([pk-cancel-drag-targets]): no DragLeave of the Out step before the DragEnd.
    Rig rig;
    rig.pickable = {{1, kSeeThrough}, {2, kSeeThrough}};
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.MoveTo({30.0F, 0.0F})}, {1, 2});
    CHECK(rig.Frame({rig.Leave()}, {1, 2}) ==
          W{"Out(1)", "Leave(1)", "Out(2)", "Leave(2)", "DragEnd(1 cancel)", "DragLeave(2<1)"});
}

TEST_CASE("[pk-leave-not-last] A Leave that is not the frame's last input still ends the presses") {
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    rig.Frame({rig.Press()}, {1});
    rig.Frame({rig.Leave(), rig.Place()}, {1});
    CHECK_FALSE(rig.state.IsPressed(1));
    rig.Frame({rig.Place()}, {1});
    CHECK(rig.Frame({rig.Release()}, {1}) == W{"Release(1)"});
}

TEST_CASE("[pk-leave-then-back] A Leave then another input in one frame: no hover that frame, as a Cancel; then back") {
    // A Cancel or a Leave anywhere in the frame empties the hover for it ([pk-cancel-then-move]).
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    CHECK(rig.Frame({rig.Leave(), rig.Place()}, {1}) == W{"Out(1)", "Leave(1)"});
    CHECK(rig.state.LocationOf(kMouse).has_value());
    CHECK(rig.Frame({rig.Place()}, {1}) == W{"Enter(1)", "Over(1)"});
}

TEST_CASE("[pk-cancel-then-move] A Cancel then a Move in one frame: no hover that frame; the next frame hovers again") {
    Rig rig;
    rig.Frame({rig.Place()}, {1});
    CHECK(rig.Frame({rig.Cancel(), rig.Place()}, {1}) == W{"Out(1)", "Leave(1)", "Cancel(1)"});
    CHECK(rig.Frame({rig.Place()}, {1}) == W{"Enter(1)", "Over(1)"});
}

TEST_CASE("[pk-location-of] LocationOf: where the pointer is; none for one never seen or forgotten after its Leave") {
    Rig rig;
    CHECK_FALSE(rig.state.LocationOf(kTouch).has_value());
    rig.position = {5.0F, 6.0F};
    rig.Frame({rig.Place(kTouch), rig.Place()}, {});
    const std::optional<PointerLocation> touch = rig.state.LocationOf(kTouch);
    REQUIRE(touch.has_value());
    CHECK(touch->position.x == 5.0F);
    CHECK(touch->position.y == 6.0F);
    rig.Frame({rig.Leave()}, {});
    CHECK_FALSE(rig.state.LocationOf(kMouse).has_value());
    CHECK(rig.state.LocationOf(kTouch).has_value());
}

TEST_CASE("[pk-cancel-pointers] CancelPointers: every pointer that is somewhere, as a frame of one Cancel each") {
    Rig rig;
    rig.pickable = {{1, kSeeThrough}, {2, kSeeThrough}};
    const std::vector<PointerHits> hits{Rig::HitsOf(kMouse, {}, {1}), Rig::HitsOf(kTouch, {}, {2})};
    rig.Step({rig.Place(), rig.Place(kTouch)}, hits);
    rig.Step({rig.Press()}, hits);
    rig.Step({rig.MoveTo({30.0F, 0.0F})}, hits);
    const std::vector<PickingEvent> events = CancelPointers(rig.state, rig.lookup);
    CHECK(Words(events) ==
          W{"Out(1)", "Leave(1)", "Out(2)", "Leave(2)", "DragEnd(1 cancel)", "Cancel(1)", "Cancel(2)"});
    CHECK_FALSE(rig.state.IsPressed(1));
    CHECK(rig.state.Hovered(kMouse).empty());
    CHECK(rig.state.Hovered(kTouch).empty());
    CHECK(rig.state.LocationOf(kTouch).has_value());
    // A pointer never seen is not cancelled.
    Rig quiet;
    CHECK(CancelPointers(quiet.state, quiet.lookup).empty());
}
