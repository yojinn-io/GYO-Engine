#include "UiTextOverflow.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "engine/text/TextLayout.hpp"

namespace GYO::Engine::Ui::Detail {

namespace {

// U+2026 HORIZONTAL ELLIPSIS, and what stands for it in a font without it (Godot's TextServer does the same).
constexpr std::string_view kEllipsis = "\xE2\x80\xA6";
constexpr std::string_view kFullStops = "...";

struct Ellipsis final {
    std::string_view utf8;
    float width = 0.0F;
};

// The first of U+2026 and "..." whose every glyph the font has (none is .notdef); none of them: an empty ellipsis.
[[nodiscard]] Ellipsis ChooseEllipsis(UiText& text, const std::string_view fontId, const float sizePx) {
    for (const std::string_view candidate : {kEllipsis, kFullStops}) {
        const Text::TextLayout* layout = text.Layout(fontId, sizePx, candidate);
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

// The last grapheme boundary inside the line's text whose pen position, from the line's start, is at most room; the
// line's start when there is none.
[[nodiscard]] std::uint32_t LastFit(const Text::TextLayout& layout, const Text::LayoutLine& line,
                                    const std::uint32_t contentEnd, const float room) {
    const std::vector<std::uint32_t>& boundaries = layout.graphemeBoundaries;
    std::uint32_t fit = line.byteBegin;
    std::uint32_t glyph = line.glyphBegin;
    for (auto at = std::upper_bound(boundaries.begin(), boundaries.end(), line.byteBegin);
         at != boundaries.end() && *at < contentEnd; ++at) {
        while (glyph < line.glyphEnd && layout.glyphs[glyph].byteBegin < *at) ++glyph;
        if (glyph == line.glyphEnd) break;
        if (layout.glyphs[glyph].penX - line.x > room) break;
        fit = *at;
    }
    return fit;
}

// The grapheme boundary before offset, not before the line's start.
[[nodiscard]] std::uint32_t PreviousBoundary(const Text::TextLayout& layout, const Text::LayoutLine& line,
                                             const std::uint32_t offset) {
    const std::vector<std::uint32_t>& boundaries = layout.graphemeBoundaries;
    const auto at = std::lower_bound(boundaries.begin(), boundaries.end(), offset);
    if (at == boundaries.begin()) return line.byteBegin;
    return std::max(line.byteBegin, *(at - 1));
}

} // namespace

std::optional<std::string> EllipsizeLines(UiText& text, const std::string_view fontId, const float sizePx,
                                          const std::string_view utf8, const float maxWidth) {
    const Text::TextLayout* layout = text.Layout(fontId, sizePx, utf8);
    if (layout == nullptr || layout->width <= maxWidth) return std::nullopt;
    // Copied: the Layout calls below may add to the cache the pointer is into.
    const Text::TextLayout whole = *layout;
    const Ellipsis ellipsis = ChooseEllipsis(text, fontId, sizePx);
    std::string result;
    result.reserve(utf8.size() + ellipsis.utf8.size() * whole.lines.size());
    std::string piece;
    for (const Text::LayoutLine& line : whole.lines) {
        if (line.width <= maxWidth) {
            result.append(utf8.substr(line.byteBegin, line.byteEnd - line.byteBegin));
            continue;
        }
        const std::uint32_t contentEnd = ContentEnd(whole, line);
        std::uint32_t fit = LastFit(whole, line, contentEnd, maxWidth - ellipsis.width);
        // Laid out on its own the cut line may shape a little wider (kerning, ligatures across the cut): one grapheme
        // fewer until it fits.
        for (;;) {
            piece.assign(utf8.substr(line.byteBegin, fit - line.byteBegin));
            piece.append(ellipsis.utf8);
            const Text::TextLayout* cut = text.Layout(fontId, sizePx, piece);
            if (cut == nullptr || cut->width <= maxWidth || fit == line.byteBegin) break;
            fit = PreviousBoundary(whole, line, fit);
        }
        result.append(piece);
        result.append(utf8.substr(contentEnd, line.byteEnd - contentEnd));
    }
    return result;
}

} // namespace GYO::Engine::Ui::Detail
