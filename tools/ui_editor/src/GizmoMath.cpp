#include "ui_editor/GizmoMath.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Scalar.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ui_editor {
namespace {

using GYO::Engine::Math::Vec2;

// Handles sit beside the point they move, so the three never overlap.
constexpr Vec2 kAnchorMinOffset{-9.0F, -9.0F};
constexpr Vec2 kAnchorMaxOffset{9.0F, -9.0F};
constexpr Vec2 kPivotOffset{0.0F, 9.0F};
constexpr float kHitRadiusSquared = 10.0F * 10.0F;
constexpr float kCornerRadiusSquared = 8.0F * 8.0F;
constexpr float kEdgeDistance = 5.0F;

[[nodiscard]] float DistanceSquared(const Vec2 left, const Vec2 right) noexcept {
    const float x = left.x - right.x;
    const float y = left.y - right.y;
    return x * x + y * y;
}

[[nodiscard]] float Lerp(const float from, const float to, const float t) noexcept {
    return from + (to - from) * t;
}

[[nodiscard]] float SnapTo(const float value, const float grid) noexcept {
    return std::round(value / grid) * grid;
}

// The element's rectangle in design pixels from the parent's corner.
struct DesignRect final {
    Vec2 min;
    Vec2 size;
};

[[nodiscard]] Vec2 ParentDesignSize(const GizmoFrame& frame) noexcept {
    const float scale = GYO::Engine::Math::Max(0.001F, frame.designScale);
    return {frame.parentBounds.width / scale, frame.parentBounds.height / scale};
}

// The gyo.ui v1 layout rule (UiLayout): size from the anchors and size_delta,
// the anchor reference from the pivot, and the minimum from the position.
[[nodiscard]] DesignRect Layout(const GizmoRect& rect, const Vec2 parent) noexcept {
    DesignRect result;
    result.size = {parent.x * (rect.anchorMax.x - rect.anchorMin.x) + rect.sizeDelta.x,
        parent.y * (rect.anchorMax.y - rect.anchorMin.y) + rect.sizeDelta.y};
    const Vec2 reference{parent.x * Lerp(rect.anchorMin.x, rect.anchorMax.x, rect.pivot.x),
        parent.y * Lerp(rect.anchorMin.y, rect.anchorMax.y, rect.pivot.y)};
    result.min = {reference.x + rect.position.x - rect.pivot.x * result.size.x,
        reference.y + rect.position.y - rect.pivot.y * result.size.y};
    return result;
}

// The position and size_delta that put rect's anchors and pivot around target.
[[nodiscard]] GizmoRect Solve(GizmoRect rect, const Vec2 parent, const DesignRect& target) noexcept {
    rect.sizeDelta = {target.size.x - parent.x * (rect.anchorMax.x - rect.anchorMin.x),
        target.size.y - parent.y * (rect.anchorMax.y - rect.anchorMin.y)};
    rect.position = {
        target.min.x + rect.pivot.x * target.size.x - parent.x * Lerp(rect.anchorMin.x, rect.anchorMax.x, rect.pivot.x),
        target.min.y + rect.pivot.y * target.size.y - parent.y * Lerp(rect.anchorMin.y, rect.anchorMax.y, rect.pivot.y)};
    return rect;
}

// Which edges a handle moves: -1 the minimum edge, 1 the maximum, 0 neither.
struct EdgeMask final {
    int x{};
    int y{};
};

[[nodiscard]] EdgeMask EdgesOf(const GizmoHandle handle) noexcept {
    switch (handle) {
    case GizmoHandle::Left:
        return {-1, 0};
    case GizmoHandle::Right:
        return {1, 0};
    case GizmoHandle::Top:
        return {0, -1};
    case GizmoHandle::Bottom:
        return {0, 1};
    case GizmoHandle::TopLeft:
        return {-1, -1};
    case GizmoHandle::TopRight:
        return {1, -1};
    case GizmoHandle::BottomLeft:
        return {-1, 1};
    case GizmoHandle::BottomRight:
        return {1, 1};
    case GizmoHandle::AnchorMin:
    case GizmoHandle::AnchorMax:
    case GizmoHandle::Pivot:
    case GizmoHandle::Move:
        return {};
    }
    GYO_UNREACHABLE();
}

// Moves one axis's minimum or maximum edge by delta, snapped when it moved,
// and keeps it from crossing the other edge.
void MoveEdge(float& min, float& size, const int edge, const float delta, const GizmoSnap& snap) noexcept {
    if (edge == 0) {
        return;
    }
    const bool snapped = snap.enabled && snap.gridSize > 0.0F && delta != 0.0F;
    const float max = min + size;
    if (edge < 0) {
        float moved = min + delta;
        if (snapped) {
            moved = SnapTo(moved, snap.gridSize);
        }
        min = GYO::Engine::Math::Min(moved, max);
        size = max - min;
    } else {
        float moved = max + delta;
        if (snapped) {
            moved = SnapTo(moved, snap.gridSize);
        }
        size = GYO::Engine::Math::Max(moved, min) - min;
    }
}

// The anchor value after a drag of delta design pixels along one axis.
[[nodiscard]] float DragAnchor(const float value, const float delta, const float parent, const GizmoSnap& snap) noexcept {
    float pixels = value * parent + delta;
    if (snap.enabled && snap.gridSize > 0.0F && delta != 0.0F) {
        pixels = SnapTo(pixels, snap.gridSize);
    }
    return GYO::Engine::Math::Clamp(pixels / GYO::Engine::Math::Max(0.001F, parent), 0.0F, 1.0F);
}

} // namespace

