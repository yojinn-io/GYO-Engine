#pragma once

// A laid-out text's grapheme boundaries, and its lines fitted to a width with an ellipsis (gyo.ui's text_overflow
// ellipsis, docs/architecture/target/v2/ui.zh-Hant.md, section 4.4).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "engine/text/TextLayout.hpp"
#include "engine/ui/UiAppearance.hpp"
#include "engine/ui/UiText.hpp"

namespace GYO::Engine::Ui::Detail {

// The largest grapheme boundary of the layout at or before offset (Text::CaretAt takes grapheme boundaries only).
[[nodiscard]] std::uint32_t SnapToGrapheme(const Text::TextLayout& layout, std::size_t offset) noexcept;

// utf8 with each line wider than maxWidth pixels (laid out in fontId at sizePx, aligned by align) cut at the last
// grapheme boundary that leaves room for an ellipsis, and the ellipsis added: look's ellipsis; its fallback when the
// font lacks a glyph of it; nothing when the font lacks one of the fallback's too. A line with no room for any of it is the ellipsis alone. None: every
// line fits as it is, or the font is not in text.
[[nodiscard]] std::optional<std::string> EllipsizeLines(UiText& text, std::string_view fontId, float sizePx,
                                                        std::string_view utf8, Text::HorizontalAlign align,
                                                        float maxWidth, const UiAppearance::Text& look);

// utf8 broken to fit maxWidth pixels (word_boundary) and fitted to maxWidth x maxHeight with an ellipsis (Godot's Label
// with autowrap: label.cpp's OVERRUN_ENFORCE_ELLIPSIS on the last visible line): the lines past the last one whose
// bottom is within maxHeight are left out and that line ends with the ellipsis; a line still wider than maxWidth (a
// word with no break opportunity) is cut as EllipsizeLines cuts it. The first line is kept when none is within
// maxHeight. The lines kept are joined by line feeds, so laid out at maxWidth again the text breaks where it broke
// here. None: every line fits as it is, or the font is not in text.
[[nodiscard]] std::optional<std::string> EllipsizeWrapped(UiText& text, std::string_view fontId, float sizePx,
                                                          std::string_view utf8, Text::HorizontalAlign align,
                                                          float maxWidth, float maxHeight,
                                                          const UiAppearance::Text& look);

} // namespace GYO::Engine::Ui::Detail
