#pragma once

// The pointer events (docs/architecture/target/v2/picking.zh-Hant.md; Bevy bevy_picking events.rs:173-560, names in
// the past tense). One type serves both roads (Design Invariant PK-4): world_picking writes each as a Message and
// triggers it at its target; a type that declares PropagateAlong goes up ChildOf from the target, PointerEntered and
// PointerLeft do not (Bevy's without_propagate, events.rs:97-104).

#include <cstdint>
#include <variant>
#include <vector>

#include "engine/kernel/Relationship.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/picking/Pointer.hpp"

namespace GYO::Engine::Picking {

// What every event carries. path: the target's ancestors along ChildOf, parent first, root last; it ends where an
// ancestor repeats (ChildOf may have a cycle) and is empty when the target is gone.
struct PointerEventHead final {
    PointerId pointer;
    PointerLocation location;
    Kernel::EntityId target = 0;
    std::vector<Kernel::EntityId> path;
};

// The topmost hovered set gained the target (Bevy PointerOver).
struct PointerWentOver final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    HitData hit;
};

// The topmost hovered set lost the target (Bevy PointerOut).
struct PointerWentOut final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    HitData hit;
};

// The pointer came onto the target or one of its descendants, and was on neither before (Bevy PointerEnter).
// directlyHovered: the target itself is hovered (Bevy is_in_bounds).
struct PointerEntered final {
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    HitData hit;
    bool directlyHovered = false;
};

// The pointer left the target and all its descendants (Bevy PointerLeave). directlyHovered: the target itself was
// hovered (Bevy was_in_bounds).
struct PointerLeft final {
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    HitData hit;
    bool directlyHovered = false;
};

struct PointerPressed final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    HitData hit;
    std::uint8_t count = 0; // 1, 2, 3... for presses within the multi-click interval
};

struct PointerReleased final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    HitData hit;
};

// Released on the entity the press started on, without the press having become a drag.
struct PointerClicked final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    HitData hit;
    Time::Duration duration{}; // from the press
    std::uint8_t count = 0;
};

struct PointerMoved final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    HitData hit;
    Math::Vec2 delta{};
};

// A press moved further than the drag threshold from where it started. modifiers: those of that move.
struct DragStarted final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    HitData hit;
    Input::KeyModifiers modifiers{};
};

struct Dragged final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    Math::Vec2 distance{}; // from where the press started
    Math::Vec2 delta{};    // from the last Dragged
};

// The drag ended: released (cancelled false) or the pointer was cancelled (cancelled true, no Dropped).
struct DragEnded final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    Math::Vec2 distance{};
    bool cancelled = false;
};

// Something dragged (never the target itself) came onto the target.
struct DragEntered final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dragged = 0;
    HitData hit;
};

struct DraggedOver final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dragged = 0;
    HitData hit;
};

struct DragLeft final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dragged = 0;
    HitData hit;
};

// A drag was released on the target.
struct Dropped final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dropped = 0;
    HitData hit;
};

// The pointer was cancelled; the last event of that cancel (Bevy events.rs:786-787).
struct PointerCancelled final {
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerEventHead head;
    HitData hit;
};

using PickingEvent = std::variant<PointerWentOver, PointerWentOut, PointerEntered, PointerLeft, PointerPressed,
    PointerReleased, PointerClicked, PointerMoved, DragStarted, Dragged, DragEnded, DragEntered, DraggedOver, DragLeft,
    Dropped, PointerCancelled>;

} // namespace GYO::Engine::Picking
