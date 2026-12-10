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

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

#include "engine/kernel/Params.hpp"
#include "engine/kernel/Relationship.hpp"
#include "engine/kernel/World.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiRuntime.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::Ui {

// One element on screen (Bevy's Node): the root it belongs to, a copy of its element in the document without its
// children and template (those are entities of their own), and, inside a row of a fixed-step list, the row's index.
// The copy is shared and never written: an author changes an element by putting a whole new UiNode (as Bevy's
// immutable components are replaced). Its id is element->id.
struct UiNode final {
    static constexpr bool kInSummary = false;
    Kernel::EntityId root{};
    std::shared_ptr<const UiElement> element;
    std::optional<std::size_t> listItem;
};

// The container of a fixed-step list's rows: the list element's first child.
struct UiListItems final {
    static constexpr bool kInSummary = false;
};

// One row of a fixed-step list (a child of its UiListItems): the elements of its template are its children.
struct UiListRow final {
    static constexpr bool kInSummary = false;
    std::size_t index{};
};

// What an element reads from its root's bindings and its row's list item, resolved: its colour (panel: none when not
// written; image: its tint), its text and the text's colour (text, button, slider; a text field's text colour), its
// value (slider, list, text field). failure: the first read that did not resolve, why the element is left out.
struct UiNodeReads final {
    static constexpr bool kInSummary = false;
    std::optional<UiColor> color;
    std::string text;
    UiColor textColor{};
    std::optional<UiBindingValue> value;
    std::optional<UiFailure> failure;
};

// Where an element was laid out in the last layout (Bevy's ComputedNode): world_ui's layout System writes it each
// frame; composition, hits and authors read it. Pixels are the root's viewport's (UiRootState::viewport). shown
// false: left out of the last layout (hidden, left out with a failure, under one that is, or its root not laid out).
struct UiComputedNode final {
    static constexpr bool kInSummary = false;
    Math::Rect boundsPixels{};
    Math::Rect clipPixels{};
    std::size_t drawOrder{};
    bool shown{};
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
// would write in UiComputedNode with the bindings as they are, each element with its entity (UiEvaluatedElement::node),
// in draw order, and the elements left out. A list lays out the rows it has (world_ui adds the rows its binding asks
// for before the layout System runs). text measures the texts sized by their content; a text whose font is not in
// text measures as nothing.
[[nodiscard]] UiResult<UiLayout> LayoutUiNodes(const UiNodeQueries& queries, Kernel::EntityId root,
                                               const UiDocument& document, const UiBindingTable& bindings,
                                               UiViewport viewport, UiText& text);

// The element as a UiNode holds it: the same without its children and template.
[[nodiscard]] std::shared_ptr<const UiElement> NodeElementOf(const UiElement& element);

// What element reads, in item's list item (null outside a list's template); a failure when a read does not resolve.
[[nodiscard]] UiResult<UiNodeReads> ResolveUiNodeReads(const UiElement& element, const UiListItem* item,
                                                       const UiDocument& document, const UiBindingTable& bindings);

} // namespace GYO::Engine::Ui
