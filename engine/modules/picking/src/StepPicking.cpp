// Ported from Bevy (bevy_picking/src/hover.rs, events.rs; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
#include "engine/picking/StepPicking.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace GYO::Engine::Picking {

namespace {

using detail::Ancestry;
using detail::ButtonState;
using detail::PointerState;

bool HoversEntity(const std::vector<Hover>& hovered, Kernel::EntityId e) {
    return std::ranges::any_of(hovered, [e](const Hover& h) { return h.entity == e; });
}

const std::vector<Kernel::EntityId>* AncestorsIn(const std::vector<Ancestry>& ancestry, Kernel::EntityId e) {
    const auto it = std::ranges::find(ancestry, e, &Ancestry::entity);
    return it != ancestry.end() ? &it->ancestors : nullptr;
}

// The hovered entities and all their ancestors: who stays entered.
std::vector<Kernel::EntityId> EnteredSet(const std::vector<Hover>& hovered, const std::vector<Ancestry>& ancestry) {
    std::vector<Kernel::EntityId> set;
    for (const Hover& h : hovered) {
        set.push_back(h.entity);
        if (const auto* ancestors = AncestorsIn(ancestry, h.entity)) {
            set.insert(set.end(), ancestors->begin(), ancestors->end());
        }
    }
    return set;
}

bool Has(const std::vector<Kernel::EntityId>& set, Kernel::EntityId e) { return std::ranges::find(set, e) != set.end(); }

PointerButton ButtonAt(std::size_t index) { return static_cast<PointerButton>(index); }

ButtonState& ButtonOf(PointerState& pointer, PointerButton button) {
    return pointer.buttons[static_cast<std::size_t>(button)];
}

const ButtonState& ButtonOf(const PointerState& pointer, PointerButton button) {
    return pointer.buttons[static_cast<std::size_t>(button)];
}

bool Dragging(const ButtonState& button, Kernel::EntityId e) {
    return std::ranges::find(button.dragging, e, &detail::Drag::entity) != button.dragging.end();
}

// A button's drag targets are the entities it drags over; an entity is never its own drag target (Q1 A), so every
// drag event goes only to the pairs this allows.
bool IsDragPair(Kernel::EntityId dragged, Kernel::EntityId target) { return dragged != target; }

// The smaller depth first; a NaN depth sorts last, so the order stays strict (Bevy's FloatOrd).
float DepthKey(float depth) { return std::isnan(depth) ? std::numeric_limits<float>::infinity() : depth; }

// An event of type E with its head; fill sets the event's own fields by name. Set one by one, not E{.field = ...}: a
// designated initializer cannot name a base, and GCC's -Wmissing-field-initializers warns about the base it skips.
template <class E, class Fill>
[[nodiscard]] E Make(PointerEventHead head, Fill fill) {
    E event{};
    static_cast<PointerEventHead&>(event) = std::move(head);
    fill(event);
    return event;
}

} // namespace

namespace detail {

// What one pointer's inputs of the frame say, read once in step 1.
struct FrameOf final {
    bool cancelled = false;   // a Cancel or a Leave: no hover this frame, its hits do not count
    bool endsCapture = false; // a Release, a Cancel or a Leave
    bool endsDrags = false;   // a Cancel, a CancelDrag or a Leave: every button's drags end this frame
    std::array<bool, kPointerButtonCount> released{}; // the button's Release: its drags end this frame
    bool gone = false;        // the last input is a Leave
};

// One call of StepPicking. A class only so that the steps share the input, the state and the events written.
class StepRun final {
public:
    StepRun(PickingState& state, const StepInput& input) : state_(state), input_(input) {}

    // CancelPointers: a frame of one Cancel at each located pointer's place, and no hits.
    static std::vector<PickingEvent> CancelAll(PickingState& state, const EntityLookup& lookup) {
        std::vector<PointerInput> cancels;
        for (const PointerState& pointer : state.pointers_) {
            if (pointer.location.has_value()) {
                // A Cancel's time is not read.
                cancels.push_back(PointerInput{
                    .pointer = pointer.id, .location = *pointer.location, .action = PointerInput::Action::Cancel});
            }
        }
        // A frame of Cancels alone reads no gesture setting.
        const GestureSettings unread{.dragThreshold = 0.0F, .multiClickInterval = {}};
        return StepRun(state, {.inputs = cancels, .hits = {}, .lookup = lookup, .settings = unread}).Run();
    }

