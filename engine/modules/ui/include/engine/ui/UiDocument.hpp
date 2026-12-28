#pragma once

// The gyo.ui Data Contract, versions 1 to 11, as data (docs/architecture/target/v2/ui.zh-Hant.md, section 4.1; ported
// from master's engine/ui/include/engine/ui/UiDocument.hpp). Editor and runtime exchange it; its reading, validation
// and writing are UiDocumentCodec.hpp.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::Ui {

inline constexpr std::string_view kUiSchemaName = "gyo.ui";
// The newest version this reader reads and writes, and the oldest it reads.
// Version 2 adds text_field and the string action payload; version 3, text_overflow; version 4, line_break, visible,
// a rect's position read from a value source, fit_content and the size limits; version 5, pickable; version 6, a
// background's hovered colour, a button's activate_on and a canvas's hover_moves_focus; version 7, the expand scale
// mode; version 8, the color type and a colour read from a value source or selected by a list item field, in every
// colour an element names; version 9, rounded corners, a border, a sliced image and a slider that hides its value;
// version 10, a rect's anchors read from a value source; version 11, an image's picture read from one.
inline constexpr std::uint32_t kUiSchemaVersion = 11;
inline constexpr std::uint32_t kUiSchemaMinimumVersion = 1;

// How the design canvas is fitted into the viewport; the scale is the same in both, the largest at which the design
// size fits (Godot's content_scale_aspect keep and expand, scene/main/window.cpp:1399-1429).
enum class UiScaleMode : std::uint8_t {
    // The design size, centred: a viewport of another shape has empty bars.
    Fit,
    // Version 7: the whole viewport. The axis with room to spare is longer than the design size, so anchors reach the
    // viewport's edges.
    Expand,
};

struct UiDesignCanvas final {
    Math::Vec2 size{1280.0F, 720.0F};
    UiScaleMode scaleMode{UiScaleMode::Fit};
};

enum class UiActionPayloadType : std::uint8_t {
    None,
    Number,
    String, // version 2
};

struct UiActionDeclaration final {
    std::string id;
    UiActionPayloadType payload{UiActionPayloadType::None};
};

enum class UiScalarType : std::uint8_t {
    String,
    Integer,
    Number,
    Boolean,
    Enum,
    Color, // version 8
};

enum class UiBindingType : std::uint8_t {
    String,
    Integer,
    Number,
    Boolean,
    Enum,
    List,
    Color, // version 8
};

struct UiBindingDeclaration final {
    std::string id;
    UiBindingType type{UiBindingType::String};
    std::vector<std::string> enumValues;
    std::map<std::string, UiScalarType, std::less<>> itemFields;
    // A sample value for a tool's preview (PreviewBindings, UiLayout.hpp); none: the preview's binding table has no
    // value for it. The run time (world_ui) never reads it.
    std::optional<UiBindingValue> preview;
};

enum class UiValueReferenceKind : std::uint8_t {
    Binding,
    ItemField,
};

struct UiValueReference final {
    UiValueReferenceKind kind{UiValueReferenceKind::Binding};
    std::string id;

    friend bool operator==(const UiValueReference&, const UiValueReference&) = default;
};

// A document that does not write a rect, or some of its members, gets these: the element fills its parent (Godot's
// Full Rect). Index 0 of the two-axis members is x, 1 is y.
struct UiRectTransform final {
    Math::Vec2 anchorMin{0.0F, 0.0F};
    Math::Vec2 anchorMax{1.0F, 1.0F};
    Math::Vec2 pivot{0.5F, 0.5F};
    Math::Vec2 position{};
    Math::Vec2 sizeDelta{};
    // Version 4: an axis whose position is read from a binding or a list item field (a number or an integer, in
    // design canvas units) instead of position.
    std::array<std::optional<UiValueReference>, 2> positionSources;
    // Version 10: the same for anchor_min and anchor_max, so a line can be as long as a share of its parent (a health
    // bar's fill). The value is held in [0, 1]; a maximum that comes out below its minimum is the minimum.
    std::array<std::optional<UiValueReference>, 2> anchorMinSources;
    std::array<std::optional<UiValueReference>, 2> anchorMaxSources;
    // Version 4: the axes sized by the element's content (anchors on that axis at one point), not by size_delta;
    // none: not written (neither is), written back as read.
    std::optional<std::array<bool, 2>> fitContent;
    // Version 4: the limits the size is held in on each axis, in design canvas units; none: no limit.
    std::array<std::optional<float>, 2> minSize;
    std::array<std::optional<float>, 2> maxSize;
};

