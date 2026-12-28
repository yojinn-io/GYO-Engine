#pragma once

// What the ui Module's layout (UiLayout.cpp), composition (UiCompose.cpp) and interaction (UiInteract.cpp) share:
// reading a binding, the canvas fit, placing a text in its bounds, the failure they tell. Not public.

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "engine/math/geometry/Rect.hpp"
#include "engine/text/TextLayout.hpp"
#include "engine/text/TextStyle.hpp"
#include "engine/ui/UiDocument.hpp"
#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::Ui::Detail {

// A laid-out text aligned in its bounds: the layout's top-left corner on a whole pixel.
struct PlacedText final {
    const Text::TextLayout* layout{};
    Math::Vec2 origin{};
};

[[nodiscard]] Text::HorizontalAlign ToTextAlign(UiHorizontalAlign align) noexcept;

// Null layout: the font is not in text (the text is not drawn this frame). With wrapWidth the lines break to fit it
// and are aligned within it (the text Module aligns them), so the block is wrapWidth wide.
[[nodiscard]] PlacedText PlaceText(UiText& text, const std::string& fontAsset, float sizePx, std::string_view utf8,
                                   UiHorizontalAlign horizontal, UiVerticalAlign vertical, Math::Rect bounds,
                                   std::optional<float> wrapWidth = std::nullopt);

// The bounds a text field's text is laid out in: insetShare of its width in from its left and right edges (the
// appearance's text_field.inset).
[[nodiscard]] Math::Rect FieldTextBounds(Math::Rect pixels, float insetShare) noexcept;

[[nodiscard]] UiFailure RuntimeError(UiFailureCode code, std::string message, std::string path = {});

[[nodiscard]] bool IsValidViewport(UiViewport viewport) noexcept;

// The value bound to id, checked against its declaration.
[[nodiscard]] UiResult<const UiBindingValue*> ResolveBinding(const UiDocument& document, const UiBindingTable& bindings,
                                                             std::string_view id);

[[nodiscard]] std::string FormatScalar(const UiScalarValue& value, UiNumberFormat format);

// The font asset id an element's text uses. Validate guarantees the alias exists.
[[nodiscard]] const std::string& FontAssetOf(const UiElement& element, const UiDocument& document);

[[nodiscard]] bool Wraps(const UiElement& element) noexcept;

// Whether an anchor of axis is read from a value source (version 10), so the anchors may be apart, or not, in any frame.
[[nodiscard]] inline bool IsAnchorRead(const UiRectTransform& rect, const std::size_t axis) noexcept {
    return rect.anchorMinSources[axis].has_value() || rect.anchorMaxSources[axis].has_value();
}

// An element's edges on whole pixels: those a filled rectangle covers (a pixel is covered when its centre lies in
// [left, right) and [top, bottom)), so a box and a plain quad at the same place cover the same pixels.
[[nodiscard]] Math::Rect SnapToPixels(Math::Rect pixels) noexcept;

// The border's widths and the corners' radii of an element (version 9) as drawn in rect, whose edges are whole pixels;
// the document's lengths times scale. Zero when not written.
[[nodiscard]] std::array<float, 4> BorderIn(const UiElement& element, Math::Rect rect, float scale) noexcept;
[[nodiscard]] std::array<float, 4> RadiusIn(const UiElement& element, Math::Rect rect, float scale) noexcept;

} // namespace GYO::Engine::Ui::Detail
