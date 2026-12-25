#pragma once

// What an author puts in a World to show a gyo.ui document, and what world_ui derives from it
// (docs/architecture/target/v2/ui.zh-Hant.md, section 4.6). world_ui registers these in the World the UI lives in;
// ui_render reads UiRoot and UiRootState through Extract (as render's drawables are registered by world_render and
// read by sprite_render). The root is the author's entity and plays the part of Bevy's UI root node, its camera the
// part of UiTargetCamera; world_ui spawns the elements of its canvas under it as entities (UiNode.hpp).
//
// None of these is decided state: the UI is what a player sees, different on every machine (the window's size, the
// fonts loaded), so the hashes write nothing (as input's and camera's derived values).

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <variant>

#include "engine/asset/Handle.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/kernel/World.hpp"
#include "engine/ui/UiAppearance.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::Ui {

// The document a root shows: none, a gyo.ui asset (shown once it and its fonts are loaded), or a document the author
// holds (a tool's, a test's; its fonts come through UiText::AddFont).
using UiDocumentRef = std::variant<std::monostate, Asset::Handle<UiAsset>, std::shared_ptr<const UiDocument>>;

// One document on screen (the author's).
struct UiRoot final {
    static constexpr bool kInSummary = false;
    UiDocumentRef document;
    // The canvas shown; changing it activates the new one (the focus goes to its default).
    std::string canvas;
    // The camera whose viewport it is laid out in and drawn over; none: the camera on target 0 with the largest
    // (order, entity), as Bevy's DefaultUiCamera.
    std::optional<Kernel::EntityId> camera;
    // Roots on one camera are drawn by (order, entity), the larger later (on top).
    std::int32_t order = 0;
    // False: the frame's input is not given to this root (a HUD under a menu).
    bool acceptsInput = true;
    // The text fields' character rule (UI-5); empty: every committed character.
    UiTextFilter filter;
};

// The binding values a root's document reads (the author's). A root without one has none. A vector, not a map: a
// component moves without throwing (the kernel's W-8), and MSVC's node containers allocate when they are moved.
struct UiBindings final {
    static constexpr bool kInSummary = false;
    // One entry per binding id.
    std::vector<std::pair<std::string, UiBindingValue>> values;

    // Sets the value of id, adding it when it is not there.
    void Set(std::string id, UiBindingValue value) {
        for (auto& entry : values) {
            if (entry.first == id) {
                entry.second = std::move(value);
                return;
            }
        }
        values.emplace_back(std::move(id), std::move(value));
    }
    [[nodiscard]] const UiBindingValue* Find(std::string_view id) const {
        for (const auto& entry : values) {
            if (entry.first == id) return &entry.second;
        }
        return nullptr;
    }
    // The values as the layout and the interaction take them.
    [[nodiscard]] UiBindingTable Table() const { return UiBindingTable(values.begin(), values.end()); }
};

// What world_ui derives for a root each frame (written only by world_ui).
struct UiRootState final {
    static constexpr bool kInSummary = false;
    // The document is shown: its canvas spawned and drawn this frame (ComposeUi); false while it is not loaded, did
    // not validate, has no camera or failed.
    bool shown = false;
    // The camera the root was laid out in this frame; none: no valid camera (nothing is drawn).
    std::optional<Kernel::EntityId> camera;
    // That camera's viewport: its top-left corner on the target and its size, in physical pixels, and the physical
    // pixels per logical pixel.
    Math::Vec2 viewportPosition{};
    UiViewport viewport{};
    float scaleFactor = 1.0F;
    // This frame's draw list, in pixels of the viewport; empty when nothing is drawn.
    UiDrawList drawList;
    // The text field being edited, in pixels of the viewport.
    std::optional<UiEditArea> editArea;
    // The pictures of the document's image elements, requested by their asset id (a vector for the reason UiBindings
    // has one).
    std::vector<std::pair<std::string, Asset::Handle<Image::ImageData>>> textures;

    [[nodiscard]] const Asset::Handle<Image::ImageData>* Texture(std::string_view id) const {
        for (const auto& entry : textures) {
            if (entry.first == id) return &entry.second;
        }
        return nullptr;
    }
    // What went wrong with the whole root this frame (a document that did not validate, a viewport not usable); the
    // root is not drawn while it is set (E2: this root, not the World).
    std::optional<UiFailure> failure;
    // The elements left out of this frame (UiFrame::skipped); the rest is drawn.
    std::vector<UiSkippedElement> skipped;
    // The document and canvas whose elements are spawned under the root; none: no elements are (the document is not
    // loaded). A document that did not validate is held here with no elements spawned (UI-3).
    std::shared_ptr<const UiDocument> spawnedDocument;
    std::string spawnedCanvas;
    // The element entities of the canvas by their ids, in document order: not those in a list's rows (they repeat
    // their template's ids; they are found from their row). A vector for the reason UiBindings has one.
    std::vector<std::pair<std::string, Kernel::EntityId>> nodes;
    // The element entities laid out this frame (UiComputedNode::shown), in draw order: what is drawn last is on top
    // (Bevy's UiStack, bevy_ui/src/stack.rs). Written by the layout.
    std::vector<Kernel::EntityId> stack;
    // The interaction (UI-4 to UI-6, UI-14; Bevy keeps the focus as an entity, bevy_input_focus/src/lib.rs): the
    // element entity with the focus (the canvas's default_focus, or the first of its focus_order, when it is spawned),
    // whether the focus is drawn (Bevy's InputFocusVisible: shown by the keys and when the canvas is spawned, hidden
    // by a pointer's press), and the element activated by the keys this frame (drawn pressed for that frame). What
    // the pointer holds is picking's (PickingState::IsPressed). The text field being edited is the focused one
    // (UiEditing).
    std::optional<Kernel::EntityId> focused;
    bool focusVisible = true;
    std::optional<Kernel::EntityId> activated;

