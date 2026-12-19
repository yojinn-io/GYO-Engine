// Text in a gyo.ui document laid out with the text Module (docs/architecture/target/v2/ui.zh-Hant.md, section 4.4):
// glyphs placed in their bounds by the document's alignment, at point_size times the canvas fit, on whole pixels, in
// the atlas; a text field's caret from a press, its composition's underline and caret, and the edit area for the
// input method. A real font (BIZ UDPGothic subset). Tags "[ui-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"

namespace Ui = GYO::Engine::Ui;
using GYO::Test::UiSupport::All;
using GYO::Test::UiSupport::TextWithFont;
using GYO::Test::UiSupport::UiWorld;

namespace {

// A 100 x 50 design canvas: a centred text in a 100 x 20 box at the top (a quarter unit in, so its centred origin
// falls between pixels at the fit of 2), a text field (80 x 20 at y 25) and a
// button.
constexpr std::string_view kDocument = R"json({
  "schema": "gyo.ui", "version": 2,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "white": "#FFFFFFFF", "gray": "#808080FF", "n": "#202020FF", "f": "#404040FF", "p": "#606060FF"},
  "actions": [{"id": "submit", "payload": "string"}, {"id": "go", "payload": "none"}],
  "bindings": [{"id": "name", "type": "string", "preview": ""}],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": ["field", "go"],
    "children": [
      {"type": "text", "id": "title", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0.25, 0.25], "size_delta": [100, 20]},
       "text": {"literal": "がっこう"}, "point_size": 10, "text_color": {"color": "white"}, "horizontal_align": "center", "vertical_align": "center"},
      {"type": "text_field", "id": "field", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [10, 25], "size_delta": [80, 20]},
       "binding": "name", "max_length": 16, "placeholder": "name", "placeholder_color": "gray", "point_size": 10,
       "text_color": {"color": "white"}, "vertical_align": "center", "action": "submit", "background": {"normal": "n", "focused": "f", "pressed": "p"}},
      {"type": "button", "id": "go", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 46], "size_delta": [10, 4]},
       "text": {"literal": "Go"}, "text_color": {"color": "white"}, "action": "go", "background": {"normal": "n"}}
    ]
  }]
})json";

// Twice the design size: the fit scale is 2.
constexpr Ui::UiViewport kViewport{200.0F, 100.0F};

Ui::UiBindingTable Bindings(std::string name = "がっこう") { return {{"name", std::move(name)}}; }

bool Whole(const float v) { return v == std::floor(v); }

// The glyphs that lie inside a box (their rectangles' centres).
std::vector<Ui::UiGlyphDraw> GlyphsIn(const Ui::UiDrawList& list, const GYO::Engine::Math::Rect box) {
    std::vector<Ui::UiGlyphDraw> out;
    for (const Ui::UiGlyphDraw& g : All<Ui::UiGlyphDraw>(list)) {
        const float cx = g.rect.x + g.rect.width * 0.5F;
        const float cy = g.rect.y + g.rect.height * 0.5F;
        if (cx >= box.x && cx < box.x + box.width && cy >= box.y && cy < box.y + box.height) out.push_back(g);
    }
    return out;
}

} // namespace