GizmoPoints ComputeGizmoPoints(const GizmoFrame& frame) noexcept {
    const GYO::Engine::Math::Rect& parent = frame.parentBounds;
    const GYO::Engine::Math::Rect& element = frame.elementBounds;
    GizmoPoints points;
    points.anchorMinLogical = {parent.x + frame.rect.anchorMin.x * parent.width,
        parent.y + frame.rect.anchorMin.y * parent.height};
    points.anchorMaxLogical = {parent.x + frame.rect.anchorMax.x * parent.width,
        parent.y + frame.rect.anchorMax.y * parent.height};
    points.pivotLogical = {element.x + frame.rect.pivot.x * element.width,
        element.y + frame.rect.pivot.y * element.height};
    points.anchorMinHandle = points.anchorMinLogical + kAnchorMinOffset;
    points.anchorMaxHandle = points.anchorMaxLogical + kAnchorMaxOffset;
    points.pivotHandle = points.pivotLogical + kPivotOffset;
    return points;
}

std::optional<GizmoHandle> HitGizmoHandle(const GizmoFrame& frame, const Vec2 mouse, const bool bodyOnTop) noexcept {
    const GizmoPoints points = ComputeGizmoPoints(frame);
    const GYO::Engine::Math::Rect& element = frame.elementBounds;
    const float left = element.x;
    const float top = element.y;
    const float right = element.x + element.width;
    const float bottom = element.y + element.height;

    std::optional<GizmoHandle> hit;
    float best = kHitRadiusSquared;
    const auto consider = [&](const GizmoHandle handle, const Vec2 position, const float radiusSquared) {
        const float distance = DistanceSquared(mouse, position);
        if (distance <= radiusSquared && distance <= best) {
            best = distance;
            hit = handle;
        }
    };
    consider(GizmoHandle::AnchorMin, points.anchorMinHandle, kHitRadiusSquared);
    consider(GizmoHandle::AnchorMax, points.anchorMaxHandle, kHitRadiusSquared);
    consider(GizmoHandle::Pivot, points.pivotHandle, kHitRadiusSquared);
    consider(GizmoHandle::TopLeft, {left, top}, kCornerRadiusSquared);
    consider(GizmoHandle::TopRight, {right, top}, kCornerRadiusSquared);
    consider(GizmoHandle::BottomLeft, {left, bottom}, kCornerRadiusSquared);
    consider(GizmoHandle::BottomRight, {right, bottom}, kCornerRadiusSquared);
    if (hit.has_value()) {
        return hit;
    }

    const bool withinX = mouse.x >= left && mouse.x <= right;
    const bool withinY = mouse.y >= top && mouse.y <= bottom;
    if (withinX && std::abs(mouse.y - top) <= kEdgeDistance) {
        return GizmoHandle::Top;
    }
    if (withinX && std::abs(mouse.y - bottom) <= kEdgeDistance) {
        return GizmoHandle::Bottom;
    }
    if (withinY && std::abs(mouse.x - left) <= kEdgeDistance) {
        return GizmoHandle::Left;
    }
    if (withinY && std::abs(mouse.x - right) <= kEdgeDistance) {
        return GizmoHandle::Right;
    }
    if (bodyOnTop && withinX && withinY) {
        return GizmoHandle::Move;
    }
    return std::nullopt;
}

