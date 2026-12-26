#pragma once

// What StepPicking keeps between frames, and what the rest reads of it (docs/architecture/target/v2/picking.zh-Hant.md;
// Bevy's HoverMap, PreviousHoverMap, PointerCaptureMap and PointerState). Only StepPicking, CancelPointers, Capture and
// ReleaseCapture change it.

#include <array>
#include <optional>
#include <span>
#include <vector>

#include "engine/picking/Hits.hpp"
#include "engine/picking/Pointer.hpp"

namespace GYO::Engine::Picking {

namespace detail {

struct Press final {
    Kernel::EntityId entity = 0;
    PointerLocation location;
    Time::TimePoint time{};
    HitData hit;
    std::uint8_t count = 0; // the click count, settled at the press
};

struct ClickCount final {
    Kernel::EntityId entity = 0;
    Time::TimePoint time{};
    std::uint8_t count = 0;
};

struct Drag final {
    Kernel::EntityId entity = 0;
    Math::Vec2 start{};
    Math::Vec2 latest{};
};

// One button of one pointer (Bevy's PointerButtonState, events.rs:619-640), each list in the order it grew.
struct ButtonState final {
    std::vector<Press> pressing;
    std::vector<ClickCount> clicking;
    std::vector<Drag> dragging;
    std::vector<Hover> draggingOver;
};

// A hovered entity's ancestors along ChildOf, parent first (Bevy's HoveredEntityAncestors, events.rs:644).
struct Ancestry final {
    Kernel::EntityId entity = 0;
    std::vector<Kernel::EntityId> ancestors;
};

struct PointerState final {
    PointerId id;
    std::optional<PointerLocation> location; // none until the pointer's first input
    std::vector<Hover> hovered;              // this frame's, topmost first
    std::vector<Hover> previousHovered;
    std::vector<Ancestry> ancestry;          // of this frame's hovered entities
    std::vector<Ancestry> previousAncestry;
    std::vector<Kernel::EntityId> hoverTree; // this frame's hovered entities and their ancestors as they are now
    std::optional<Hover> captured;
    std::array<ButtonState, kPointerButtonCount> buttons;
};

class StepRun;

} // namespace detail

class PickingState final {
public:
    static constexpr bool kInSummary = false; // built from local input (PointerInput)

    // The entities the pointer hovers this frame, topmost first (empty for a pointer never seen).
    [[nodiscard]] std::span<const Hover> Hovered(PointerId pointer) const;

    // Bevy's DirectlyHovered (hover.rs:428-441), over every pointer: some pointer hovers e itself.
    [[nodiscard]] bool IsDirectlyHovered(Kernel::EntityId e) const;
    // Bevy's Hovered (hover.rs:400-421), CSS :hover, over every pointer: some pointer hovers e or one of its
    // descendants, along ChildOf as it is this frame.
    [[nodiscard]] bool IsHovered(Kernel::EntityId e) const;
    // CSS :active: a button of some pointer was pressed on e and is still held, wherever the pointer is now.
    [[nodiscard]] bool IsPressed(Kernel::EntityId e) const;

    // Where the pointer is; none for a pointer never seen, or forgotten after its Leave.
    [[nodiscard]] std::optional<PointerLocation> LocationOf(PointerId pointer) const;

    // Bevy's PointerCaptureMap (hover.rs:85-110): while captured the pointer hovers e alone; a Release, a Cancel or a
    // Leave of the pointer ends it (a CancelDrag does not: it leaves the hover as it is).
    void Capture(PointerId pointer, Kernel::EntityId e, const HitData& hit);
    std::optional<Hover> ReleaseCapture(PointerId pointer);

private:
    friend class detail::StepRun;
    [[nodiscard]] const detail::PointerState* Find(PointerId pointer) const;
    detail::PointerState& Get(PointerId pointer); // adds the pointer, kept sorted by id

    std::vector<detail::PointerState> pointers_; // sorted by id
};

} // namespace GYO::Engine::Picking