TEST_CASE("ui_layout: a text's glyphs are laid out at point_size times the fit, centred in its box, on whole pixels") {
    UiWorld ui(kDocument, "main", kViewport, TextWithFont());
    auto frame = ui.Compose(Bindings());
    REQUIRE(frame);
    const std::vector<Ui::UiGlyphDraw> title = GlyphsIn(frame.value().drawList, {0.0F, 0.0F, 200.0F, 40.0F});
    REQUIRE(title.size() == 4);
    float left = title.front().rect.x;
    float right = 0.0F;
    float top = title.front().rect.y;
    float bottom = 0.0F;
    for (const Ui::UiGlyphDraw& g : title) {
        CHECK_MESSAGE((Whole(g.rect.x) && Whole(g.rect.y)), "[ui-glyph-whole-pixels]");
        left = std::min(left, g.rect.x);
        right = std::max(right, g.rect.x + g.rect.width);
        top = std::min(top, g.rect.y);
        bottom = std::max(bottom, g.rect.y + g.rect.height);
    }
    // Centred in the 200 x 40 box (the 100 x 20 design box times 2), within the glyphs' side bearings.
    CHECK_MESSAGE(std::abs((left + right) * 0.5F - 100.0F) <= 3.0F, "[ui-text-centred] x " << left << ".." << right);
    CHECK_MESSAGE(std::abs((top + bottom) * 0.5F - 20.0F) <= 4.0F, "[ui-text-centred] y " << top << ".." << bottom);
    // 20 px per em: four full-width kana are about 80 px wide (not 40, the unscaled size).
    CHECK_MESSAGE((right - left > 60.0F && right - left <= 84.0F), "[ui-text-scaled] width " << right - left);
    // Each glyph is in the atlas where its draw says, with ink there.
    const GYO::Engine::Text::GlyphAtlas& atlas = ui.Text().Atlas();
    REQUIRE(atlas.PageCount() >= 1);
    for (const Ui::UiGlyphDraw& g : title) {
        const auto page = atlas.Page(g.page);
        unsigned ink = 0;
        for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(g.rect.height); ++y) {
            for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(g.rect.width); ++x) {
                ink += page.pixels[(g.atlasY + y) * page.rowPitch + g.atlasX + x];
            }
        }
        CHECK_MESSAGE(ink > 0, "[ui-glyph-atlas-rect]");
    }
}

TEST_CASE("ui_layout: a text whose font is not in UiText is left out, and the rest is drawn") {
    UiWorld ui(kDocument, "main", kViewport, Ui::UiText{});
    auto frame = ui.Compose(Bindings());
    REQUIRE(frame);
    CHECK(All<Ui::UiGlyphDraw>(frame.value().drawList).empty());
    // Backdrop, the field's background and the button's.
    CHECK(All<Ui::UiQuadDraw>(frame.value().drawList).size() == 3);
}

// ---- UiText's fallback fonts. GyoTextTestLatin has ASCII and no kana; GyoTextTestKana has kana and no ASCII; the BIZ
// UDPGothic subset has both (の among them). A character no font has is the layout's own font's .notdef (glyph 0).

TEST_CASE("ui_layout: a character the layout's font lacks comes from UiText's fallback fonts, in the order added") {
    // "Aの": A is the Latin font's, の is not.
    constexpr std::string_view kText = "A\xE3\x81\xAE";
    Ui::UiText alone;
    REQUIRE(alone.AddFont("latin", GYO::Test::UiSupport::Font(GYO_UI_TEST_LATIN_FONT)));
    const GYO::Engine::Text::TextLayout* missing = alone.Layout("latin", 16.0F, kText);
    REQUIRE(missing != nullptr);
    REQUIRE(missing->glyphs.size() == 2);
    CHECK_MESSAGE((missing->glyphs[1].glyph == 0 && missing->glyphs[1].font == missing->glyphs[0].font),
                  "[ui-text-fallback] without fallback fonts の is the Latin font's .notdef");

    Ui::UiText text;
    REQUIRE(text.AddFont("latin", GYO::Test::UiSupport::Font(GYO_UI_TEST_LATIN_FONT)));
    REQUIRE(text.AddFallbackFont("kana", GYO::Test::UiSupport::Font(GYO_UI_TEST_KANA_FONT)));
    REQUIRE(text.AddFallbackFont("biz", GYO::Test::UiSupport::Font(GYO_UI_TEST_FONT)));
    CHECK(text.HasFont("kana"));
    const GYO::Engine::Text::TextLayout* kana = text.Layout("kana", 16.0F, "\xE3\x81\xAE");
    REQUIRE(kana != nullptr);
    REQUIRE(kana->glyphs.size() == 1);
    const GYO::Engine::Text::TextLayout* both = text.Layout("latin", 16.0F, kText);
    REQUIRE(both != nullptr);
    REQUIRE(both->glyphs.size() == 2);
    CHECK_MESSAGE(both->glyphs[0].glyph != 0, "[ui-text-fallback] A from the Latin font");
    CHECK_MESSAGE((both->glyphs[1].glyph != 0 && both->glyphs[1].font != both->glyphs[0].font),
                  "[ui-text-fallback] の from a fallback font, not the Latin font's .notdef");
    // Both fallback fonts have の: the first added gives it.
    CHECK_MESSAGE(both->glyphs[1].font == kana->glyphs[0].font, "[ui-text-fallback-order] の from the Kana font");
}

