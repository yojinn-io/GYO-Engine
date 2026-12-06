#pragma once

// A text's lines fitted to a width (gyo.ui's text_overflow, docs/architecture/target/v2/ui.zh-Hant.md, section 4.4).

#include <optional>
#include <string>
#include <string_view>

#include "engine/ui/UiText.hpp"

namespace GYO::Engine::Ui::Detail {

// utf8 with each line wider than maxWidth pixels (laid out in fontId at sizePx) cut at the last grapheme boundary that
// leaves room for an ellipsis, and the ellipsis added: U+2026; "..." when the font has no U+2026; nothing when it has no
// full stop either. A line with no room for any of it is the ellipsis alone. None: every line fits as it is, or the
// font is not in text.
[[nodiscard]] std::optional<std::string> EllipsizeLines(UiText& text, std::string_view fontId, float sizePx,
                                                        std::string_view utf8, float maxWidth);

} // namespace GYO::Engine::Ui::Detail