struct UiTextPlaceholder final {
    UiValueReference value;
    UiNumberFormat format{};
};

enum class UiTextSourceKind : std::uint8_t {
    Literal,
    Value,
    Compose,
    Select,
};

struct UiTextSource final {
    UiTextSourceKind kind{UiTextSourceKind::Literal};
    std::string literal;
    UiValueReference value;
    UiNumberFormat format{};
    std::string composeFormat;
    std::map<std::string, UiTextPlaceholder, std::less<>> placeholders;
    // What selects: a boolean or enum binding, or from version 8 a boolean list item field (as a colour's selection).
    UiValueReference selection;
    std::map<std::string, std::string, std::less<>> cases;
};

// Where a colour an element names comes from: one of a colour in the document's colors, one of them selected by a
// boolean or enum (a binding, or from version 8 a boolean list item field), or (version 8) a value source of type
// color. One source per colour, so a colour is never both written and read.
enum class UiColorSourceKind : std::uint8_t {
    Color,
    Select,
    Value, // version 8
};

struct UiColorSource final {
    UiColorSourceKind kind{UiColorSourceKind::Color};
    // Each member is initialized, so a source built by naming only its kind's members (UiColorSource{.color = ...})
    // leaves the others empty without GCC's -Wmissing-field-initializers.
    // Color: a name in the document's colors.
    std::string color{};
    // Select: what selects the case (a list item field from version 8), and the colour name of each case.
    UiValueReference selection{};
    std::map<std::string, std::string, std::less<>> cases{};
    // Value: the binding or list item field the colour is read from.
    UiValueReference value{};

    friend bool operator==(const UiColorSource&, const UiColorSource&) = default;
};

struct UiTextStyle final {
    std::string font;
    float pointSize{16.0F};
    // None: white.
    std::optional<UiColorSource> color;
    UiHorizontalAlign horizontalAlign{UiHorizontalAlign::Left};
    UiVerticalAlign verticalAlign{UiVerticalAlign::Top};
    // None: not written, which is clip. A text field's text does not take it (the field shows its caret and
    // composition instead).
    std::optional<UiTextOverflow> overflow;
    // Version 4. None: not written, which is no_wrap. Only a text's and a button's text takes it.
    std::optional<UiLineBreak> lineBreak;
};

// The colours of a pressable element's background (these, a slider's track, fill and thumb, a placeholder's) are
// written as a name in the document's colors, or from version 8 as a selection or a value source; none: not written.
// A fill not written is not drawn; a placeholder's colour not written is its text colour at 0.6 of its alpha.
struct UiButtonColors final {
    std::optional<UiColorSource> normal;
    std::optional<UiColorSource> focused;
    std::optional<UiColorSource> pressed;
    // Version 6: under the pointer. Not filled when not written (a version 5 document written back stays one); drawn
    // as normal then.
    std::optional<UiColorSource> hovered;
};

// Version 9: a line along the inside of an element's edges. It takes no room: the children, the text and fit_content
// are laid out as without it (the layout is anchors, not CSS's boxes, so a border added moves nothing).
struct UiBorder final {
    // Left, top, right, bottom, in design canvas units; 0: no line on that side.
    std::array<float, 4> width{};
    // panel: its colour, always written.
    std::optional<UiColorSource> color;
    // button, horizontal_slider, text_field: its colour in each state, normal always written. A state not written is
    // left not written, unlike background's (composition falls back the same way).
    UiButtonColors colors;
};

// Version 9: an image cut by four lines into nine parts (a 9-slice). The corners keep their shape, the edges stretch
// along the element and the middle fills it.
struct UiSlice final {
    // How far each line is from the edge of the part source_uv selects: left, top, right, bottom, in the picture's
    // pixels.
    std::array<float, 4> insets{};
    // The design canvas units a pixel of the picture is drawn at in the corners; none: not written, which is 1.
    std::optional<float> scale;
};

// When a button acts on the pointer (version 6): on the press, or on the release over the button it was pressed on
// (a click: picking's PointerClicked).
enum class UiActivateOn : std::uint8_t {
    Press,
    Release,
};