TEST_CASE("ui_layout: a fallback font added after a text was laid out is used when the text is laid out again") {
    constexpr std::string_view kText = "A\xE3\x81\xAE";
    Ui::UiText text;
    REQUIRE(text.AddFont("latin", GYO::Test::UiSupport::Font(GYO_UI_TEST_LATIN_FONT)));
    const GYO::Engine::Text::TextLayout* before = text.Layout("latin", 16.0F, kText);
    REQUIRE(before != nullptr);
    REQUIRE(before->glyphs.size() == 2);
    REQUIRE(before->glyphs[1].glyph == 0);

    // Within the same frame (no EndFrame between).
    REQUIRE(text.AddFallbackFont("kana", GYO::Test::UiSupport::Font(GYO_UI_TEST_KANA_FONT)));
    const GYO::Engine::Text::TextLayout* after = text.Layout("latin", 16.0F, kText);
    REQUIRE(after != nullptr);
    REQUIRE(after->glyphs.size() == 2);
    CHECK_MESSAGE(after->glyphs[1].glyph != 0, "[ui-text-fallback-cache] the cached layout without it is not reused");
    // The layout handed out before stays as it was until the next EndFrame.
    CHECK(before->glyphs[1].glyph == 0);

    // A fallback font added again keeps its place: the order is unchanged and the cached layout is the one reused.
    REQUIRE(text.AddFallbackFont("kana", GYO::Test::UiSupport::Font(GYO_UI_TEST_KANA_FONT)));
    CHECK_MESSAGE(text.Layout("latin", 16.0F, kText) == after,
                  "[ui-text-fallback-cache-kept] the order did not change: the cached layout is the one reused");
    // An id already added keeps its font (other bytes under it are not read); as the layout's own font it is not
    // repeated in the order.
    REQUIRE(text.AddFallbackFont("latin", GYO::Test::UiSupport::Font(GYO_UI_TEST_KANA_FONT)));
    const GYO::Engine::Text::TextLayout* again = text.Layout("latin", 16.0F, kText);
    REQUIRE(again != nullptr);
    REQUIRE(again->glyphs.size() == 2);
    CHECK(again->glyphs[0].glyph != 0);
    CHECK(again->glyphs[1].glyph != 0);
    CHECK(again->glyphs[1].font != again->glyphs[0].font);
}

TEST_CASE("ui_text_field: a press puts the caret between the glyphs it falls between") {
    UiWorld ui(kDocument, "main", kViewport, TextWithFont());
    // Where the third glyph of the field's text starts: press just left of it.
    auto shown = ui.Compose(Bindings());
    REQUIRE(shown);
    std::vector<Ui::UiGlyphDraw> glyphs = GlyphsIn(shown.value().drawList, {20.0F, 50.0F, 160.0F, 40.0F});
    REQUIRE(glyphs.size() == 4);
    std::sort(glyphs.begin(), glyphs.end(), [](const auto& a, const auto& b) { return a.rect.x < b.rect.x; });
    const float between = (glyphs[1].rect.x + glyphs[1].rect.width + glyphs[2].rect.x) * 0.5F;
    ui.Press(between, 70.0F);
    REQUIRE(ui.Update({}, Bindings()));
    CHECK(ui.Editing() == "field");
    Ui::UiInput type;
    type.text.push_back({Ui::UiTextInputKind::Insert, "X", -1});
    type.activatePressed = true;
    auto submitted = ui.Update(type, Bindings());
    REQUIRE(submitted);
    REQUIRE(submitted.value().size() == 1);
    CHECK_MESSAGE(std::get<std::string>(submitted.value()[0].payload) == "がっXこう", "[ui-press-caret]");
}