GizmoRect DragGizmo(const GizmoHandle handle, const GizmoFrame& start, const Vec2 grab, const Vec2 mouse,
    const GizmoSnap& snap, const GizmoModifiers& modifiers) noexcept {
    const float designScale = GYO::Engine::Math::Max(0.001F, start.designScale);
    const Vec2 delta{(mouse.x - grab.x) / designScale, (mouse.y - grab.y) / designScale};
    const Vec2 parent = ParentDesignSize(start);
    const DesignRect original = Layout(start.rect, parent);
    GizmoRect rect = start.rect;

    switch (handle) {
    case GizmoHandle::Move: {
        // Only position changes, so size_delta keeps its exact value.
        Vec2 min = original.min + delta;
        if (snap.enabled && snap.gridSize > 0.0F) {
            min.x = delta.x != 0.0F ? SnapTo(min.x, snap.gridSize) : min.x;
            min.y = delta.y != 0.0F ? SnapTo(min.y, snap.gridSize) : min.y;
        }
        rect.position = rect.position + (min - original.min);
        return rect;
    }
    case GizmoHandle::AnchorMin:
    case GizmoHandle::AnchorMax: {
        const bool minimum = handle == GizmoHandle::AnchorMin;
        Vec2& moved = minimum ? rect.anchorMin : rect.anchorMax;
        Vec2& other = minimum ? rect.anchorMax : rect.anchorMin;
        moved = {DragAnchor(moved.x, delta.x, parent.x, snap), DragAnchor(moved.y, delta.y, parent.y, snap)};
        // The dragged anchor pushes the other one instead of stopping at it.
        other = minimum ? Vec2{GYO::Engine::Math::Max(other.x, moved.x), GYO::Engine::Math::Max(other.y, moved.y)}
                        : Vec2{GYO::Engine::Math::Min(other.x, moved.x), GYO::Engine::Math::Min(other.y, moved.y)};
        return Solve(rect, parent, original);
    }
    case GizmoHandle::Pivot: {
        const Vec2 size{GYO::Engine::Math::Max(0.001F, original.size.x), GYO::Engine::Math::Max(0.001F, original.size.y)};
        float x = rect.pivot.x * size.x + delta.x;
        float y = rect.pivot.y * size.y + delta.y;
        if (snap.enabled && snap.gridSize > 0.0F) {
            x = delta.x != 0.0F ? SnapTo(x, snap.gridSize) : x;
            y = delta.y != 0.0F ? SnapTo(y, snap.gridSize) : y;
        }
        rect.pivot = {GYO::Engine::Math::Clamp(x / size.x, 0.0F, 1.0F), GYO::Engine::Math::Clamp(y / size.y, 0.0F, 1.0F)};
        return Solve(rect, parent, original);
    }
    case GizmoHandle::Left:
    case GizmoHandle::Right:
    case GizmoHandle::Top:
    case GizmoHandle::Bottom:
    case GizmoHandle::TopLeft:
    case GizmoHandle::TopRight:
    case GizmoHandle::BottomLeft:
    case GizmoHandle::BottomRight: {
        const EdgeMask edges = EdgesOf(handle);
        DesignRect target = original;
        MoveEdge(target.min.x, target.size.x, edges.x, delta.x, snap);
        MoveEdge(target.min.y, target.size.y, edges.y, delta.y, snap);
        if (modifiers.keepAspect && edges.x != 0 && edges.y != 0 && original.size.x > 0.0F &&
            original.size.y > 0.0F) {
            // The axis that changed more sets one factor for both; the opposite
            // corner stays.
            const float scaleX = target.size.x / original.size.x;
            const float scaleY = target.size.y / original.size.y;
            const float scale = std::abs(scaleX - 1.0F) >= std::abs(scaleY - 1.0F) ? scaleX : scaleY;
            target.size = {original.size.x * scale, original.size.y * scale};
            target.min = {edges.x < 0 ? original.min.x + original.size.x - target.size.x : original.min.x,
                edges.y < 0 ? original.min.y + original.size.y - target.size.y : original.min.y};
        }
        if (modifiers.fromCenter) {
            // The dragged side's change applies to both sides of the centre.
            const auto mirror = [](float& min, float& size, const float originalMin, const float originalSize) {
                const float center = originalMin + originalSize * 0.5F;
                size = GYO::Engine::Math::Max(0.0F, originalSize + 2.0F * (size - originalSize));
                min = center - size * 0.5F;
            };
            if (edges.x != 0) mirror(target.min.x, target.size.x, original.min.x, original.size.x);
            if (edges.y != 0) mirror(target.min.y, target.size.y, original.min.y, original.size.y);
        }
        // Same as Solve with the anchors unchanged, written as a change so the
        // untouched axis keeps its exact values.
        const Vec2 minChange = target.min - original.min;
        const Vec2 sizeChange = target.size - original.size;
        rect.sizeDelta = rect.sizeDelta + sizeChange;
        rect.position = {rect.position.x + minChange.x + rect.pivot.x * sizeChange.x,
            rect.position.y + minChange.y + rect.pivot.y * sizeChange.y};
        return rect;
    }
    }
    GYO_UNREACHABLE();
}

std::optional<std::string_view> GizmoUnsupported(const GYO::Engine::Ui::UiRectTransform& rect) noexcept {
    const auto any = [](const auto& axes) {
        return std::any_of(axes.begin(), axes.end(), [](const auto& axis) { return axis.has_value(); });
    };
    if (any(rect.anchorMinSources) || any(rect.anchorMaxSources)) return "its anchors are read from a binding or a list item";
    if (any(rect.positionSources)) return "its position is read from a binding or a list item";
    if (rect.fitContent && ((*rect.fitContent)[0] || (*rect.fitContent)[1])) return "it is sized by its content";
    if (any(rect.minSize) || any(rect.maxSize)) return "its size is held within limits";
    return std::nullopt;
}

} // namespace ui_editor