    std::vector<PickingEvent> Run() {
        TakeLocations();
        for (PointerState& pointer : state_.pointers_) {
            BuildHover(pointer);
        }
        // Every pointer's Out step, then every pointer's Over step (Bevy events.rs:768-770).
        for (PointerState& pointer : state_.pointers_) {
            OutEvents(pointer);
        }
        for (PointerState& pointer : state_.pointers_) {
            OverEvents(pointer);
        }
        for (const PointerInput& input : input_.inputs) {
            InputEvents(state_.Get(input.pointer), input);
        }
        ForgetGone();
        return std::move(events_);
    }

private:
    // Step 1: a pointer is where its last input of this frame put it (a Leave: where it left, until the frame ends),
    // and what its inputs say is read once. Adds every pointer first, so the pointers do not move in memory until
    // ForgetGone.
    void TakeLocations() {
        for (const PointerInput& input : input_.inputs) {
            state_.Get(input.pointer).location = input.location;
        }
        frames_.assign(state_.pointers_.size(), FrameOf{});
        for (const PointerInput& input : input_.inputs) {
            FrameOf& frame = frames_[IndexOf(state_.Get(input.pointer))];
            const bool cancel = input.action == PointerInput::Action::Cancel;
            const bool leave = input.action == PointerInput::Action::Leave;
            const bool release = input.action == PointerInput::Action::Release;
            frame.cancelled = frame.cancelled || cancel || leave;
            frame.endsCapture = frame.endsCapture || cancel || leave || release;
            frame.endsDrags = frame.endsDrags || cancel || leave || input.action == PointerInput::Action::CancelDrag;
            if (release) {
                frame.released[static_cast<std::size_t>(input.button)] = true;
            }
            frame.gone = leave;
        }
    }

    [[nodiscard]] std::size_t IndexOf(const PointerState& pointer) const {
        return static_cast<std::size_t>(&pointer - state_.pointers_.data());
    }
    [[nodiscard]] const FrameOf& Frame(const PointerState& pointer) const { return frames_[IndexOf(pointer)]; }

    // Last step: a pointer whose last input of the frame is a Leave is forgotten (Bevy despawns a touch pointer that
    // ended, input.rs:285-303), as one never seen.
    void ForgetGone() {
        for (std::size_t i = state_.pointers_.size(); i-- > 0;) {
            if (frames_[i].gone) {
                state_.pointers_.erase(state_.pointers_.begin() + static_cast<std::ptrdiff_t>(i));
            }
        }
    }

    // Step 2 (Bevy generate_hovermap, hover.rs:141-299). A pointer hovers from its first input on (Bevy needs its
    // location the same way, events.rs:857-863); a capture alone does not make it hover.
    void BuildHover(PointerState& pointer) {
        pointer.previousHovered = std::move(pointer.hovered);
        pointer.hovered.clear();
        pointer.previousAncestry = std::move(pointer.ancestry);
        pointer.ancestry.clear();
        pointer.hoverTree.clear();
        if (!pointer.location.has_value()) {
            return;
        }

        const FrameOf& frame = Frame(pointer);
        if (frame.endsCapture) {
            pointer.captured.reset();
        }
        if (!frame.cancelled) {
            HoverFromHits(pointer);
        }
        if (pointer.captured.has_value()) {
            pointer.hovered.assign(1, *pointer.captured);
        }
        for (const Hover& h : pointer.hovered) {
            std::vector<Kernel::EntityId> ancestors = Ancestors(h.entity);
            pointer.hoverTree.push_back(h.entity);
            pointer.hoverTree.insert(pointer.hoverTree.end(), ancestors.begin(), ancestors.end());
            // Enter and Leave keep the ancestors the entity had when it began to be hovered (Bevy events.rs:876-915).
            const auto* known = AncestorsIn(pointer.previousAncestry, h.entity);
            pointer.ancestry.push_back({.entity = h.entity, .ancestors = known != nullptr ? *known : std::move(ancestors)});
        }
    }