TEST_CASE("ui_text_field: a composition is drawn underlined with the caret in it, and the edit area follows the caret") {
    UiWorld ui(kDocument, "main", kViewport, TextWithFont());
    const Ui::UiBindingTable empty = Bindings("");
    Ui::UiInput activate;
    activate.activatePressed = true;
    REQUIRE(ui.Update(activate, empty));
    REQUIRE(ui.Editing() == "field");

    auto before = ui.Frame();
    REQUIRE(before);
    REQUIRE(before.value().editArea);
    CHECK_MESSAGE(before.value().editArea->field.x == 20.0F, "[ui-edit-area]");
    CHECK(before.value().editArea->field.width == 160.0F);
    const float emptyCaret = before.value().editArea->caretX;

    Ui::UiInput compose;
    compose.text.push_back({Ui::UiTextInputKind::Composition, "がっこう", 6});
    REQUIRE(ui.Update(compose, empty));
    auto frame = ui.Frame();
    REQUIRE(frame);
    const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsIn(frame.value().drawList, {20.0F, 50.0F, 160.0F, 40.0F});
    REQUIRE(glyphs.size() == 4);
    float glyphLeft = glyphs.front().rect.x;
    float glyphRight = 0.0F;
    for (const auto& g : glyphs) {
        glyphLeft = std::min(glyphLeft, g.rect.x);
        glyphRight = std::max(glyphRight, g.rect.x + g.rect.width);
    }
    // The underline: a thin quad (1 px at 20 px per em) under the four glyphs; the caret: a quad after the second.
    const std::vector<Ui::UiQuadDraw> quads = All<Ui::UiQuadDraw>(frame.value().drawList);
    bool underline = false;
    for (const auto& q : quads) {
        if (q.rect.height == 1.0F && q.rect.x <= glyphLeft + 2.0F && q.rect.x + q.rect.width >= glyphRight - 2.0F) underline = true;
    }
    CHECK_MESSAGE(underline, "[ui-composition-underline]");
    REQUIRE(frame.value().editArea);
    const float caret = frame.value().editArea->caretX;
    // Cursor at byte 6: after "がっ", about half way through the text.
    CHECK_MESSAGE((caret > emptyCaret + 20.0F && caret < emptyCaret + 60.0F), "[ui-composition-caret] " << caret);
    // The commit ends the composition and replaces it; the activate submits the committed text (UI-5).
    Ui::UiInput commit;
    commit.text.push_back({Ui::UiTextInputKind::Insert, "学校", -1});
    commit.activatePressed = true;
    auto submitted = ui.Update(commit, empty);
    REQUIRE(submitted);
    REQUIRE(submitted.value().size() == 1);
    CHECK(std::get<std::string>(submitted.value()[0].payload) == "学校");
}

namespace {

// text_overflow (version 3): texts and a button in 40 x 8 boxes (80 x 16 pixels at the fit of 2), 12 pixels per em,
// one of them in a container half as wide. The alphabet is wider than a box; "AB" is not.
constexpr std::string_view kOverflowDocument = R"json({
  "schema": "gyo.ui", "version": 3,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "white": "#FFFFFFFF", "n": "#202020FF"},
  "actions": [{"id": "go", "payload": "none"}],
  "bindings": [],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "cut", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [40, 8]},
       "text": {"literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, "point_size": 6, "text_overflow": "ellipsis"},
      {"type": "text", "id": "kept", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 10], "size_delta": [40, 8]},
       "text": {"literal": "AB"}, "point_size": 6, "text_overflow": "ellipsis"},
      {"type": "text", "id": "clipped", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 20], "size_delta": [40, 8]},
       "text": {"literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, "point_size": 6},
      {"type": "button", "id": "go", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 30], "size_delta": [40, 8]},
       "text": {"literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, "point_size": 6, "horizontal_align": "left", "text_overflow": "ellipsis",
       "action": "go", "background": {"normal": "n"}},
      {"type": "text", "id": "right", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [50, 0], "size_delta": [40, 8]},
       "text": {"literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, "point_size": 6, "horizontal_align": "right", "text_overflow": "ellipsis"},
      {"type": "text", "id": "lines", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [50, 10], "size_delta": [40, 30]},
       "text": {"literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ\nAB"}, "point_size": 6, "text_overflow": "ellipsis"},
      {"type": "text", "id": "dot", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [50, 42], "size_delta": [40, 8]},
       "text": {"literal": "."}, "point_size": 6},
      {"type": "container", "id": "narrow", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 40], "size_delta": [20, 8]},
       "children": [
        {"type": "text", "id": "wide", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [40, 8]},
         "text": {"literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, "point_size": 6, "text_overflow": "ellipsis"}
       ]}
    ]
  }]
})json";

