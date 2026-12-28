// The canvas gizmo's rule (GizmoMath), copied from master's EditorCoreTests.cpp (origin/master 3b411e218,
// tests/ui_editor/EditorCoreTests.cpp:380-609) with its expectations unchanged: master's Expect became doctest's
// CHECK_MESSAGE. Whether world_ui lays an element out where the gizmo says is checked with the window, against the
// layout world_ui computes.
#include "doctest/doctest.h"

#include "ui_editor/GizmoMath.hpp"

#include <array>
#include <cmath>
#include <cstddef>

using namespace ui_editor;
using GYO::Engine::Math::Rect;
using GYO::Engine::Math::Vec2;

namespace {

constexpr Vec2 kParentDesignSize{1280.0F, 720.0F};

// The element's rectangle in design pixels from the parent's corner, by the
// gyo.ui v1 layout rule.
Rect DesignRect(const GizmoRect& rect) {
    const Vec2 size{kParentDesignSize.x * (rect.anchorMax.x - rect.anchorMin.x) + rect.sizeDelta.x,
        kParentDesignSize.y * (rect.anchorMax.y - rect.anchorMin.y) + rect.sizeDelta.y};
    const Vec2 reference{
        kParentDesignSize.x * (rect.anchorMin.x + (rect.anchorMax.x - rect.anchorMin.x) * rect.pivot.x),
        kParentDesignSize.y * (rect.anchorMin.y + (rect.anchorMax.y - rect.anchorMin.y) * rect.pivot.y)};
    return {reference.x + rect.position.x - rect.pivot.x * size.x,
        reference.y + rect.position.y - rect.pivot.y * size.y, size.x, size.y};
}

GizmoFrame MakeFrame(const GizmoRect& rect, const float scale = 1.0F) {
    const Rect element = DesignRect(rect);
    return {{0.0F, 0.0F, kParentDesignSize.x * scale, kParentDesignSize.y * scale},
        {element.x * scale, element.y * scale, element.width * scale, element.height * scale}, rect, scale};
}

// Point anchors at the canvas centre; the element is 520,324 240x72.
const GizmoRect kCentered{{0.5F, 0.5F}, {0.5F, 0.5F}, {0.5F, 0.5F}, {0.0F, 0.0F}, {240.0F, 72.0F}};
// The lobby buttons: point anchors at the top-left corner; 220,238 840x48.
const GizmoRect kLobby{{0.0F, 0.0F}, {0.0F, 0.0F}, {0.0F, 0.0F}, {220.0F, 238.0F}, {840.0F, 48.0F}};
// Stretched anchors with a 20 px margin; 20,20 1240x680.
const GizmoRect kStretch{{0.0F, 0.0F}, {1.0F, 1.0F}, {0.5F, 0.5F}, {0.0F, 0.0F}, {-40.0F, -40.0F}};

GizmoRect Drag(const GizmoHandle handle, const GizmoFrame& frame, const Vec2 delta, const GizmoSnap snap = {}) {
    constexpr Vec2 grab{100.0F, 100.0F};
    return DragGizmo(handle, frame, grab, grab + delta, snap);
}

bool Near(const Vec2 value, const float x, const float y) {
    return std::abs(value.x - x) < 1e-5F && std::abs(value.y - y) < 1e-5F;
}

bool Near(const Rect value, const Rect expected) {
    return std::abs(value.x - expected.x) < 1e-3F && std::abs(value.y - expected.y) < 1e-3F &&
        std::abs(value.width - expected.width) < 1e-3F && std::abs(value.height - expected.height) < 1e-3F;
}

bool SameAnchors(const GizmoRect& left, const GizmoRect& right) {
    return Near(left.anchorMin, right.anchorMin.x, right.anchorMin.y) &&
        Near(left.anchorMax, right.anchorMax.x, right.anchorMax.y) &&
        Near(left.pivot, right.pivot.x, right.pivot.y);
}

} // namespace

