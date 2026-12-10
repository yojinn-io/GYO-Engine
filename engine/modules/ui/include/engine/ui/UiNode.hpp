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

#include "engine/kernel/World.hpp"
#include "engine/ui/UiDocument.hpp"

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

// The element as a UiNode holds it: the same without its children and template.
[[nodiscard]] std::shared_ptr<const UiElement> NodeElementOf(const UiElement& element);

// What element reads, in item's list item (null outside a list's template); a failure when a read does not resolve.
[[nodiscard]] UiResult<UiNodeReads> ResolveUiNodeReads(const UiElement& element, const UiListItem* item,
                                                       const UiDocument& document, const UiBindingTable& bindings);

} // namespace GYO::Engine::Ui