    // The larger PickOrder first, then the smaller depth, ties in the order reported; Pickable decides who is
    // hovered and where the walk stops (Bevy build_over_map, build_hover_map). An entity hit twice keeps its upper hit.
    void HoverFromHits(PointerState& pointer) {
        struct Candidate final {
            PickOrder order;
            const std::pair<Kernel::EntityId, HitData>* pick;
        };
        std::vector<Candidate> candidates;
        for (const PointerHits& hits : input_.hits) {
            if (hits.pointer != pointer.id) {
                continue;
            }
            for (const auto& pick : hits.picks) {
                candidates.push_back({.order = hits.order, .pick = &pick});
            }
        }
        std::ranges::stable_sort(candidates, [](const Candidate& a, const Candidate& b) {
            if (a.order != b.order) {
                return a.order > b.order;
            }
            return DepthKey(a.pick->second.depth) < DepthKey(b.pick->second.depth);
        });
        for (const Candidate& candidate : candidates) {
            const auto& [entity, hit] = *candidate.pick;
            if (HoversEntity(pointer.hovered, entity)) {
                continue;
            }
            const Pickable pickable = input_.lookup.pickableOf(entity).value_or(Pickable{});
            if (pickable.hoverable) {
                pointer.hovered.push_back({.entity = entity, .hit = hit});
            }
            if (pickable.blocksLower) {
                break;
            }
        }
    }

    // The button's drags end this frame: its Release, or the pointer's Cancel, CancelDrag or Leave. Their targets
    // stay as they were last frame, so that the end sends the Drop and the DragLeave to them, as Release and Click go
    // to last frame's hover.
    [[nodiscard]] bool DragEnds(const PointerState& pointer, std::size_t button) const {
        const FrameOf& frame = Frame(pointer);
        return frame.endsDrags || frame.released[button];
    }

    // Step 3, Out (Bevy pointer_events, events.rs:846-933).
    void OutEvents(PointerState& pointer) {
        if (!pointer.location.has_value()) {
            return;
        }
        const PointerLocation location = *pointer.location;

        const std::vector<Kernel::EntityId> staying = EnteredSet(pointer.hovered, pointer.ancestry);
        std::vector<Kernel::EntityId> sentLeft;
        for (const Hover& previous : pointer.previousHovered) {
            if (HoversEntity(pointer.hovered, previous.entity)) {
                continue;
            }
            events_.emplace_back(Make<PointerWentOut>(Head(pointer.id, location, previous.entity),
                [&](PointerWentOut& event) {
                    event.hit = previous.hit;
                }));
            // Inner to outer, with the ancestors as they were when it was hovered.
            std::vector<Kernel::EntityId> chain{previous.entity};
            const auto* known = AncestorsIn(pointer.previousAncestry, previous.entity);
            const std::vector<Kernel::EntityId> ancestors = known != nullptr ? *known : Ancestors(previous.entity);
            chain.insert(chain.end(), ancestors.begin(), ancestors.end());
            for (const Kernel::EntityId e : chain) {
                if (Has(sentLeft, e) || Has(staying, e)) {
                    continue;
                }
                events_.emplace_back(Make<PointerLeft>(Head(pointer.id, location, e), [&](PointerLeft& event) {
                    event.hit = previous.hit;
                    event.directlyHovered = HoversEntity(pointer.previousHovered, e);
                }));
                sentLeft.push_back(e);
            }
            for (std::size_t b = 0; b < pointer.buttons.size(); ++b) {
                ButtonState& button = pointer.buttons[b];
                const auto over = std::ranges::find(button.draggingOver, previous.entity, &Hover::entity);
                if (over == button.draggingOver.end() || DragEnds(pointer, b)) {
                    continue;
                }
                button.draggingOver.erase(over);
                for (const Drag& drag : button.dragging) {
                    if (IsDragPair(drag.entity, previous.entity)) {
                        events_.emplace_back(Make<DragLeft>(Head(pointer.id, location, previous.entity),
                            [&](DragLeft& event) {
                                event.button = ButtonAt(b);
                                event.dragged = drag.entity;
                                event.hit = previous.hit;
                            }));
                    }
                }
            }
        }
    }