TEST_CASE("The gizmo grabs the handle under the mouse") {
    const GizmoFrame lobby = MakeFrame(kLobby);
    const GizmoPoints points = ComputeGizmoPoints(lobby);
    CHECK_MESSAGE((Near(points.anchorMinHandle, -9.0F, -9.0F) && Near(points.anchorMaxHandle, 9.0F, -9.0F)),
        "point anchors put both anchor handles beside the parent corner, not the element");
    CHECK_MESSAGE((Near(points.pivotHandle, 220.0F, 247.0F)), "the pivot handle sits below the pivot");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {9.0F, -9.0F}, false) == GizmoHandle::AnchorMax), "a click on a handle grabs it");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {0.0F, -9.0F}, false) == GizmoHandle::AnchorMax),
        "a tie between the anchor handles goes to anchor max");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {220.0F, 238.0F}, true) == GizmoHandle::TopLeft),
        "a corner nearer than the pivot handle is grabbed");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {1060.0F, 286.0F}, true) == GizmoHandle::BottomRight), "the far corner is grabbed");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {600.0F, 240.0F}, true) == GizmoHandle::Top), "near the top edge grabs it");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {600.0F, 284.0F}, true) == GizmoHandle::Bottom), "near the bottom edge grabs it");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {1058.0F, 262.0F}, true) == GizmoHandle::Right), "near the right edge grabs it");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {222.0F, 270.0F}, true) == GizmoHandle::Left), "near the left edge grabs it");
    CHECK_MESSAGE((HitGizmoHandle(lobby, {600.0F, 262.0F}, true) == GizmoHandle::Move),
        "inside the element on top grabs the body");
    CHECK_MESSAGE((!HitGizmoHandle(lobby, {600.0F, 262.0F}, false).has_value()),
        "inside the element under a child grabs nothing, so the child can be selected");
    CHECK_MESSAGE((!HitGizmoHandle(lobby, {600.0F, 400.0F}, true).has_value()), "away from the element grabs nothing");
}

// The reported defect (ui-editor-review.md S-5): with equal anchors each
// anchor handle moved in only one direction per axis.
TEST_CASE("Dragging an anchor keeps the element's rectangle") {
    const GizmoFrame centered = MakeFrame(kCentered);
    const Rect centeredRect{520.0F, 324.0F, 240.0F, 72.0F};
    GizmoRect dragged = Drag(GizmoHandle::AnchorMax, centered, {0.0F, -50.0F});
    CHECK_MESSAGE((Near(dragged.anchorMax, 0.5F, 0.5F - 50.0F / 720.0F) && Near(dragged.anchorMin, 0.5F, 0.5F - 50.0F / 720.0F)),
        "equal anchors move up together from anchor max");
    CHECK_MESSAGE((Near(DesignRect(dragged), centeredRect)), "moving the anchors keeps the element's rectangle");
    dragged = Drag(GizmoHandle::AnchorMin, centered, {0.0F, 50.0F});
    CHECK_MESSAGE((Near(dragged.anchorMin, 0.5F, 0.5F + 50.0F / 720.0F) && Near(dragged.anchorMax, 0.5F, 0.5F + 50.0F / 720.0F)),
        "equal anchors move down together from anchor min");
    CHECK_MESSAGE((Near(DesignRect(dragged), centeredRect)), "moving the anchors down keeps the rectangle");
    dragged = Drag(GizmoHandle::AnchorMax, centered, {50.0F, 50.0F});
    CHECK_MESSAGE((Near(dragged.anchorMin, 0.5F, 0.5F) && Near(dragged.anchorMax, 0.5F + 50.0F / 1280.0F, 0.5F + 50.0F / 720.0F)),
        "dragging anchor max away from anchor min splits them");
    CHECK_MESSAGE((Near(DesignRect(dragged), centeredRect)), "splitting the anchors keeps the rectangle");

    const GizmoFrame lobby = MakeFrame(kLobby);
    dragged = Drag(GizmoHandle::AnchorMin, lobby, {50.0F, 50.0F});
    CHECK_MESSAGE((Near(dragged.anchorMin, 50.0F / 1280.0F, 50.0F / 720.0F) && Near(dragged.anchorMax, 50.0F / 1280.0F, 50.0F / 720.0F)),
        "anchor min at the corner pushes anchor max along");
    CHECK_MESSAGE((Near(dragged.position, 170.0F, 188.0F) && Near(DesignRect(dragged), {220.0F, 238.0F, 840.0F, 48.0F})),
        "position compensates the anchor move");
    dragged = Drag(GizmoHandle::AnchorMax, lobby, {0.0F, -50.0F});
    CHECK_MESSAGE((Near(dragged.anchorMax, 0.0F, 0.0F) && Near(dragged.position, 220.0F, 238.0F)),
        "anchors stay inside the parent");
    CHECK_MESSAGE((Near(Drag(GizmoHandle::AnchorMax, centered, {1000.0F, 0.0F}).anchorMax, 1.0F, 0.5F)),
        "anchor max stops at the parent's right edge");
}

