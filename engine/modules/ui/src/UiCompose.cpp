#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Scalar.hpp"
#include "engine/text/Caret.hpp"
#include "engine/ui/UiDocumentCodec.hpp"
#include "UiDetail.hpp"
#include "UiTextEllipsis.hpp"

namespace GYO::Engine::Ui {
using namespace Detail;

namespace {

void AppendGlyphs(UiText& text, const PlacedText& placed, const UiColor color, const Math::Rect clip,
                  UiDrawList& drawList) {
    const Text::RasterResult raster = text.Rasterize(*placed.layout);
    for (std::size_t index = 0; index < raster.placements.size(); ++index) {
        const Text::GlyphPlacement& placement = raster.placements[index];
        if (placement.status != Text::GlyphRasterStatus::Placed) continue;
        const Text::PositionedGlyph& glyph = placed.layout->glyphs[index];
        const Math::Rect rect{
            placed.origin.x + std::round(glyph.x) + static_cast<float>(placement.left),
            placed.origin.y + std::round(glyph.y) - static_cast<float>(placement.top),
            static_cast<float>(placement.rect.width),
            static_cast<float>(placement.rect.height),
        };
        drawList.commands.emplace_back(UiGlyphDraw{rect, placement.page, placement.rect.x, placement.rect.y, color, clip});
    }
}

// What composing a root's elements reads besides each element: its focus (drawn while it is visible) and the element
// the keys activated this frame.
struct ComposeContext final {
    const UiDocument& document;
    std::optional<Kernel::EntityId> focused;
    bool focusVisible;
    std::optional<Kernel::EntityId> activated;
    UiCanvasFit fit;
    const UiAppearance& appearance;
    UiFrame& frame;
    UiText& text;
};

// The width an element's text lines are fitted to: none for clip (the default), width for ellipsis.
[[nodiscard]] std::optional<float> FitWidth(const UiElement& element, const float width) noexcept {
    switch (element.textStyle.overflow.value_or(UiTextOverflow::Clip)) {
    case UiTextOverflow::Clip: return std::nullopt;
    case UiTextOverflow::Ellipsis: return width;
    }
    return std::nullopt;
}

// utf8 in element's font and size, aligned in pixelBounds, its lines wider than fitWidth ellipsized (none: left as
// they are, clipped by clipPixels); an empty text, or one whose font is not in text, draws nothing. A text that wraps
// (line_break word_boundary) breaks its lines to fit pixelBounds' width, and with fitWidth the lines below
// pixelBounds' height are left out and the last one shown ends with the ellipsis (Detail::EllipsizeWrapped).
void AppendText(const UiElement& element, const std::string_view utf8, const UiColor color,
                const UiHorizontalAlign align, const Math::Rect pixelBounds, const std::optional<float> fitWidth,
                const Math::Rect clipPixels, ComposeContext& context) {
    if (utf8.empty()) return;
    const std::string& font = FontAssetOf(element, context.document);
    const float sizePx = element.textStyle.pointSize * context.fit.scale;
    const std::optional<float> wrapWidth = Wraps(element) ? std::optional<float>(pixelBounds.width) : std::nullopt;
    std::optional<std::string> fitted;
    if (fitWidth && wrapWidth) {
        fitted = Detail::EllipsizeWrapped(context.text, font, sizePx, utf8, ToTextAlign(align), *fitWidth,
                                          pixelBounds.height, context.appearance.text);
    } else if (fitWidth) {
        fitted = Detail::EllipsizeLines(context.text, font, sizePx, utf8, ToTextAlign(align), *fitWidth,
                                        context.appearance.text);
    }
    const PlacedText placed = PlaceText(context.text, font, sizePx, fitted ? std::string_view(*fitted) : utf8, align,
                                        element.textStyle.verticalAlign, pixelBounds, wrapWidth);
    if (placed.layout == nullptr) return;
    AppendGlyphs(context.text, placed, color, clipPixels, context.frame.drawList);
}

// A text field's editing marks over its text: the selection, the composition's underline and the caret. Offsets are
// bytes of the shown text.
void AppendEditMarks(const PlacedText& placed, const UiEditing& edit, const std::size_t shownSize, const float sizePx,
                     const UiColor color, const Math::Rect clip, const Math::Rect field, ComposeContext& context) {
    const Text::TextLayout& layout = *placed.layout;
    UiDrawList& drawList = context.frame.drawList;
    const UiAppearance::TextField& look = context.appearance.textField;
    std::vector<Text::Rect> rects;
    if (edit.selectAll && shownSize > 0) {
        Text::RangeRects(layout, 0, Detail::SnapToGrapheme(layout, shownSize), rects);
        UiColor shade = color;
        shade.alpha *= look.selectionAlpha;
        for (const Text::Rect& r : rects) {
            drawList.commands.emplace_back(UiQuadDraw{{placed.origin.x + r.x, placed.origin.y + r.y, r.width, r.height}, shade, clip});
        }
    }
    const float thickness = Math::Max(1.0F, std::round(sizePx * look.compositionUnderline));
    const std::uint32_t compositionBegin = Detail::SnapToGrapheme(layout, edit.cursor);
    const std::uint32_t compositionEnd = Detail::SnapToGrapheme(layout, edit.cursor + edit.composition.size());
    if (compositionEnd > compositionBegin) {
        rects.clear();
        Text::RangeRects(layout, compositionBegin, compositionEnd, rects);
        for (const Text::Rect& r : rects) {
            drawList.commands.emplace_back(UiQuadDraw{
                {placed.origin.x + r.x, placed.origin.y + r.y + r.height - thickness, r.width, thickness}, color, clip});
        }
    }
    // The composition's caret is in bytes of the composition (input's unit); SnapToGrapheme keeps it on a boundary.
    const std::size_t cursor = edit.compositionCursorByte < 0
        ? edit.cursor + edit.composition.size()
        : edit.cursor + Math::Min(static_cast<std::size_t>(edit.compositionCursorByte), edit.composition.size());
    const Text::CaretRect caret = Text::CaretAt(layout, Text::Caret{Detail::SnapToGrapheme(layout, cursor)});
    const float width = Math::Max(1.0F, std::round(sizePx * look.caretWidth));
    drawList.commands.emplace_back(UiQuadDraw{
        {placed.origin.x + caret.x, placed.origin.y + caret.top, width, caret.height}, color, clip});
    context.frame.editArea = UiEditArea{field, placed.origin.x + caret.x - field.x};
}

// The part of box share names (its x, y, width and height as shares of box's).
[[nodiscard]] Math::Rect Share(const Math::Rect box, const Math::Rect share) noexcept {
    return {box.x + box.width * share.x, box.y + box.height * share.y, box.width * share.width,
            box.height * share.height};
}

// A quad of the colour; a colour not written draws nothing.
void AppendFill(UiDrawList& drawList, const Math::Rect rect, const std::optional<UiColor> color, const Math::Rect clip) {
    if (!color) return;
    drawList.commands.emplace_back(UiQuadDraw{rect, *color, clip});
}

// An interactive element's state as drawn, the first that holds (uGUI's Pressed > Selected > Highlighted > Normal).
enum class DrawnState : std::uint8_t { Normal, Hovered, Focused, Pressed };

[[nodiscard]] DrawnState StateOf(const bool pressed, const bool focused, const bool hovered) noexcept {
    if (pressed) return DrawnState::Pressed;
    if (focused) return DrawnState::Focused;
    if (hovered) return DrawnState::Hovered;
    return DrawnState::Normal;
}

// The background or border colour of a pressable element in its state, resolved. A state not written is the one before it
// (pressed: focused; focused: normal; hovered: normal), as the reader fills a background's first two, so a document
// drawn and the same document written and read again draw alike; a state read from a binding falls back the same way.
[[nodiscard]] std::optional<UiColor> StateColor(const UiStateColors& colors, const DrawnState state) noexcept {
    const std::optional<UiColor> whenFocused = colors.focused ? colors.focused : colors.normal;
    switch (state) {
    case DrawnState::Pressed: return colors.pressed ? colors.pressed : whenFocused;
    case DrawnState::Focused: return whenFocused;
    case DrawnState::Hovered: return colors.hovered ? colors.hovered : colors.normal;
    case DrawnState::Normal: break;
    }
    return colors.normal;
}

// An element's fill and, from version 9, its border and corners. An element that writes neither is the quad it was
// before, its edges where the layout put them.
void AppendBox(const UiLaidOutElement& laid, const std::optional<UiColor> fill, const std::optional<UiColor> borderColor,
               ComposeContext& context) {
    const UiElement& element = *laid.element;
    UiDrawList& drawList = context.frame.drawList;
    if (!element.radius && !element.border) {
        AppendFill(drawList, laid.boundsPixels, fill, laid.clipPixels);
        return;
    }
    const Math::Rect rect = SnapToPixels(laid.boundsPixels);
    if (rect.width <= 0.0F || rect.height <= 0.0F) return;
    UiBoxDraw box;
    box.rect = rect;
    box.fill = fill;
    if (borderColor) {
        box.border = BorderIn(element, rect, context.fit.scale);
        box.borderColor = *borderColor;
    }
    box.radius = laid.radiusPixels;
    box.clip = laid.clipPixels;
    drawList.commands.emplace_back(box);
}

// Composition of one element (laid out: where it is, what it reads, its edit, the pointer on it).
void ComposeElement(const UiLaidOutElement& laid, ComposeContext& context) {
    const UiElement& element = *laid.element;
    const Math::Rect pixels = laid.boundsPixels;
    const Math::Rect clipPixels = laid.clipPixels;
    const UiNodeReads& reads = *laid.reads;
    const UiEditing* edit = laid.editing;
    UiDrawList& drawList = context.frame.drawList;
    // Pressed: by a pointer still on it, or activated by the keys this frame (one frame's flash).
    const bool pressed = laid.pressed || context.activated == laid.node;
    const bool focused = context.focusVisible && context.focused == laid.node;
    const DrawnState drawn = StateOf(pressed, focused, laid.hovered);
    // A text colour the document does not write is the appearance's.
    const UiColor textColor = reads.textColor.value_or(context.appearance.text.color);

    switch (element.type) {
    case UiElementType::Container:
    case UiElementType::FixedStepList:
        // The walk composes a list's items.
        break;
    case UiElementType::Panel:
        AppendBox(laid, reads.color, reads.border.normal, context);
        break;
    case UiElementType::Image: {
        if (reads.textureAsset.empty()) break;
        // A tint the document does not write is the appearance's.
        UiImageDraw image{pixels, element.sourceUv, reads.textureAsset,
                          reads.color.value_or(context.appearance.image.tint), clipPixels, std::nullopt};
        if (element.slice) {
            image.rect = SnapToPixels(pixels);
            // Held in a float's range: the product of two finite ones may be past it.
            const float scale = element.slice->scale.value_or(1.0F) * context.fit.scale;
            image.slice = UiImageSlice{element.slice->insets, Math::Min(scale, (std::numeric_limits<float>::max)())};
        }
        drawList.commands.emplace_back(std::move(image));
        break;
    }
    case UiElementType::Text:
        AppendText(element, reads.text, textColor, element.textStyle.horizontalAlign, pixels,
                   FitWidth(element, pixels.width), clipPixels, context);
        break;
    case UiElementType::Button:
        AppendBox(laid, StateColor(reads.background, drawn), StateColor(reads.border, drawn), context);
        AppendText(element, reads.text, textColor, element.textStyle.horizontalAlign, pixels,
                   FitWidth(element, pixels.width), clipPixels, context);
        break;
    case UiElementType::HorizontalSlider: {
        AppendBox(laid, StateColor(reads.background, drawn), StateColor(reads.border, drawn), context);
        const double clamped = Math::Clamp(std::get<double>(*reads.value), element.minimum, element.maximum);
        const float ratio = static_cast<float>((clamped - element.minimum) / (element.maximum - element.minimum));
        const UiAppearance::Slider& look = context.appearance.slider;
        const Math::Rect textBounds = Share(pixels, look.label);
        // The value is shown whole; the label fits in what is left of the line beside it: all of it when the value is
        // not shown (version 9).
        const bool showsValue = element.showValue.value_or(true);
        const std::string value = FormatScalar(UiScalarValue{clamped}, element.valueFormat);
        const Text::TextLayout* valueLayout = !showsValue ? nullptr :
            context.text.Layout(FontAssetOf(element, context.document), element.textStyle.pointSize * context.fit.scale,
                                value, Text::HorizontalAlign::Right);
        const float valueWidth = valueLayout == nullptr ? 0.0F : valueLayout->width;
        AppendText(element, reads.text, textColor, UiHorizontalAlign::Left, textBounds,
                   FitWidth(element, Math::Max(0.0F, textBounds.width - valueWidth)), clipPixels, context);
        if (showsValue) {
            AppendText(element, value, textColor, UiHorizontalAlign::Right, textBounds, std::nullopt, clipPixels,
                       context);
        }
        Math::Rect track = Share(pixels, look.track);
        track.height = Math::Max(look.trackMinHeight, track.height);
        AppendFill(drawList, track, reads.trackColor, clipPixels);
        AppendFill(drawList, {track.x, track.y, track.width * ratio, track.height}, reads.fillColor, clipPixels);
        // The thumb is centred on the value and on the track.
        const float thumbWidth = Math::Max(look.thumbMinWidth, pixels.height * look.thumbWidth);
        AppendFill(drawList,
                   {track.x + track.width * ratio - thumbWidth * 0.5F,
                    track.y - track.height * ((look.thumbHeight - 1.0F) * 0.5F), thumbWidth,
                    track.height * look.thumbHeight},
                   reads.thumbColor, clipPixels);
        break;
    }
    case UiElementType::TextField: {
        const bool editing = edit != nullptr;
        const DrawnState state = StateOf(editing || pressed, focused, laid.hovered);
        AppendBox(laid, StateColor(reads.background, state), StateColor(reads.border, state), context);
        UiColor color = textColor;
        std::string shown;
        if (editing) {
            shown = edit->text;
            shown.insert(edit->cursor, edit->composition);
        } else {
            shown = std::get<std::string>(*reads.value);
            if (shown.empty() && !element.placeholder.empty()) {
                shown = element.placeholder;
                if (reads.placeholderColor) {
                    color = *reads.placeholderColor;
                } else {
                    color.alpha *= context.appearance.textField.placeholderAlpha;
                }
            }
        }
        // The text is inset like the slider's label and clipped to the field: a field does not scroll, so it is
        // sized for its max_length.
        const Math::Rect fieldClip = Math::Intersection(clipPixels, pixels);
        const float sizePx = element.textStyle.pointSize * context.fit.scale;
        // An empty field being edited is laid out too: its caret is a line high.
        const PlacedText placed = PlaceText(context.text, FontAssetOf(element, context.document), sizePx, shown,
                                            element.textStyle.horizontalAlign, element.textStyle.verticalAlign,
                                            FieldTextBounds(pixels, context.appearance.textField.inset));
        if (placed.layout == nullptr) break;
        if (!shown.empty()) AppendGlyphs(context.text, placed, color, fieldClip, drawList);
        if (editing) AppendEditMarks(placed, *edit, shown.size(), sizePx, color, fieldClip, pixels, context);
        break;
    }
    }
}

} // namespace

UiResult<UiFrame> ComposeUiNodes(const UiRootState& state, const std::span<const UiLaidOutElement> elements,
                                 const UiAppearance& appearance, UiText& text) {
    // A root is composed once its canvas is spawned (world_ui's SyncUiNodes).
    GYO_ASSERT(state.spawnedDocument != nullptr);
    const UiDocument& document = *state.spawnedDocument;
    const UiCanvas* canvas = FindCanvas(document, state.spawnedCanvas);
    GYO_ASSERT(canvas != nullptr);
    if (!IsValidViewport(state.viewport)) {
        return Base::Err(RuntimeError(UiFailureCode::RuntimeState, "UI viewport must be finite and positive"));
    }
    const auto backdrop = document.colors.find(canvas->backdropColor);
    if (backdrop == document.colors.end()) {
        return Base::Err(RuntimeError(UiFailureCode::MissingReference, "active canvas backdrop color is missing"));
    }
    UiFrame result;
    const Math::Rect viewportRect{0.0F, 0.0F, state.viewport.width, state.viewport.height};
    result.drawList.commands.emplace_back(UiQuadDraw{viewportRect, backdrop->second, viewportRect});
    ComposeContext context{document, state.focused, state.focusVisible, state.activated,
                           FitDesignCanvas(document.designCanvas, state.viewport), appearance, result, text};
    for (const UiLaidOutElement& element : elements) ComposeElement(element, context);
    return result;
}

} // namespace GYO::Engine::Ui