// The pixels of a 40 x 8 box at design (x, y).
GYO::Engine::Math::Rect Box(const float x, const float y) { return {x * 2.0F, y * 2.0F, 80.0F, 16.0F}; }

float RightEdge(const std::vector<Ui::UiGlyphDraw>& glyphs) {
    float right = 0.0F;
    for (const Ui::UiGlyphDraw& g : glyphs) right = std::max(right, g.rect.x + g.rect.width);
    return right;
}

bool SameGlyph(const Ui::UiGlyphDraw& a, const Ui::UiGlyphDraw& b) {
    return a.page == b.page && a.atlasX == b.atlasX && a.atlasY == b.atlasY;
}

std::vector<Ui::UiGlyphDraw> LeftToRight(std::vector<Ui::UiGlyphDraw> glyphs) {
    std::sort(glyphs.begin(), glyphs.end(), [](const auto& a, const auto& b) { return a.rect.x < b.rect.x; });
    return glyphs;
}

// True when the glyphs, left to right, end with three of fullStop (the test font has no U+2026, so the ellipsis is
// three full stops).
bool EndsWithFullStops(const std::vector<Ui::UiGlyphDraw>& glyphs, const Ui::UiGlyphDraw& fullStop) {
    const std::vector<Ui::UiGlyphDraw> sorted = LeftToRight(glyphs);
    const std::size_t n = sorted.size();
    return n >= 3 && SameGlyph(sorted[n - 1], fullStop) && SameGlyph(sorted[n - 2], fullStop) &&
           SameGlyph(sorted[n - 3], fullStop);
}

// The glyphs clipped to this box: those of the element whose box it is, those past it included.
std::vector<Ui::UiGlyphDraw> GlyphsClippedTo(const Ui::UiDrawList& list, const GYO::Engine::Math::Rect box) {
    std::vector<Ui::UiGlyphDraw> out;
    for (const Ui::UiGlyphDraw& g : All<Ui::UiGlyphDraw>(list)) {
        if (g.clip.x == box.x && g.clip.y == box.y && g.clip.width == box.width && g.clip.height == box.height) {
            out.push_back(g);
        }
    }
    return out;
}

} // namespace

TEST_CASE("ui_layout: text_overflow ellipsis cuts a line wider than its box to fit, ending it with an ellipsis") {
    UiWorld ui(kOverflowDocument, "main", kViewport, TextWithFont());
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;
    const std::vector<Ui::UiGlyphDraw> dot = GlyphsClippedTo(list, Box(50, 42));
    REQUIRE(dot.size() == 1);

    // Cut before the box's right edge (a pixel of rounding), and no more than needed: what is left of the box is
    // narrower than an em, so another letter would not have fitted with the ellipsis.
    for (const auto& [id, box] : {std::pair{"cut", Box(0, 0)}, std::pair{"go", Box(0, 30)}}) {
        INFO(id);
        const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsClippedTo(list, box);
        REQUIRE(glyphs.size() > 3);
        CHECK(glyphs.size() < 26 + 3);
        const float right = RightEdge(glyphs);
        CHECK_MESSAGE(right <= box.x + box.width + 1.0F, "[ui-overflow-fits] " << right);
        CHECK_MESSAGE(box.x + box.width - right < 12.0F, "[ui-overflow-fits-most] " << right);
        CHECK_MESSAGE(EndsWithFullStops(glyphs, dot[0]), "[ui-overflow-ellipsis]");
    }

    // Cut to the element's own width, not to the narrower clip of its container (which still hides what is past it).
    const std::vector<Ui::UiGlyphDraw> wide = GlyphsClippedTo(list, {0.0F, 80.0F, 40.0F, 16.0F});
    CHECK_MESSAGE(RightEdge(wide) > 68.0F, "[ui-overflow-own-width] " << RightEdge(wide));
    CHECK(RightEdge(wide) <= 81.0F);

    // A line that fits is kept as it is.
    const std::vector<Ui::UiGlyphDraw> kept = GlyphsClippedTo(list, Box(0, 10));
    CHECK_MESSAGE(kept.size() == 2, "[ui-overflow-kept] " << kept.size());

    // Clip (not written) lays the whole line out; its glyphs go past the box, where the clip cuts them.
    const std::vector<Ui::UiGlyphDraw> clipped = GlyphsClippedTo(list, Box(0, 20));
    CHECK_MESSAGE(clipped.size() == 26, "[ui-overflow-clip] " << clipped.size());
    CHECK_MESSAGE(RightEdge(clipped) > Box(0, 20).x + Box(0, 20).width + 1.0F, "[ui-overflow-clip]");
}