TEST_CASE("The body moves and the edges and corners resize") {
    const GizmoFrame lobby = MakeFrame(kLobby);
    GizmoRect dragged = Drag(GizmoHandle::Move, lobby, {13.0F, -7.0F});
    CHECK_MESSAGE((Near(dragged.position, 233.0F, 231.0F) && Near(dragged.sizeDelta, 840.0F, 48.0F) && SameAnchors(dragged, kLobby)),
        "the body moves position only");

    const GizmoFrame centered = MakeFrame(kCentered);
    dragged = Drag(GizmoHandle::Right, centered, {30.0F, 5.0F});
    CHECK_MESSAGE((Near(DesignRect(dragged), {520.0F, 324.0F, 270.0F, 72.0F}) && SameAnchors(dragged, kCentered)),
        "the right edge resizes and the left edge stays");
    CHECK_MESSAGE((Near(DesignRect(Drag(GizmoHandle::Left, centered, {300.0F, 0.0F})), {760.0F, 324.0F, 0.0F, 72.0F})),
        "the left edge stops at the right edge");
    CHECK_MESSAGE((Near(DesignRect(Drag(GizmoHandle::TopLeft, centered, {-10.0F, -20.0F})), {510.0F, 304.0F, 250.0F, 92.0F})),
        "a corner moves both of its edges");
    CHECK_MESSAGE((Near(DesignRect(Drag(GizmoHandle::Bottom, centered, {40.0F, 8.0F})), {520.0F, 324.0F, 240.0F, 80.0F})),
        "an edge ignores the other axis");

    dragged = Drag(GizmoHandle::Right, MakeFrame(kStretch), {-40.0F, 0.0F});
    CHECK_MESSAGE((Near(DesignRect(dragged), {20.0F, 20.0F, 1200.0F, 680.0F}) && Near(dragged.sizeDelta, -80.0F, -40.0F)),
        "stretched anchors stay and size_delta takes the change");
    CHECK_MESSAGE((Near(DesignRect(Drag(GizmoHandle::Move, MakeFrame(kLobby, 2.0F), {20.0F, 0.0F})), {230.0F, 238.0F, 840.0F, 48.0F})),
        "screen pixels become design pixels at the design scale");
}

TEST_CASE("Snap rounds what the drag moved, and the pivot stays in the element") {
    const GizmoSnap grid{true, 8.0F};
    // 220 + 13 = 233 snaps to 232; the top edge (238, off the grid) did not move.
    CHECK_MESSAGE((Near(Drag(GizmoHandle::Move, MakeFrame(kLobby), {13.0F, 0.0F}, grid).position, 232.0F, 238.0F)),
        "snap rounds only the moved axis of the body");
    // At scale 2, 13 screen px is 6.5 design px: 226.5 snaps to 224.
    CHECK_MESSAGE((Near(Drag(GizmoHandle::Move, MakeFrame(kLobby, 2.0F), {13.0F, 0.0F}, grid).position, 224.0F, 238.0F)),
        "snap uses the grid in design pixels");
    const GizmoFrame centered = MakeFrame(kCentered);
    CHECK_MESSAGE((Near(DesignRect(Drag(GizmoHandle::Right, centered, {13.0F, 0.0F}, grid)), {520.0F, 324.0F, 256.0F, 72.0F})),
        "snap rounds the moved edge: 773 to 776");
    GizmoRect dragged = Drag(GizmoHandle::AnchorMax, centered, {13.0F, 0.0F}, grid);
    CHECK_MESSAGE((Near(dragged.anchorMax, 656.0F / 1280.0F, 0.5F) && Near(dragged.anchorMin, 0.5F, 0.5F)),
        "snap rounds the anchor to the grid: 653 to 656");

    dragged = Drag(GizmoHandle::Pivot, centered, {-60.0F, -18.0F});
    CHECK_MESSAGE((Near(dragged.pivot, 0.25F, 0.25F)), "pivot moves relative to the element's own bounds");
    CHECK_MESSAGE((Near(dragged.position, -60.0F, -18.0F) && Near(DesignRect(dragged), {520.0F, 324.0F, 240.0F, 72.0F})),
        "moving the pivot keeps the rectangle");
    CHECK_MESSAGE((Near(Drag(GizmoHandle::Pivot, centered, {500.0F, 0.0F}).pivot, 1.0F, 0.5F)), "pivot stays inside the element");
}