    [[nodiscard]] std::optional<Kernel::EntityId> Node(std::string_view id) const {
        for (const auto& entry : nodes) {
            if (entry.first == id) return entry.second;
        }
        return std::nullopt;
    }
};

// An action of a root's document (a button pressed, a slider moved, a text field submitted, the canvas cancelled),
// as a Message: the element by its id and as its entity (none for the canvas's cancel).
struct UiAction final {
    static constexpr bool kInSummary = false;
    Kernel::EntityId root{};
    std::string action;
    std::string element;
    UiActionPayload payload;
    std::optional<Kernel::EntityId> node;
};

// A pointer's event of this frame on one of a root's interactive elements, as world_ui gives it from picking's events
// (Design Invariant UI-14; ui does not see picking's types, UI-1). node is the first interactive element found going
// up from the event's target; the place and the bounds are the element's as last drawn (the hits' own), in pixels of
// the root's viewport.
enum class UiPointerEventKind : std::uint8_t {
    Pressed, // the primary button pressed on it (picking's PointerPressed)
    Clicked, // pressed and released on it, not dragged (PointerClicked)
    Moved,   // the pointer moved on it (PointerMoved; a captured slider gets every move of its pointer)
};
struct UiPointerEvent final {
    UiPointerEventKind kind{};
    Kernel::EntityId node{};
    Math::Vec2 pixels{};
    Math::Rect boundsPixels{};
    // The element (or one under it) is still pressed once this frame's picking ran (PickingState::IsPressed).
    bool held{};
};

// A root's pointer for one frame.
struct UiPointerFrame final {
    // In the order picking sent them.
    std::vector<UiPointerEvent> events;
    // A primary press this frame on nothing interactive of this root: an edit ends.
    bool pressedElsewhere{};
    // A drag was cancelled this frame (by the cancel key): this frame's cancel is not the canvas's, nor the edit's.
    bool dragCancelled{};
};

struct UiPointerDefaults;

// One frame of input for root's element entities (world_ui's UpdateUi; Design Invariants UI-4 to UI-6, UI-14): the
// frame laid out first with the bindings as they are (LayoutUiNodes: only the elements it lays out take part in focus,
// events and editing), then the edit, the canvas's cancel, the pointer's events in order, the focus order, a slider's
// adjustment and activate, in that order. state is the root's (its spawned document and canvas, its viewport, its
// focus); edit is the focused field's edit, in and out. Returns the frame's actions in order. filter is the root's
// text rule; pointerDefaults are what the document's pointer fields are when it does not write them.
[[nodiscard]] UiResult<std::vector<UiAction>> InteractUiNodes(const UiNodeQueries& queries, Kernel::EntityId root,
                                                              UiRootState& state, const UiBindingTable& bindings,
                                                              const UiInput& input, const UiPointerFrame& pointer,
                                                              const UiPointerDefaults& pointerDefaults,
                                                              const UiTextFilter& filter,
                                                              const UiAppearance& appearance, UiText& text,
                                                              std::optional<UiEditing>& edit);

// The draw list of root's element entities laid out (elements, in draw order, from UiComputedNode and UiNodeReads):
// the canvas's backdrop, then each element with state's focus and the element activated, its own pointer state
// (UiLaidOutElement) and its edit; glyphs are
// drawn into text's atlas, and a text whose font is not in text is left out.
[[nodiscard]] UiResult<UiFrame> ComposeUiNodes(const UiRootState& state, std::span<const UiLaidOutElement> elements,
                                               const UiAppearance& appearance, UiText& text);

// A position in logical pixels of the root's camera's render target (input's CursorPosition, picking's
// PointerLocation) in physical pixels of its viewport, the space of UiComputedNode and UiInput: multiplied by
// state.scaleFactor, then state.viewportPosition taken off. Not clamped to the viewport.
[[nodiscard]] Math::Vec2 ToViewportPixels(const UiRootState& state, Math::Vec2 logicalPixels) noexcept;

// The design canvas of the document root state shows in its viewport, as the layout fits it; none: no document is
// spawned, or the viewport is not usable (no camera yet).
[[nodiscard]] std::optional<UiCanvasFit> CanvasFitOf(const UiRootState& state) noexcept;

// A position in logical pixels, as ToViewportPixels takes it, in design units from the top-left corner of the root's
// canvas: where an author puts an element at the pointer (a tooltip, a dragged picture). It is the rect position of an
// element directly in the canvas whose anchors are [0, 0]; other anchors count theirs from elsewhere. None as CanvasFitOf.
[[nodiscard]] std::optional<Math::Vec2> ToCanvasPoint(const UiRootState& state, Math::Vec2 logicalPixels) noexcept;

// The canvas of document with this id; null when it has none.
[[nodiscard]] const UiCanvas* FindCanvas(const UiDocument& document, std::string_view id) noexcept;

} // namespace GYO::Engine::Ui