TEST_CASE("ui_layout: text_overflow ellipsis keeps the alignment and cuts each line on its own") {
    UiWorld ui(kOverflowDocument, "main", kViewport, TextWithFont());
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;
    const std::vector<Ui::UiGlyphDraw> dot = GlyphsClippedTo(list, Box(50, 42));
    REQUIRE(dot.size() == 1);

    // Aligned right: the ellipsis ends at the box's right edge.
    const GYO::Engine::Math::Rect box = Box(50, 0);
    const std::vector<Ui::UiGlyphDraw> right = GlyphsClippedTo(list, box);
    REQUIRE(right.size() > 3);
    CHECK_MESSAGE(RightEdge(right) <= box.x + box.width + 1.0F, "[ui-overflow-fits] " << RightEdge(right));
    CHECK_MESSAGE(RightEdge(right) >= box.x + box.width - 4.0F, "[ui-overflow-aligned] " << RightEdge(right));
    CHECK(EndsWithFullStops(right, dot[0]));

    // Two lines: the first is cut, the second ("AB") kept, still on a line of its own.
    std::vector<Ui::UiGlyphDraw> lines = GlyphsClippedTo(list, {100.0F, 20.0F, 80.0F, 60.0F});
    REQUIRE(lines.size() > 5);
    std::sort(lines.begin(), lines.end(), [](const auto& a, const auto& b) { return a.rect.y + a.rect.height < b.rect.y + b.rect.height; });
    const std::vector<Ui::UiGlyphDraw> second(lines.end() - 2, lines.end());
    const std::vector<Ui::UiGlyphDraw> first(lines.begin(), lines.end() - 2);
    CHECK_MESSAGE(second.front().rect.y > first.front().rect.y + 8.0F, "[ui-overflow-lines] the second line is below");
    CHECK_MESSAGE(RightEdge(first) <= 180.0F + 1.0F, "[ui-overflow-lines] " << RightEdge(first));
    CHECK_MESSAGE(EndsWithFullStops(first, dot[0]), "[ui-overflow-lines]");
    const std::vector<Ui::UiGlyphDraw> ab = GlyphsClippedTo(list, Box(0, 10));
    REQUIRE(ab.size() == 2);
    CHECK_MESSAGE((SameGlyph(second[0], ab[0]) || SameGlyph(second[0], ab[1])), "[ui-overflow-lines] the second line is AB");
}