TEST_CASE("Alt resizes around the centre and Shift keeps the aspect") {
    const GizmoFrame centered = MakeFrame(kCentered);
    constexpr Vec2 grab{100.0F, 100.0F};
    const auto drag = [&](const GizmoHandle handle, const Vec2 delta, const GizmoModifiers modifiers) {
        return DesignRect(DragGizmo(handle, centered, grab, grab + delta, {}, modifiers));
    };
    constexpr GizmoModifiers center{.fromCenter = true};
    constexpr GizmoModifiers aspect{.keepAspect = true};
    constexpr GizmoModifiers both{.fromCenter = true, .keepAspect = true};
    CHECK_MESSAGE((Near(drag(GizmoHandle::Right, {30.0F, 0.0F}, center), {490.0F, 324.0F, 300.0F, 72.0F})),
        "Alt on an edge moves the opposite edge the other way");
    CHECK_MESSAGE((Near(drag(GizmoHandle::TopLeft, {-10.0F, -20.0F}, center), {510.0F, 304.0F, 260.0F, 112.0F})),
        "Alt on a corner resizes around the centre");
    CHECK_MESSAGE((Near(drag(GizmoHandle::BottomRight, {60.0F, 5.0F}, aspect), {520.0F, 324.0F, 300.0F, 90.0F})),
        "Shift on a corner scales both axes by the larger change");
    CHECK_MESSAGE((Near(drag(GizmoHandle::TopLeft, {-60.0F, 0.0F}, aspect), {460.0F, 306.0F, 300.0F, 90.0F})),
        "Shift keeps the opposite corner");
    CHECK_MESSAGE((Near(drag(GizmoHandle::Right, {30.0F, 0.0F}, aspect), {520.0F, 324.0F, 270.0F, 72.0F})),
        "Shift does not change an edge drag");
    CHECK_MESSAGE((Near(drag(GizmoHandle::BottomRight, {60.0F, 5.0F}, both), {460.0F, 306.0F, 360.0F, 108.0F})),
        "Alt and Shift together scale around the centre");
    CHECK_MESSAGE((Near(drag(GizmoHandle::Left, {300.0F, 0.0F}, center), {640.0F, 324.0F, 0.0F, 72.0F})),
        "Alt stops at zero width at the centre");
}

TEST_CASE("The gizmo leaves alone an element world_ui lays out by members it does not hold") {
    namespace Ui = GYO::Engine::Ui;
    Ui::UiRectTransform rect;
    CHECK_FALSE(GizmoUnsupported(rect));
    rect.fitContent = std::array<bool, 2>{false, false};
    CHECK_MESSAGE(!GizmoUnsupported(rect), "fit_content written as neither axis sizes nothing by content");
    for (const std::size_t axis : {std::size_t{0}, std::size_t{1}}) {
        Ui::UiRectTransform source;
        source.positionSources[axis] = Ui::UiValueReference{Ui::UiValueReferenceKind::Binding, "binding.x"};
        CHECK_MESSAGE(GizmoUnsupported(source), "a position read from a binding");
        for (const auto sources : {&Ui::UiRectTransform::anchorMinSources, &Ui::UiRectTransform::anchorMaxSources}) {
            Ui::UiRectTransform anchor;
            (anchor.*sources)[axis] = Ui::UiValueReference{Ui::UiValueReferenceKind::Binding, "binding.x"};
            CHECK_MESSAGE(GizmoUnsupported(anchor), "an anchor read from a binding");
        }
        Ui::UiRectTransform fit;
        fit.fitContent = std::array<bool, 2>{axis == 0, axis == 1};
        CHECK_MESSAGE(GizmoUnsupported(fit), "a size from the content");
        Ui::UiRectTransform least;
        least.minSize[axis] = 10.0F;
        CHECK_MESSAGE(GizmoUnsupported(least), "a size held above a limit");
        Ui::UiRectTransform most;
        most.maxSize[axis] = 10.0F;
        CHECK_MESSAGE(GizmoUnsupported(most), "a size held below a limit");
    }
}
