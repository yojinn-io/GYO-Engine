#pragma once

// A gyo.ui document's layout and draw list as values (docs/architecture/target/v2/ui.zh-Hant.md, section 4.5): the
// layout's results, the canvas fitted into a viewport, hit testing, text editing on UTF-8 and what one frame draws.
// world_ui lays a root's element entities out with them (UiNode.hpp) and composes and updates them (UiRoot.hpp);
// text is measured and placed with the text Module through UiText (layout "measures text synchronously", SDL
// declaration section 3.3).
//
// Pixels are those of the area the UI is laid out in (UiViewport), origin at its top-left corner, y down; the design
// canvas is fitted into it at one uniform scale (UiScaleMode). world_ui lays a document out in its camera's viewport.

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/kernel/World.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::Ui {

struct UiEvaluatedElement final {
    std::string id;
    UiElementType type{UiElementType::Container};
    Math::Rect boundsPixels{};
    Math::Rect clipPixels{};
    std::size_t drawOrder{};
    bool interactive{};
    std::optional<std::size_t> listItemIndex;
    // The element's entity (LayoutUiNodes, UiNode.hpp).
    Kernel::EntityId node{};
    // Its corners as drawn (UiBoxDraw::radius).
    std::array<float, 4> radiusPixels{};
};

// The design canvas fitted into a viewport by its scale mode: pixels = offset + design units * scale.
struct UiCanvasFit final {
    float scale{1.0F};
    // The canvas's top-left corner in the viewport, in pixels.
    Math::Vec2 offset{};
    // The canvas in design units: the design size; expanded, no smaller on either axis.
    Math::Vec2 size{};
};
// Both sizes are greater than 0. The canvas of a root as it is laid out: CanvasFitOf (UiRoot.hpp).
[[nodiscard]] UiCanvasFit FitDesignCanvas(const UiDesignCanvas& canvas, UiViewport viewport) noexcept;

// UI hit testing is half-open (right and bottom edges excluded, empty rects never hit), unlike the closed
// Math::Contains.
[[nodiscard]] bool ContainsUiPoint(Math::Rect rect, Math::Vec2 point) noexcept;
// The same for a rect with rounded corners (UiComputedNode::radiusPixels): what a corner's arc leaves out is not hit.
[[nodiscard]] bool ContainsUiPoint(Math::Rect rect, const std::array<float, 4>& radius, Math::Vec2 point) noexcept;

// The top-left corner of a text block of the given extent aligned inside bounds.
[[nodiscard]] Math::Vec2 AlignUiText(Math::Rect bounds, Math::Vec2 extent, UiHorizontalAlign horizontal,
                                     UiVerticalAlign vertical) noexcept;

// Each binding at its preview value: what a tool's preview fills the bindings with.
[[nodiscard]] UiBindingTable PreviewBindings(const UiDocument& document);

// Whether an element of this type takes the pointer and the focus (button, slider, text field).
[[nodiscard]] bool IsInteractive(UiElementType type) noexcept;

// The product's character rule for a text field: given the field's id and committed text (typed or pasted), it
// returns the text to keep. ui adds no rule of its own beyond single-line text and max_length (UI-5).
using UiTextFilter = std::function<std::string(std::string_view element, std::string_view text)>;

// Text editing on UTF-8, by code point: the pieces the text field uses, kept apart so they can be tested on their own.
[[nodiscard]] std::size_t UiCodePointCount(std::string_view utf8) noexcept;
// The byte offset of the code point before (after) offset; offset itself at the start (end).
[[nodiscard]] std::size_t UiPreviousCodePoint(std::string_view utf8, std::size_t offset) noexcept;
[[nodiscard]] std::size_t UiNextCodePoint(std::string_view utf8, std::size_t offset) noexcept;
// Committed text as one line: whole code points only, without control characters.
[[nodiscard]] std::string UiSingleLineText(std::string_view utf8);

// The text field being edited this frame, for the input method's candidate window: the field and the caret.
struct UiEditArea final {
    Math::Rect field{};
    // The caret's x from the field's left edge, in pixels.
    float caretX = 0.0F;
};

// An element left out of a frame with its list items and children, and why: it resolved to a negative size, or what it
// reads from the bindings did not resolve (a binding not supplied or of the wrong type, a list item without a field).
// The rest of the canvas is drawn; the element takes no part in hits, focus, events or editing while it is left out.
struct UiSkippedElement final {
    std::string id;
    // Its list item, inside a fixed-step list's template.
    std::optional<std::size_t> listItemIndex;
    UiFailure failure;
};

// What a layout produces (LayoutUiNodes): the elements laid out, in draw order, and the elements left out.
struct UiLayout final {
    std::vector<UiEvaluatedElement> elements;
    // In document order.
    std::vector<UiSkippedElement> skipped;
};

// What a composition produces (ComposeUiNodes, UiRoot.hpp).
struct UiFrame final {
    UiDrawList drawList;
    // A text field is being edited.
    std::optional<UiEditArea> editArea;
    // In document order.
    std::vector<UiSkippedElement> skipped;
};

// A pressable element's background or border colours, resolved (UiButtonColors); none: not written.
struct UiStateColors final {
    std::optional<UiColor> normal;
    std::optional<UiColor> focused;
    std::optional<UiColor> pressed;
    std::optional<UiColor> hovered;

    friend bool operator==(const UiStateColors&, const UiStateColors&) = default;
};

// What an element reads from its root's bindings and its row's list item, resolved: its colour (a panel's fill, an
// image's tint; none when not written), its text and the text's colour (text, button, slider; a text field's text
// colour; none when not written: composition draws UiAppearance's for an unwritten tint or text colour), its
// value (slider, list, text field), its background's colours (button, slider, text field), its border's (the same
// and a panel, whose one colour is normal; version 9), a slider's track, fill
// and thumb colours and a text field's placeholder colour (none when not written). Resolved once, in the layout:
// world_ui's layout System writes it on the element's entity (a component; UiNode.hpp) for composition to draw.
struct UiNodeReads final {
    static constexpr bool kInSummary = false;
    std::optional<UiColor> color;
    // An image's picture, written or read; empty: none is drawn.
    std::string textureAsset;
    std::string text;
    std::optional<UiColor> textColor;
    std::optional<UiBindingValue> value;
    UiStateColors background;
    UiStateColors border;
    std::optional<UiColor> trackColor;
    std::optional<UiColor> fillColor;
    std::optional<UiColor> thumbColor;
    std::optional<UiColor> placeholderColor;

    friend bool operator==(const UiNodeReads&, const UiNodeReads&) = default;
};

struct UiEditing;

// One element entity as the last layout left it (UiComputedNode, UiNodeReads), for ComposeUiNodes (UiRoot.hpp).
struct UiLaidOutElement final {
    const UiElement* element{};
    Math::Rect boundsPixels{};
    Math::Rect clipPixels{};
    const UiNodeReads* reads{};
    Kernel::EntityId node{};
    // Its edit while it is a text field being edited; null otherwise.
    const UiEditing* editing{};
    // Under the pointer, drawn hovered (world_ui: picking's IsHovered, not in a canvas whose focus follows the
    // pointer).
    bool hovered{};
    // Pressed by a pointer that is still on it (world_ui: it or an element under it is pressed, and it is hovered).
    bool pressed{};
    std::array<float, 4> radiusPixels{};
};


} // namespace GYO::Engine::Ui