TEST_CASE("ui_layout: text_overflow ellipsis is U+2026 when the font has it, not three full stops") {
    // GyoTextTestEllipsis: ASCII 512 units wide (6 pixels here), U+2026 1024 (12 pixels). The reference text "dot"
    // shows U+2026 instead of a full stop.
    const std::string document = GYO::Test::UiSupport::Replace(
        std::string(kOverflowDocument), R"("text": {"literal": "."})", "\"text\": {\"literal\": \"\xE2\x80\xA6\"}");
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_ELLIPSIS_FONT)));
    UiWorld ui(document, "main", kViewport, std::move(text));
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;
    const std::vector<Ui::UiGlyphDraw> ellipsis = GlyphsClippedTo(list, Box(50, 42));
    REQUIRE(ellipsis.size() == 1);

    // 80 pixels: 11 letters (66) and the ellipsis (12) fit, 12 letters do not.
    const std::vector<Ui::UiGlyphDraw> glyphs = LeftToRight(GlyphsClippedTo(list, Box(0, 0)));
    CHECK_MESSAGE(glyphs.size() == 12, "[ui-overflow-u2026] " << glyphs.size());
    REQUIRE_FALSE(glyphs.empty());
    CHECK_MESSAGE(SameGlyph(glyphs.back(), ellipsis[0]), "[ui-overflow-u2026] the line ends with U+2026");
    CHECK(RightEdge(glyphs) <= Box(0, 0).x + Box(0, 0).width + 1.0F);
}

TEST_CASE("ui_layout: text_overflow ellipsis is the appearance's (UiAppearance::text)") {
    // The font has U+2026, but the appearance's ellipsis is three full stops: the line ends with them (the reference
    // text "dot" is a full stop).
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_ELLIPSIS_FONT)));
    UiWorld ui(kOverflowDocument, "main", kViewport, std::move(text));
    ui.World().ResourceMut<Ui::UiAppearance>()->text.ellipsis = "...";
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;
    const std::vector<Ui::UiGlyphDraw> dot = GlyphsClippedTo(list, Box(50, 42));
    REQUIRE(dot.size() == 1);
    const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsClippedTo(list, Box(0, 0));
    CHECK_MESSAGE(EndsWithFullStops(glyphs, dot[0]), "[ui-appearance-ellipsis]");
    CHECK(RightEdge(glyphs) <= Box(0, 0).x + Box(0, 0).width + 1.0F);
}

TEST_CASE("ui_layout: text_overflow ellipsis in a font without U+2026 or a full stop only cuts") {
    // GyoTextTestKana: kana only, each 1024 units wide (12 pixels here); 6 fit in 80 pixels, the 7th does not.
    const std::string document = GYO::Test::UiSupport::Replace(
        std::string(kOverflowDocument), R"("literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, "point_size": 6, "text_overflow")",
        R"("literal": "あいうえおかきくけこさしすせそ"}, "point_size": 6, "text_overflow")");
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_KANA_FONT)));
    UiWorld ui(document, "main", kViewport, std::move(text));
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsClippedTo(frame.value().drawList, Box(0, 0));
    CHECK_MESSAGE(glyphs.size() == 6, "[ui-overflow-no-ellipsis] " << glyphs.size());
    CHECK(RightEdge(glyphs) <= Box(0, 0).x + Box(0, 0).width + 1.0F);
}

TEST_CASE("ui_layout: text_overflow ellipsis lays the cut line out again and cuts more when it shapes wider") {
    // GyoTextTestLatin at 32 pixels per em: every letter and full stop 16 pixels wide, A then V kerned 4 pixels closer.
    // In "AVAVAVAV" the V after the second A starts at 40, so "AVA" plus the ellipsis (48) looks like 88; laid out
    // on its own, "AVA..." is 92 (the A that ends it keeps its full advance), wider than the 89-pixel box: "AV..." is
    // drawn instead.
    constexpr std::string_view kKerned = R"json({
      "schema": "gyo.ui", "version": 3,
      "design_canvas": {"size": [200, 50], "scale_mode": "fit"},
      "fonts": {"ui": "test.font"}, "default_font": "ui",
      "colors": {"bg": "#00000000"},
      "actions": [], "bindings": [],
      "canvases": [{"id": "main", "backdrop_color": "bg", "focus_order": [], "children": [
        {"type": "text", "id": "kerned", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [89, 40]},
         "text": {"literal": "AVAVAVAV"}, "point_size": 32, "text_overflow": "ellipsis"}
      ]}]
    })json";
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_LATIN_FONT)));
    UiWorld ui(kKerned, "main", {200.0F, 50.0F}, std::move(text));
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsClippedTo(frame.value().drawList, {0.0F, 0.0F, 89.0F, 40.0F});
    CHECK_MESSAGE(glyphs.size() == 5, "[ui-overflow-shaped-again] " << glyphs.size());
    CHECK_MESSAGE(RightEdge(glyphs) <= 89.0F + 1.0F, "[ui-overflow-shaped-again] " << RightEdge(glyphs));
    const std::vector<Ui::UiGlyphDraw> sorted = LeftToRight(glyphs);
    REQUIRE(sorted.size() == 5);
    CHECK(EndsWithFullStops(sorted, sorted[4]));
    CHECK_FALSE(SameGlyph(sorted[1], sorted[4]));
}