// "press" / "release"; none for another name.
[[nodiscard]] std::optional<UiActivateOn> UiActivateOnFromName(std::string_view name) noexcept;
[[nodiscard]] std::string_view UiActivateOnName(UiActivateOn value) noexcept;

enum class UiElementType : std::uint8_t {
    Container,
    Panel,
    Image,
    Text,
    Button,
    HorizontalSlider,
    FixedStepList,
    TextField, // version 2
};

// Closed v1 element representation. Fields not used by an element kind remain
// at their defaults and are never serialized.
struct UiElement final {
    UiElementType type{UiElementType::Container};
    std::string id;
    UiRectTransform rect;
    std::vector<UiElement> children;
    // Version 4: a boolean binding or list item field; false leaves the element, its list items and its children out
    // of the frame. None: always shown.
    std::optional<UiValueReference> visible;
    // Version 5: false keeps the element and everything under it out of the pointer's hits (picking's Pickable that
    // neither hovers nor blocks); true is what an element that does not write it is. A true under a false does not
    // bring the pointer back. None: not written.
    std::optional<bool> pickable;

    // Version 9, panel, button, horizontal_slider and text_field. The corners' radii: top left, top right, bottom
    // right, bottom left, in design canvas units; none: not written, which is square.
    std::optional<std::array<float, 4>> radius;
    std::optional<UiBorder> border;

    // panel (its colour), image (its tint); none: not drawn
    std::optional<UiColorSource> color;

    // image: its picture's asset id, written or (version 11) read, never both. The loader references a written one with
    // the document; one that is read is loaded once it is drawn (world_ui), and an empty id draws nothing.
    std::string textureAsset;
    // Version 11: a string binding or list item field.
    std::optional<UiValueReference> textureSource;
    Math::Rect sourceUv{0.0F, 0.0F, 1.0F, 1.0F};
    // Version 9; none: stretched whole.
    std::optional<UiSlice> slice;

    // text / button
    UiTextSource text;
    UiTextStyle textStyle;

    // button / horizontal_slider
    std::string action;
    UiButtonColors background;
    // button, version 6; none: not written, the default of ui_pointer's data (world_ui's ui_pointer.defaults.json).
    std::optional<UiActivateOn> activateOn;

    // horizontal_slider
    std::string binding;
    double minimum{};
    double maximum{1.0};
    double step{0.1};
    UiNumberFormat valueFormat{};
    // Version 9: false leaves the value out and gives the label the whole line; none: not written, which is true.
    std::optional<bool> showValue;
    std::optional<UiColorSource> trackColor;
    std::optional<UiColorSource> fillColor;
    std::optional<UiColorSource> thumbColor;

    // fixed_step_list
    std::size_t maxItems{};
    Math::Vec2 itemStep{};
    std::vector<UiElement> itemTemplate;

    // text_field (also binding, action, background and textStyle); the
    // length counts code points.
    std::size_t maxLength{};
    std::string placeholder;
    std::optional<UiColorSource> placeholderColor;
};

struct UiCanvas final {
    std::string id;
    std::string backdropColor;
    std::optional<std::string> defaultFocus;
    std::optional<std::string> cancelAction;
    std::vector<std::string> focusOrder;
    // Version 6: true moves the focus to the element the pointer moves onto (a menu); none: not written, the default
    // of ui_pointer's data.
    std::optional<bool> hoverMovesFocus;
    std::vector<UiElement> children;
};

struct UiDocument final {
    // Written back as is; a document built in code stays version 1 unless it
    // needs a later one (text_field or a string payload: 2; text_overflow: 3; line_break, visible, a position source,
    // fit_content or a size limit: 4; the expand scale mode: 7; the color type, a colour's value source or list item
    // field selection, or a selection or value source in a colour written as a name before: 8; radius, border, slice or
    // show_value: 9; an anchor source: 10; a texture source: 11).
    std::uint32_t version{kUiSchemaMinimumVersion};
    UiDesignCanvas designCanvas;
    std::map<std::string, std::string, std::less<>> fonts;
    std::string defaultFont;
    std::map<std::string, UiColor, std::less<>> colors;
    std::vector<UiActionDeclaration> actions;
    std::vector<UiBindingDeclaration> bindings;
    std::vector<UiCanvas> canvases;
};

} // namespace GYO::Engine::Ui
