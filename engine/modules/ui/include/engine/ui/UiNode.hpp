#pragma once

// A gyo.ui element as an entity (docs/architecture/target/v2/ui-node-entities-declaration.zh-Hant.md, sections 3.1 to
// 3.4; Design Invariant UI-8): world_ui spawns each element of a root's canvas, each row of a fixed-step list and each
// element of a row's template as an entity, its parent through ChildOf, in document order. The storage format (the
// document, a tree of its own) is not the run-time structure (these entities), as Bevy's scene asset is not its
// spawned entities and Godot's PackedScene is not its Controls.
//
// A list element's first child is a container holding its rows (UiListItems), so the rows come before the list's own
// children; the rows change only at the tail (the kernel's Children is not reordered, kernel RC 27).
//
// None of these is decided state (UiRoot.hpp's reason).

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "engine/kernel/Params.hpp"
#include "engine/kernel/Relationship.hpp"
#include "engine/kernel/World.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::Ui {

// One element on screen (Bevy's Node): the root it belongs to, a copy of its element in the document without its
// children (those are entities of their own; a list keeps its template, what its rows are spawned from), and, inside a
// row of a fixed-step list, the row's index (its UiListRow's, written once at the spawn: a row is never renumbered, so
// an element knows its row without walking up to it).
// The copy is shared and never written: an author changes an element by putting a whole new UiNode (as Bevy's
// immutable components are replaced). Its id is element->id.
struct UiNode final {
    static constexpr bool kInSummary = false;
    Kernel::EntityId root{};
    std::shared_ptr<const UiElement> element;
    std::optional<std::size_t> listItem;
};

// The container of a fixed-step list's rows: the list element's first child. pickable: false when the list or one of
// its elements above it writes "pickable": false, so the rows added later (the binding grown) are kept out of the
// pointer's hits as the first ones were (UiElement::pickable).
struct UiListItems final {
    static constexpr bool kInSummary = false;
    bool pickable = true;
};

// One row of a fixed-step list (a child of its UiListItems): the elements of its template are its children.
struct UiListRow final {
    static constexpr bool kInSummary = false;
    std::size_t index{};
};

// Where an element was laid out in the last layout (Bevy's ComputedNode): world_ui's layout System writes it each
// frame; composition and authors read it (the interaction lays the frame out again with the same query: UiRoot.hpp). Pixels are the root's viewport's (UiRootState::viewport). shown
// false: left out of the last layout (hidden, left out with a failure, under one that is, or its root not laid out).
struct UiComputedNode final {
    static constexpr bool kInSummary = false;
    Math::Rect boundsPixels{};
    Math::Rect clipPixels{};
    std::size_t drawOrder{};
    bool shown{};
    // Its corners as drawn (UiBoxDraw::radius): what is drawn and what the pointer hits read the same ones.
    std::array<float, 4> radiusPixels{};
};

// The text field being edited (Design Invariant UI-4), on the field's entity while it is edited (Bevy's EditableText
// is on its text input's entity, bevy_text/src/editing.rs): a copy of the field's binding that lives until it is
// submitted, cancelled, unfocused, left out of a frame or overtaken by a change of the binding. Only the focused
// element of a root is edited. Written by world_ui's UpdateUi; composition draws it.
struct UiEditing final {
    static constexpr bool kInSummary = false;
    std::string text;
    // Bytes, at a code point boundary.
    std::size_t cursor{};
    bool selectAll{};
    // An input method's composition: shown only, never edited or submitted (UI-5).
    std::string composition;
    // The composition's caret in bytes of the composition (input's unit); -1 at its end.
    std::int32_t compositionCursorByte{-1};
    // The binding's value when the edit began.
    std::string startValue;

    friend bool operator==(const UiEditing&, const UiEditing&) = default;
};

// The Queries the layout reads a root's element entities with: the System that asks for a layout passes its own (the
// layout System and the same-frame query use the same ones, so there is one layout).
struct UiNodeQueries final {
    Kernel::Query<Kernel::Read<Kernel::Children>>& children;
    Kernel::Query<Kernel::Read<UiNode>>& nodes;
    Kernel::Query<Kernel::Read<UiListRow>>& rows;
    Kernel::Query<Kernel::Read<UiListItems>>& listItems;
};

// The layout of root's element entities now (the same-frame query, Design Invariant UI-10): what the layout System
// would write in UiComputedNode and UiNodeReads with the bindings as they are, each element with its entity
// (UiEvaluatedElement::node), in draw order, and the elements left out. A list lays out the rows it has (world_ui adds
// the rows its binding asks for before the layout System runs). text measures the texts sized by their content; a
// text whose font is not in text measures as nothing. reads, when given, gets what each laid-out element read, in the
// same order (the reads it was sized with are the reads it is drawn with: one resolution, as Bevy's text measure and
// text draw read one Text).
[[nodiscard]] UiResult<UiLayout> LayoutUiNodes(const UiNodeQueries& queries, Kernel::EntityId root,
                                               const UiDocument& document, const UiBindingTable& bindings,
                                               UiViewport viewport, UiText& text,
                                               std::vector<UiNodeReads>* reads = nullptr);

// The element as a UiNode holds it: the same without its children (a list keeps its template).
[[nodiscard]] std::shared_ptr<const UiElement> NodeElementOf(const UiElement& element);

// What element reads, in item's list item (null outside a list's template); a failure when a read does not resolve.
[[nodiscard]] UiResult<UiNodeReads> ResolveUiNodeReads(const UiElement& element, const UiListItem* item,
                                                       const UiDocument& document, const UiBindingTable& bindings);

} // namespace GYO::Engine::Ui