TEST_CASE("ui_layout: a horizontal slider's value is shown whole and its label is ellipsized beside it") {
    // The slider's text line is 184 pixels wide; its label, the alphabet three times, is wider than that.
    constexpr std::string_view kSlider = R"json({
      "schema": "gyo.ui", "version": 3,
      "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
      "fonts": {"ui": "test.font"}, "default_font": "ui",
      "colors": {"bg": "#00000000", "n": "#202020FF"},
      "actions": [{"id": "set", "payload": "number"}],
      "bindings": [{"id": "level", "type": "number", "preview": 1.0}],
      "canvases": [{"id": "main", "backdrop_color": "bg", "focus_order": [], "children": [
        {"type": "horizontal_slider", "id": "level", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [100, 20]},
         "text": {"literal": "LABEL"}, "point_size": 6, "text_overflow": "ellipsis",
         "action": "set", "background": {"normal": "n"}, "binding": "level",
         "minimum": 0, "maximum": 100, "step": 1, "value_format": {"decimals": 2, "show_plus": false},
         "track_color": "n", "fill_color": "n", "thumb_color": "n"},
        {"type": "text", "id": "dot", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 30], "size_delta": [40, 8]},
         "text": {"literal": "."}, "point_size": 6}
      ]}]
    })json";
    const Ui::UiBindingTable bindings{{"level", 42.0}};
    const GYO::Engine::Math::Rect slider{0.0F, 0.0F, 200.0F, 40.0F};
    // One World for both labels: the glyphs are compared by their place in the same atlas.
    UiWorld ui(GYO::Test::UiSupport::Replace(std::string(kSlider), "LABEL", ""), "main", kViewport, TextWithFont());
    const auto glyphsWith = [&](const std::string_view label) {
        ui.Show(GYO::Test::UiSupport::Replace(std::string(kSlider), "LABEL", label));
        auto frame = ui.Compose(bindings);
        REQUIRE(frame);
        return std::pair{LeftToRight(GlyphsClippedTo(frame.value().drawList, slider)),
                         GlyphsClippedTo(frame.value().drawList, Box(0, 30))};
    };
    const auto [value, dot] = glyphsWith("");
    REQUIRE(value.size() == 5); // "42.00"
    REQUIRE(dot.size() == 1);
    const auto [both, unused] = glyphsWith("ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ");
    REQUIRE(both.size() > value.size() + 3);

    // The value, last on the line, is drawn whole where it is drawn alone.
    const std::vector<Ui::UiGlyphDraw> shownValue(both.end() - static_cast<std::ptrdiff_t>(value.size()), both.end());
    for (std::size_t i = 0; i < value.size(); ++i) {
        CHECK_MESSAGE(SameGlyph(shownValue[i], value[i]), "[ui-overflow-slider-value] " << i);
        CHECK_MESSAGE(shownValue[i].rect.x == value[i].rect.x, "[ui-overflow-slider-value] " << i);
    }
    // The label is cut before the value starts and ends with the ellipsis.
    const std::vector<Ui::UiGlyphDraw> label(both.begin(), both.end() - static_cast<std::ptrdiff_t>(value.size()));
    CHECK(label.size() < 78);
    CHECK_MESSAGE(RightEdge(label) <= value.front().rect.x + 1.0F, "[ui-overflow-slider-label] " << RightEdge(label));
    CHECK_MESSAGE(EndsWithFullStops(label, dot[0]), "[ui-overflow-slider-label]");
}
