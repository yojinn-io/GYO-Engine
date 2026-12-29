#pragma once

// The text a UI lays out and draws (docs/architecture/target/v2/ui.zh-Hant.md, section 4.4): one text Module
// TextContext, one glyph atlas and the fonts added by their asset id, with a cache of laid-out texts. world_ui keeps
// one as a Resource of the World the UI lives in (as Bevy keeps its font system and FontAtlasSet in the main world);
// ui_render reads the atlas through Extract. One user at a time (the text Module's TX-7).

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "engine/text/FontData.hpp"
#include "engine/text/GlyphAtlas.hpp"
#include "engine/text/TextContext.hpp"
#include "engine/text/TextFailure.hpp"
#include "engine/text/TextLayout.hpp"

namespace GYO::Engine::Ui {

class UiText final {
public:
    // Not in the World summary: fonts, an atlas and a cache, not simulation state.
    static constexpr bool kInSummary = false;

    // Glyphs are drawn at their own size: a page per 1024 x 1024 pixels by default.
    explicit UiText(Text::AtlasOptions atlas = {});

    // Adds face faceIndex of a font under id (a gyo.ui document's font asset id). An id already added keeps its font.
    [[nodiscard]] Text::TextResult<void> AddFont(std::string id, const Text::FontData& data, std::uint32_t faceIndex = 0);
    // Adds a font as AddFont does (an id already added keeps its font) and puts it at the end of the fallback order,
    // once: every Layout's characters its own font has no glyph for are taken from the first of these that has one
    // (Text::TextStyle::fonts; a character none has is the layout's own font's .notdef). The font itself is not
    // repeated when it is also the layout's own. UiText adds none itself: world_default_fonts adds the engine's when the
    // World carries it, and which ones, if any, is the author's.
    [[nodiscard]] Text::TextResult<void> AddFallbackFont(std::string id, const Text::FontData& data,
                                                         std::uint32_t faceIndex = 0);
    [[nodiscard]] bool HasFont(std::string_view id) const;
    // Grows each time a font is added or joins the fallback order: a picture made at the same revision of the same
    // UiText (Id) found the same fonts.
    [[nodiscard]] std::uint64_t FontRevision() const noexcept { return fonts_.size() + fallbackRevision_; }

    // The layout of utf8 in the font id at sizePx pixels per em. Without maxWidth its lines break only at mandatory
    // breaks and each is aligned within the widest; with it they also break to fit maxWidth pixels and each is aligned
    // within maxWidth (Text::LayoutOptions). Null when the font has not been added (the text is not drawn yet). The
    // pointer stays valid until the next EndFrame.
    [[nodiscard]] const Text::TextLayout* Layout(std::string_view fontId, float sizePx, std::string_view utf8,
                                                 Text::HorizontalAlign align = Text::HorizontalAlign::Left,
                                                 std::optional<float> maxWidth = std::nullopt);

    // Draws the layout's glyphs that are not in the atlas yet (TextContext::Rasterize).
    [[nodiscard]] Text::RasterResult Rasterize(const Text::TextLayout& layout);

    [[nodiscard]] const Text::GlyphAtlas& Atlas() const noexcept { return atlas_; }

    // Forgets the layouts asked for longest ago once more than a fixed number are held; never one asked for since the
    // previous EndFrame. The rest stay: a UI drawn again from its last picture asks for none of its texts, and wants
    // them back once one of them changes.
    void EndFrame();

    // Which UiText this is: unique per process, kept by a move. A renderer that caches the atlas's pages keys them by
    // it, so a UiText replaced (a source World replaced, O-8) is uploaded anew, not read as the old one's revisions.
    [[nodiscard]] std::uint64_t Id() const noexcept { return id_; }

private:
    struct Key {
        std::string font;
        std::uint32_t sizeBits = 0;
        Text::HorizontalAlign align = Text::HorizontalAlign::Left;
        std::optional<std::uint32_t> maxWidthBits;
        std::string text;
        // The fallback order's revision the layout was made with: a layout made before the order changed is not
        // taken for one after it (and its pointer stays valid until the next EndFrame).
        std::uint64_t fallbackRevision = 0;

        friend bool operator<(const Key& a, const Key& b) {
            return std::tie(a.font, a.sizeBits, a.align, a.maxWidthBits, a.text, a.fallbackRevision) <
                   std::tie(b.font, b.sizeBits, b.align, b.maxWidthBits, b.text, b.fallbackRevision);
        }
    };
    struct Entry {
        Text::TextLayout layout;
        // The frame (frame_) that last asked for it.
        std::uint64_t used = 0;
    };

    std::uint64_t id_ = 0;
    Text::TextContext context_;
    Text::GlyphAtlas atlas_;
    std::map<std::string, Text::FontId, std::less<>> fonts_;
    std::vector<Text::FontId> fallbacks_;
    // One more each time fallbacks_ changes; never less.
    std::uint64_t fallbackRevision_ = 0;
    std::map<Key, Entry> layouts_;
    // The EndFrame calls so far.
    std::uint64_t frame_ = 0;
};

} // namespace GYO::Engine::Ui