    // Step 3, Over (Bevy pointer_events, events.rs:935-1035).
    void OverEvents(PointerState& pointer) {
        if (!pointer.location.has_value()) {
            return;
        }
        const PointerLocation location = *pointer.location;

        const std::vector<Kernel::EntityId> wasEntered = EnteredSet(pointer.previousHovered, pointer.previousAncestry);
        std::vector<Kernel::EntityId> sentEntered;
        for (const Hover& current : pointer.hovered) {
            for (std::size_t b = 0; b < pointer.buttons.size(); ++b) {
                ButtonState& button = pointer.buttons[b];
                if (button.dragging.empty() || DragEnds(pointer, b)) {
                    continue;
                }
                // Bevy inserts every frame (events.rs:955-960): a known target only takes the new hit.
                const auto over = std::ranges::find(button.draggingOver, current.entity, &Hover::entity);
                if (over != button.draggingOver.end()) {
                    over->hit = current.hit;
                    continue;
                }
                button.draggingOver.push_back(current);
                for (const Drag& drag : button.dragging) {
                    if (IsDragPair(drag.entity, current.entity)) {
                        events_.emplace_back(Make<DragEntered>(Head(pointer.id, location, current.entity),
                            [&](DragEntered& event) {
                                event.button = ButtonAt(b);
                                event.dragged = drag.entity;
                                event.hit = current.hit;
                            }));
                    }
                }
            }
            if (HoversEntity(pointer.previousHovered, current.entity)) {
                continue;
            }
            // Outer to inner (Bevy events.rs:983-1023; the direction is the DOM's pointerenter).
            std::vector<Kernel::EntityId> chain{current.entity};
            const auto* ancestors = AncestorsIn(pointer.ancestry, current.entity);
            chain.insert(chain.end(), ancestors->begin(), ancestors->end());
            for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
                if (Has(sentEntered, *it) || Has(wasEntered, *it)) {
                    continue;
                }
                events_.emplace_back(Make<PointerEntered>(Head(pointer.id, location, *it), [&](PointerEntered& event) {
                    event.hit = current.hit;
                    event.directlyHovered = HoversEntity(pointer.hovered, *it);
                }));
                sentEntered.push_back(*it);
            }
            events_.emplace_back(Make<PointerWentOver>(Head(pointer.id, location, current.entity),
                [&](PointerWentOver& event) {
                    event.hit = current.hit;
                }));
        }
    }

    // Step 4 (Bevy pointer_events, events.rs:1044-1312).
    void InputEvents(PointerState& pointer, const PointerInput& input) {
        switch (input.action) {
        case PointerInput::Action::Press:
            Press(pointer, input);
            break;
        case PointerInput::Action::Release:
            Release(pointer, input);
            break;
        case PointerInput::Action::Move:
            Move(pointer, input);
            break;
        case PointerInput::Action::Cancel:
            Cancel(pointer, input);
            break;
        case PointerInput::Action::CancelDrag:
            CancelDrag(pointer, input);
            break;
        case PointerInput::Action::Leave:
            EndGestures(pointer, input);
            break;
        }
    }

    void ForgetOldClicks(ButtonState& button, Time::TimePoint now) const {
        std::erase_if(button.clicking, [&](const ClickCount& c) {
            return now - c.time > input_.settings.multiClickInterval;
        });
    }

    // The click count is settled here, from the presses within the interval; the Click of this press carries it
    // however long the press is held (the system double click counts the presses).
    void Press(PointerState& pointer, const PointerInput& input) {
        ButtonState& button = ButtonOf(pointer, input.button);
        ForgetOldClicks(button, input.time);
        for (const Hover& h : pointer.hovered) {
            auto click = std::ranges::find(button.clicking, h.entity, &ClickCount::entity);
            if (click == button.clicking.end()) {
                click = button.clicking.insert(button.clicking.end(), {.entity = h.entity, .time = {}, .count = 0});
            }
            click->time = input.time;
            if (click->count < std::numeric_limits<std::uint8_t>::max()) {
                ++click->count;
            }
            events_.emplace_back(Make<PointerPressed>(Head(pointer.id, input.location, h.entity),
                [&](PointerPressed& event) {
                    event.button = input.button;
                    event.hit = h.hit;
                    event.count = click->count;
                }));
            const detail::Press press{
                .entity = h.entity, .location = input.location, .time = input.time, .hit = h.hit, .count = click->count};
            auto pressing = std::ranges::find(button.pressing, h.entity, &detail::Press::entity);
            if (pressing == button.pressing.end()) {
                button.pressing.push_back(press);
            } else {
                *pressing = press;
            }
        }
    }

