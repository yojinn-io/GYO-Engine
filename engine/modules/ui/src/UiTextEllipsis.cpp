#include "UiTextEllipsis.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine/text/Caret.hpp"

namespace GYO::Engine::Ui::Detail {

namespace {

// U+3000 IDEOGRAPHIC SPACE: with U+0020, the spaces text hangs at a soft break.
constexpr std::string_view kIdeographicSpace = "\xE3\x80\x80";

// Whether extent pixels fit in box pixels, both counted in text's 26.6 fixed point (rounded to the nearest 1/64,
// as text rounds the width it breaks at): a box sized from the text it holds, its size through design units and
// back, is a float or so off the text's own and still holds it.
[[nodiscard]] bool Fits(const float extent, const float box) noexcept {
    return std::nearbyint(static_cast<double>(extent) * 64.0) <= std::nearbyint(static_cast<double>(box) * 64.0);
}

struct ChosenEllipsis final {
    std::string_view utf8;
    float width = 0.0F;
};

// The first of the appearance's ellipsis and its fallback the font has every glyph of (Godot's TextServer falls back
// the same way); none of them: an empty ellipsis. A character the font
// does not have is shaped as glyph 0, which is .notdef in every TrueType and OpenType font.
[[nodiscard]] ChosenEllipsis ChooseEllipsis(UiText& text, const std::string_view fontId, const float sizePx,
                                            const Text::HorizontalAlign align, const UiAppearance::Text& look) {
    for (const std::string_view candidate : {std::string_view(look.ellipsis), std::string_view(look.ellipsisFallback)}) {
        const Text::TextLayout* layout = text.Layout(fontId, sizePx, candidate, align);
        if (layout == nullptr || layout->glyphs.empty()) continue;
        const bool present = std::all_of(layout->glyphs.begin(), layout->glyphs.end(),
                                         [](const Text::PositionedGlyph& glyph) { return glyph.glyph != 0; });
        if (present) return {candidate, layout->width};
    }
    return {};
}

// Where a line's own text ends: before the mandatory break that ends it (its last glyphs laid out but not drawn).
[[nodiscard]] std::uint32_t ContentEnd(const Text::TextLayout& layout, const Text::LayoutLine& line) {
    if (!line.hardBreak) return line.byteEnd;
    std::uint32_t glyph = line.glyphEnd;
    while (glyph > line.glyphBegin && !layout.glyphs[glyph - 1].visible) --glyph;
    return glyph < line.glyphEnd ? layout.glyphs[glyph].byteBegin : line.byteEnd;
}

// The last grapheme boundary inside the line's text whose caret, from the line's start, is at most room; the line's
// start when there is none. With wholeLine the end of the line's text is one more: taken when the whole line fits room
// (measured by the line's width, since at a soft break the caret at the end is the next line's).
[[nodiscard]] std::uint32_t LastFit(const Text::TextLayout& layout, const Text::LayoutLine& line,
                                    const std::uint32_t contentEnd, const float room, const bool wholeLine) {
    const std::vector<std::uint32_t>& boundaries = layout.graphemeBoundaries;
    std::uint32_t fit = line.byteBegin;
    for (auto at = std::upper_bound(boundaries.begin(), boundaries.end(), line.byteBegin);
         at != boundaries.end() && *at < contentEnd; ++at) {
        if (!Fits(Text::CaretAt(layout, Text::Caret{*at}).x - line.x, room)) return fit;
        fit = *at;
    }
    if (wholeLine && Fits(line.width, room)) fit = contentEnd;
    return fit;
}

// The line's text from its start to fit (a grapheme boundary), then the ellipsis, shaped no wider than maxWidth: one
// grapheme fewer until it fits, since laid out on its own the cut line may shape a little wider (kerning, ligatures
// across the cut). trimSpaces drops the spaces before the ellipsis (a line cut at a soft break ends with them).
void AppendCut(UiText& text, const std::string_view fontId, const float sizePx, const std::string_view utf8,
               const Text::HorizontalAlign align, const float maxWidth, const Text::TextLayout& whole,
               const Text::LayoutLine& line, std::uint32_t fit, const ChosenEllipsis& ellipsis, const bool trimSpaces,
               std::string& result) {
    std::string piece;
    for (;;) {
        piece.assign(utf8.substr(line.byteBegin, fit - line.byteBegin));
        if (trimSpaces) {
            for (;;) {
                if (!piece.empty() && piece.back() == ' ') {
                    piece.pop_back();
                } else if (piece.ends_with(kIdeographicSpace)) {
                    piece.resize(piece.size() - kIdeographicSpace.size());
                } else {
                    break;
                }
            }
        }
        piece.append(ellipsis.utf8);
        const Text::TextLayout* cut = text.Layout(fontId, sizePx, piece, align);
        if (cut == nullptr || Fits(cut->width, maxWidth) || fit == line.byteBegin) break;
        fit = std::max(line.byteBegin, SnapToGrapheme(whole, fit - 1));
    }
    result.append(piece);
}

} // namespace

std::uint32_t SnapToGrapheme(const Text::TextLayout& layout, const std::size_t offset) noexcept {
    const auto& boundaries = layout.graphemeBoundaries;
    const auto after = std::upper_bound(boundaries.begin(), boundaries.end(), static_cast<std::uint32_t>(offset));
    return after == boundaries.begin() ? 0U : *(after - 1);
}

std::optional<std::string> EllipsizeLines(UiText& text, const std::string_view fontId, const float sizePx,
                                          const std::string_view utf8, const Text::HorizontalAlign align,
                                          const float maxWidth, const UiAppearance::Text& look) {
    const Text::TextLayout* layout = text.Layout(fontId, sizePx, utf8, align);
    if (layout == nullptr || Fits(layout->width, maxWidth)) return std::nullopt;
    // The layouts UiText gives stay valid until its EndFrame, so the ones laid out below leave this one as it is.
    const Text::TextLayout& whole = *layout;
    const ChosenEllipsis ellipsis = ChooseEllipsis(text, fontId, sizePx, align, look);
    std::string result;
    result.reserve(utf8.size() + ellipsis.utf8.size() * whole.lines.size());
    for (const Text::LayoutLine& line : whole.lines) {
        if (Fits(line.width, maxWidth)) {
            result.append(utf8.substr(line.byteBegin, line.byteEnd - line.byteBegin));
            continue;
        }
        const std::uint32_t contentEnd = ContentEnd(whole, line);
        AppendCut(text, fontId, sizePx, utf8, align, maxWidth, whole, line,
                  LastFit(whole, line, contentEnd, maxWidth - ellipsis.width, false), ellipsis, false, result);
        result.append(utf8.substr(contentEnd, line.byteEnd - contentEnd));
    }
    return result;
}

std::optional<std::string> EllipsizeWrapped(UiText& text, const std::string_view fontId, const float sizePx,
                                            const std::string_view utf8, const Text::HorizontalAlign align,
                                            const float maxWidth, const float maxHeight,
                                            const UiAppearance::Text& look) {
    const Text::TextLayout* layout = text.Layout(fontId, sizePx, utf8, align, maxWidth);
    if (layout == nullptr) return std::nullopt;
    const Text::TextLayout& whole = *layout;
    std::size_t shown = 0;
    while (shown < whole.lines.size() && Fits(whole.lines[shown].top + whole.lines[shown].height, maxHeight)) ++shown;
    shown = std::max<std::size_t>(shown, 1U);
    const bool cutBelow = shown < whole.lines.size();
    const bool tooWide = std::any_of(whole.lines.begin(), whole.lines.begin() + static_cast<std::ptrdiff_t>(shown),
                                     [maxWidth](const Text::LayoutLine& line) { return !Fits(line.width, maxWidth); });
    if (!cutBelow && !tooWide) return std::nullopt;
    const ChosenEllipsis ellipsis = ChooseEllipsis(text, fontId, sizePx, align, look);
    std::string result;
    result.reserve(utf8.size() + ellipsis.utf8.size() * shown + shown);
    for (std::size_t index = 0; index < shown; ++index) {
        const Text::LayoutLine& line = whole.lines[index];
        const std::uint32_t contentEnd = ContentEnd(whole, line);
        const bool last = index + 1U == shown;
        if (last && cutBelow) {
            // The text goes on below: the last line shown ends with the ellipsis, cut as far as it needs.
            AppendCut(text, fontId, sizePx, utf8, align, maxWidth, whole, line,
                      LastFit(whole, line, contentEnd, maxWidth - ellipsis.width, true), ellipsis, true, result);
        } else if (!Fits(line.width, maxWidth)) {
            AppendCut(text, fontId, sizePx, utf8, align, maxWidth, whole, line,
                      LastFit(whole, line, contentEnd, maxWidth - ellipsis.width, false), ellipsis, false, result);
        } else {
            result.append(utf8.substr(line.byteBegin, contentEnd - line.byteBegin));
        }
        if (!last) result.push_back('\n');
    }
    return result;
}

} // namespace GYO::Engine::Ui::Detail
