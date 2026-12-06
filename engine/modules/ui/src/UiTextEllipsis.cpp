#include "UiTextEllipsis.hpp"

#include <algorithm>
#include <vector>

#include "engine/text/Caret.hpp"

namespace GYO::Engine::Ui::Detail {

namespace {

// U+2026 HORIZONTAL ELLIPSIS, and what stands for it in a font without it (Godot's TextServer does the same).
constexpr std::string_view kEllipsis = "\xE2\x80\xA6";
constexpr std::string_view kFullStops = "...";

struct ChosenEllipsis final {
    std::string_view utf8;
    float width = 0.0F;
};

// The first of U+2026 and "..." the font has every glyph of; none of them: an empty ellipsis. A character the font
// does not have is shaped as glyph 0, which is .notdef in every TrueType and OpenType font.
[[nodiscard]] ChosenEllipsis ChooseEllipsis(UiText& text, const std::string_view fontId, const float sizePx,
                                            const Text::HorizontalAlign align) {
    for (const std::string_view candidate : {kEllipsis, kFullStops}) {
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
// start when there is none.
[[nodiscard]] std::uint32_t LastFit(const Text::TextLayout& layout, const Text::LayoutLine& line,
                                    const std::uint32_t contentEnd, const float room) {
    const std::vector<std::uint32_t>& boundaries = layout.graphemeBoundaries;
    std::uint32_t fit = line.byteBegin;
    for (auto at = std::upper_bound(boundaries.begin(), boundaries.end(), line.byteBegin);
         at != boundaries.end() && *at < contentEnd; ++at) {
        if (Text::CaretAt(layout, Text::Caret{*at}).x - line.x > room) break;
        fit = *at;
    }
    return fit;
}

} // namespace

std::uint32_t SnapToGrapheme(const Text::TextLayout& layout, const std::size_t offset) noexcept {
    const auto& boundaries = layout.graphemeBoundaries;
    const auto after = std::upper_bound(boundaries.begin(), boundaries.end(), static_cast<std::uint32_t>(offset));
    return after == boundaries.begin() ? 0U : *(after - 1);
}

std::optional<std::string> EllipsizeLines(UiText& text, const std::string_view fontId, const float sizePx,
                                          const std::string_view utf8, const Text::HorizontalAlign align,
                                          const float maxWidth) {
    const Text::TextLayout* layout = text.Layout(fontId, sizePx, utf8, align);
    if (layout == nullptr || layout->width <= maxWidth) return std::nullopt;
    // The layouts UiText gives stay valid until its EndFrame, so the ones laid out below leave this one as it is.
    const Text::TextLayout& whole = *layout;
    const ChosenEllipsis ellipsis = ChooseEllipsis(text, fontId, sizePx, align);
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
            const Text::TextLayout* cut = text.Layout(fontId, sizePx, piece, align);
            if (cut == nullptr || cut->width <= maxWidth || fit == line.byteBegin) break;
            fit = std::max(line.byteBegin, SnapToGrapheme(whole, fit - 1));
        }
        result.append(piece);
        result.append(utf8.substr(contentEnd, line.byteEnd - contentEnd));
    }
    return result;
}

} // namespace GYO::Engine::Ui::Detail