    // Click and Release go to the previous frame's hover: a touch hovers nothing on the frame it ends (Bevy
    // events.rs:805-809). The drop goes to last frame's targets too (DragEnds).
    void Release(PointerState& pointer, const PointerInput& input) {
        ButtonState& button = ButtonOf(pointer, input.button);
        ForgetOldClicks(button, input.time);
        for (const Hover& h : pointer.previousHovered) {
            const auto press = std::ranges::find(button.pressing, h.entity, &detail::Press::entity);
            if (press != button.pressing.end() && !Dragging(button, h.entity)) {
                auto click = std::ranges::find(button.clicking, h.entity, &ClickCount::entity);
                if (click == button.clicking.end()) {
                    click = button.clicking.insert(button.clicking.end(), {.entity = h.entity, .time = {}, .count = 0});
                }
                click->time = input.time;
                click->count = press->count;
                events_.emplace_back(Make<PointerClicked>(Head(pointer.id, input.location, h.entity),
                    [&](PointerClicked& event) {
                        event.button = input.button;
                        event.hit = h.hit;
                        event.duration = input.time - press->time;
                        event.count = press->count;
                    }));
            }
            events_.emplace_back(Make<PointerReleased>(Head(pointer.id, input.location, h.entity),
                [&](PointerReleased& event) {
                    event.button = input.button;
                    event.hit = h.hit;
                }));
        }
        for (const Drag& drag : button.dragging) {
            for (const Hover& over : button.draggingOver) {
                if (IsDragPair(drag.entity, over.entity)) {
                    events_.emplace_back(Make<Dropped>(Head(pointer.id, input.location, over.entity),
                        [&](Dropped& event) {
                            event.button = input.button;
                            event.dropped = drag.entity;
                            event.hit = over.hit;
                        }));
                }
            }
            EndDrag(pointer, input, input.button, drag, false);
        }
        ClearGesture(button);
    }

    void Move(PointerState& pointer, const PointerInput& input) {
        if (input.delta.x == 0.0F && input.delta.y == 0.0F) {
            return;
        }
        const Math::Vec2 position = input.location.position;
        for (std::size_t b = 0; b < pointer.buttons.size(); ++b) {
            ButtonState& button = pointer.buttons[b];
            for (const detail::Press& press : button.pressing) {
                if (Dragging(button, press.entity) ||
                    !(Math::Distance(press.location.position, position) > input_.settings.dragThreshold)) {
                    continue;
                }
                const Math::Vec2 start = press.location.position;
                button.dragging.push_back({.entity = press.entity, .start = start, .latest = start});
                std::erase_if(button.clicking, [&](const ClickCount& c) { return c.entity == press.entity; });
                events_.emplace_back(Make<DragStarted>(Head(pointer.id, input.location, press.entity),
                    [&](DragStarted& event) {
                        event.button = ButtonAt(b);
                        event.hit = press.hit;
                        event.modifiers = input.modifiers;
                    }));
                // The hovered entities become targets now, so the Over step sends no second DragEnter (Bevy
                // events.rs:1197-1206).
                for (const Hover& h : pointer.hovered) {
                    const auto over = std::ranges::find(button.draggingOver, h.entity, &Hover::entity);
                    if (over == button.draggingOver.end()) {
                        button.draggingOver.push_back(h);
                    } else {
                        *over = h;
                    }
                    if (IsDragPair(press.entity, h.entity)) {
                        events_.emplace_back(Make<DragEntered>(Head(pointer.id, input.location, h.entity),
                            [&](DragEntered& event) {
                                event.button = ButtonAt(b);
                                event.dragged = press.entity;
                                event.hit = h.hit;
                            }));
                    }
                }
            }
            for (Drag& drag : button.dragging) {
                const Math::Vec2 delta = position - drag.latest;
                if (delta.x == 0.0F && delta.y == 0.0F) {
                    continue;
                }
                events_.emplace_back(Make<Dragged>(Head(pointer.id, input.location, drag.entity), [&](Dragged& event) {
                    event.button = ButtonAt(b);
                    event.distance = position - drag.start;
                    event.delta = delta;
                }));
                drag.latest = position;
                for (const Hover& h : pointer.hovered) {
                    if (IsDragPair(drag.entity, h.entity)) {
                        events_.emplace_back(Make<DraggedOver>(Head(pointer.id, input.location, h.entity),
                            [&](DraggedOver& event) {
                                event.button = ButtonAt(b);
                                event.dragged = drag.entity;
                                event.hit = h.hit;
                            }));
                    }
                }
            }
        }
        for (const Hover& h : pointer.hovered) {
            events_.emplace_back(
                Make<PointerMoved>(Head(pointer.id, input.location, h.entity), [&](PointerMoved& event) {
                    event.hit = h.hit;
                    event.delta = input.delta;
                }));
        }
    }

