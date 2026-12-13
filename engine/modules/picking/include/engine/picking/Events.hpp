#pragma once

// The pointer events (docs/architecture/target/v2/picking.zh-Hant.md; Bevy bevy_picking events.rs:173-560, names in
// the past tense). Each event derives the fields every event has from PointerEventHead and carries kName, the name it
// is registered under. world_picking triggers each event at its target and writes it, inside a PickingMessage, as a
// Message (Design Invariant PK-4); a type that declares PropagateAlong goes up ChildOf from the target, PointerEntered
// and PointerLeft do not (Bevy's without_propagate, events.rs:97-104). Pass an event as its own type or as a
// PickingEvent, never as a PointerEventHead by value: that copies only the head.

#include <cstdint>
#include <string_view>
#include <variant>
#include <vector>

#include "engine/kernel/Relationship.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/picking/Pointer.hpp"

namespace GYO::Engine::Picking {

// What every event carries; the events derive from it. path: the target's ancestors along ChildOf, parent first, root
// last; it ends where an ancestor repeats (ChildOf may have a cycle) and is empty when the target is gone.
struct PointerEventHead {
    static constexpr bool kInSummary = false;  // every event: none is kept, so none is in World::Summary
    PointerId pointer;
    PointerLocation location;
    Kernel::EntityId target = 0;
    std::vector<Kernel::EntityId> path;
};

// The topmost hovered set gained the target (Bevy PointerOver).
struct PointerWentOver final : PointerEventHead {
    static constexpr std::string_view kName = "PointerWentOver";
    using PropagateAlong = Kernel::ChildOf;
    HitData hit;
};

// The topmost hovered set lost the target (Bevy PointerOut).
struct PointerWentOut final : PointerEventHead {
    static constexpr std::string_view kName = "PointerWentOut";
    using PropagateAlong = Kernel::ChildOf;
    HitData hit;
};

// The pointer came onto the target or one of its descendants, and was on neither before (Bevy PointerEnter).
// directlyHovered: the target itself is hovered (Bevy is_in_bounds).
struct PointerEntered final : PointerEventHead {
    static constexpr std::string_view kName = "PointerEntered";
    HitData hit;
    bool directlyHovered = false;
};

// The pointer left the target and all its descendants (Bevy PointerLeave). directlyHovered: the target itself was
// hovered (Bevy was_in_bounds).
struct PointerLeft final : PointerEventHead {
    static constexpr std::string_view kName = "PointerLeft";
    HitData hit;
    bool directlyHovered = false;
};

struct PointerPressed final : PointerEventHead {
    static constexpr std::string_view kName = "PointerPressed";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    HitData hit;
    std::uint8_t count = 0; // 1, 2, 3... for presses within the multi-click interval
};

struct PointerReleased final : PointerEventHead {
    static constexpr std::string_view kName = "PointerReleased";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    HitData hit;
};

// Released on the entity the press started on, without the press having become a drag.
struct PointerClicked final : PointerEventHead {
    static constexpr std::string_view kName = "PointerClicked";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    HitData hit;
    Time::Duration duration{}; // from the press
    std::uint8_t count = 0;
};

struct PointerMoved final : PointerEventHead {
    static constexpr std::string_view kName = "PointerMoved";
    using PropagateAlong = Kernel::ChildOf;
    HitData hit;
    Math::Vec2 delta{};
};

// A press moved further than the drag threshold from where it started. modifiers: those of that move.
struct DragStarted final : PointerEventHead {
    static constexpr std::string_view kName = "DragStarted";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    HitData hit;
    Input::KeyModifiers modifiers{};
};

struct Dragged final : PointerEventHead {
    static constexpr std::string_view kName = "Dragged";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    Math::Vec2 distance{}; // from where the press started
    Math::Vec2 delta{};    // from the last Dragged
};

// The drag ended: released (cancelled false) or the pointer was cancelled (cancelled true, no Dropped).
struct DragEnded final : PointerEventHead {
    static constexpr std::string_view kName = "DragEnded";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    Math::Vec2 distance{};
    bool cancelled = false;
};

// Something dragged (never the target itself) came onto the target.
struct DragEntered final : PointerEventHead {
    static constexpr std::string_view kName = "DragEntered";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dragged = 0;
    HitData hit;
};

struct DraggedOver final : PointerEventHead {
    static constexpr std::string_view kName = "DraggedOver";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dragged = 0;
    HitData hit;
};

struct DragLeft final : PointerEventHead {
    static constexpr std::string_view kName = "DragLeft";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dragged = 0;
    HitData hit;
};

// A drag was released on the target.
struct Dropped final : PointerEventHead {
    static constexpr std::string_view kName = "Dropped";
    using PropagateAlong = Kernel::ChildOf;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dropped = 0;
    HitData hit;
};

// The pointer was cancelled; the last event of that cancel (Bevy events.rs:786-787).
struct PointerCancelled final : PointerEventHead {
    static constexpr std::string_view kName = "PointerCancelled";
    using PropagateAlong = Kernel::ChildOf;
    HitData hit;
};

using PickingEvent = std::variant<PointerWentOver, PointerWentOut, PointerEntered, PointerLeft, PointerPressed,
    PointerReleased, PointerClicked, PointerMoved, DragStarted, Dragged, DragEnded, DragEntered, DraggedOver, DragLeft,
    Dropped, PointerCancelled>;

// The Message road: one Message type for all the events, in the order StepPicking returned them, so that a reader
// sees one frame's events of every pointer in order.
struct PickingMessage final {
    static constexpr bool kInSummary = false;
    PickingEvent event;
};

} // namespace GYO::Engine::Picking