    // Bevy sends its PointerCancel to the hover this frame, which the cancel has emptied, and clears the drags
    // without a PointerDragEnd; here the drags end (cancelled) and PointerCancelled, last, goes to the previous
    // frame's hover, as Release does.
    void Cancel(PointerState& pointer, const PointerInput& input) {
        EndGestures(pointer, input);
        for (const Hover& h : pointer.previousHovered) {
            events_.emplace_back(Make<PointerCancelled>(Head(pointer.id, input.location, h.entity),
                [&](PointerCancelled& event) {
                    event.hit = h.hit;
                }));
        }
    }

    // The button's drags end cancelled and its presses are forgotten, so its release makes no click.
    void EndButton(PointerState& pointer, const PointerInput& input, std::size_t b) {
        ButtonState& button = pointer.buttons[b];
        for (const Drag& drag : button.dragging) {
            EndDrag(pointer, input, ButtonAt(b), drag, true);
        }
        ClearGesture(button);
    }

    // Every button ended (a Cancel, a Leave).
    void EndGestures(PointerState& pointer, const PointerInput& input) {
        for (std::size_t b = 0; b < pointer.buttons.size(); ++b) {
            EndButton(pointer, input, b);
        }
    }

    // The buttons that drag at this input ended; a button that does not drag, and the hover, are left as they are.
    void CancelDrag(PointerState& pointer, const PointerInput& input) {
        for (std::size_t b = 0; b < pointer.buttons.size(); ++b) {
            if (!pointer.buttons[b].dragging.empty()) {
                EndButton(pointer, input, b);
            }
        }
    }

    // DragEnd, then a DragLeave to each target (Bevy events.rs:1140-1160).
    void EndDrag(const PointerState& pointer, const PointerInput& input, PointerButton buttonId, const Drag& drag,
        bool cancelled) {
        events_.emplace_back(Make<DragEnded>(Head(pointer.id, input.location, drag.entity), [&](DragEnded& event) {
            event.button = buttonId;
            event.distance = drag.latest - drag.start;
            event.cancelled = cancelled;
        }));
        for (const Hover& over : ButtonOf(pointer, buttonId).draggingOver) {
            if (IsDragPair(drag.entity, over.entity)) {
                events_.emplace_back(Make<DragLeft>(Head(pointer.id, input.location, over.entity),
                    [&](DragLeft& event) {
                        event.button = buttonId;
                        event.dragged = drag.entity;
                        event.hit = over.hit;
                    }));
            }
        }
    }

    static void ClearGesture(ButtonState& button) {
        button.pressing.clear();
        button.dragging.clear();
        button.draggingOver.clear();
    }

    // The target's ancestors along ChildOf, parent first; stops where one repeats (ChildOf may have a cycle; the
    // Kernel's propagation stops at the same place).
    [[nodiscard]] std::vector<Kernel::EntityId> Ancestors(Kernel::EntityId target) const {
        std::vector<Kernel::EntityId> ancestors;
        std::optional<Kernel::EntityId> parent = input_.lookup.parentOf(target);
        while (parent.has_value() && *parent != target && !Has(ancestors, *parent)) {
            ancestors.push_back(*parent);
            parent = input_.lookup.parentOf(*parent);
        }
        return ancestors;
    }

    [[nodiscard]] PointerEventHead Head(PointerId pointer, const PointerLocation& location, Kernel::EntityId target) const {
        return {.pointer = pointer, .location = location, .target = target, .path = Ancestors(target)};
    }

    PickingState& state_;
    const StepInput& input_;
    std::vector<FrameOf> frames_; // one per pointer of state_, in its order
    std::vector<PickingEvent> events_;
};

} // namespace detail

std::vector<PickingEvent> StepPicking(PickingState& state, const StepInput& input) {
    return detail::StepRun(state, input).Run();
}

std::vector<PickingEvent> CancelPointers(PickingState& state, const EntityLookup& lookup) {
    return detail::StepRun::CancelAll(state, lookup);
}

} // namespace GYO::Engine::Picking
