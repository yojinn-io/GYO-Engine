// Text in a gyo.ui document laid out with the text Module (docs/architecture/target/v2/ui.zh-Hant.md, section 4.4):
// glyphs placed in their bounds by the document's alignment, at point_size times the canvas fit, on whole pixels, in
// the atlas; a text field's caret from a press, its composition's underline and caret, and the edit area for the
// input method. A real font (BIZ UDPGothic subset). Tags "[ui-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "UiTestSupport.hpp"

namespace Ui = GYO::Engine::Ui;
using GYO::Test::UiSupport::All;
using GYO::Test::UiSupport::Runtime;
using GYO::Test::UiSupport::TextWithFont;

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

Ui::UiInput PressAt(const float x, const float y) {
    Ui::UiInput input;
    input.pointerAvailable = true;
    input.pointerPixels = {x, y};
    input.pointerPrimaryPressed = true;
    input.pointerPrimaryHeld = true;
    return input;
}

} // namespace

TEST_CASE("ui_layout: a text's glyphs are laid out at point_size times the fit, centred in its box, on whole pixels") {
    Ui::UiRuntime runtime = Runtime(kDocument, "main");
    Ui::UiText text = TextWithFont();
    auto frame = runtime.Compose(Bindings(), kViewport, text);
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
    const GYO::Engine::Text::GlyphAtlas& atlas = text.Atlas();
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
    Ui::UiRuntime runtime = Runtime(kDocument, "main");
    Ui::UiText empty;
    auto frame = runtime.Compose(Bindings(), kViewport, empty);
    REQUIRE(frame);
    CHECK(All<Ui::UiGlyphDraw>(frame.value().drawList).empty());
    // Backdrop, the field's background and the button's.
    CHECK(All<Ui::UiQuadDraw>(frame.value().drawList).size() == 3);
}

TEST_CASE("ui_text_field: a press puts the caret between the glyphs it falls between") {
    Ui::UiRuntime runtime = Runtime(kDocument, "main");
    Ui::UiText text = TextWithFont();
    // Where the third glyph of the field's text starts: press just left of it.
    auto shown = runtime.Compose(Bindings(), kViewport, text);
    REQUIRE(shown);
    std::vector<Ui::UiGlyphDraw> glyphs = GlyphsIn(shown.value().drawList, {20.0F, 50.0F, 160.0F, 40.0F});
    REQUIRE(glyphs.size() == 4);
    std::sort(glyphs.begin(), glyphs.end(), [](const auto& a, const auto& b) { return a.rect.x < b.rect.x; });
    const float between = (glyphs[1].rect.x + glyphs[1].rect.width + glyphs[2].rect.x) * 0.5F;
    REQUIRE(runtime.Update(PressAt(between, 70.0F), Bindings(), kViewport, text));
    CHECK(runtime.InteractionState().editingElement == "field");
    Ui::UiInput type;
    type.text.push_back({Ui::UiTextInputKind::Insert, "X", -1});
    type.activatePressed = true;
    auto submitted = runtime.Update(type, Bindings(), kViewport, text);
    REQUIRE(submitted);
    REQUIRE(submitted.value().size() == 1);
    CHECK_MESSAGE(std::get<std::string>(submitted.value()[0].payload) == "がっXこう", "[ui-press-caret]");
}

TEST_CASE("ui_text_field: a composition is drawn underlined with the caret in it, and the edit area follows the caret") {
    Ui::UiRuntime runtime = Runtime(kDocument, "main");
    Ui::UiText text = TextWithFont();
    const Ui::UiBindingTable empty = Bindings("");
    Ui::UiInput activate;
    activate.activatePressed = true;
    REQUIRE(runtime.Update(activate, empty, kViewport, text));
    REQUIRE(runtime.InteractionState().editingElement == "field");

    auto before = runtime.Compose(empty, kViewport, text);
    REQUIRE(before);
    REQUIRE(before.value().editArea);
    CHECK_MESSAGE(before.value().editArea->field.x == 20.0F, "[ui-edit-area]");
    CHECK(before.value().editArea->field.width == 160.0F);
    const float emptyCaret = before.value().editArea->caretX;

    Ui::UiInput compose;
    compose.text.push_back({Ui::UiTextInputKind::Composition, "がっこう", 6});
    REQUIRE(runtime.Update(compose, empty, kViewport, text));
    auto frame = runtime.Compose(empty, kViewport, text);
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
    auto submitted = runtime.Update(commit, empty, kViewport, text);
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

// The glyphs left to right; true when the last three are one glyph (the test font has no U+2026, so the ellipsis is
// three full stops).
bool EndsWithFullStops(std::vector<Ui::UiGlyphDraw> glyphs) {
    std::sort(glyphs.begin(), glyphs.end(), [](const auto& a, const auto& b) { return a.rect.x < b.rect.x; });
    const std::size_t n = glyphs.size();
    return n >= 3 && SameGlyph(glyphs[n - 1], glyphs[n - 2]) && SameGlyph(glyphs[n - 2], glyphs[n - 3]);
}

// The glyphs of the element whose box this is (its glyphs are clipped to it), those past it included.
std::vector<Ui::UiGlyphDraw> GlyphsOf(const Ui::UiDrawList& list, const GYO::Engine::Math::Rect box) {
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
    Ui::UiRuntime runtime = Runtime(kOverflowDocument, "main");
    Ui::UiText text = TextWithFont();
    auto frame = runtime.Compose({}, kViewport, text);
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;

    // Cut before the box's right edge (a pixel of rounding), and no more than needed: what is left of the box is
    // narrower than an em, so another letter would not have fitted with the ellipsis.
    for (const auto& [id, box] : {std::pair{"cut", Box(0, 0)}, std::pair{"go", Box(0, 30)}}) {
        INFO(id);
        const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsOf(list, box);
        REQUIRE(glyphs.size() > 3);
        CHECK(glyphs.size() < 26 + 3);
        const float right = RightEdge(glyphs);
        CHECK_MESSAGE(right <= box.x + box.width + 1.0F, "[ui-overflow-fits] " << right);
        CHECK_MESSAGE(box.x + box.width - right < 12.0F, "[ui-overflow-fits-most] " << right);
        CHECK_MESSAGE(EndsWithFullStops(glyphs), "[ui-overflow-ellipsis]");
    }

    // Cut to the element's own width, not to the narrower clip of its container (which still hides what is past it).
    const std::vector<Ui::UiGlyphDraw> wide = GlyphsOf(list, {0.0F, 80.0F, 40.0F, 16.0F});
    CHECK_MESSAGE(RightEdge(wide) > 68.0F, "[ui-overflow-own-width] " << RightEdge(wide));
    CHECK(RightEdge(wide) <= 81.0F);

    // A line that fits is kept as it is.
    const std::vector<Ui::UiGlyphDraw> kept = GlyphsOf(list, Box(0, 10));
    CHECK_MESSAGE(kept.size() == 2, "[ui-overflow-kept] " << kept.size());

    // Clip (not written) lays the whole line out; its glyphs go past the box, where the clip cuts them.
    const std::vector<Ui::UiGlyphDraw> clipped = GlyphsOf(list, Box(0, 20));
    CHECK_MESSAGE(clipped.size() == 26, "[ui-overflow-clip] " << clipped.size());
    CHECK_MESSAGE(RightEdge(clipped) > Box(0, 20).x + Box(0, 20).width + 1.0F, "[ui-overflow-clip]");
}

TEST_CASE("ui_layout: text_overflow ellipsis keeps the alignment and cuts each line on its own") {
    Ui::UiRuntime runtime = Runtime(kOverflowDocument, "main");
    Ui::UiText text = TextWithFont();
    auto frame = runtime.Compose({}, kViewport, text);
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;

    // Aligned right: the ellipsis ends at the box's right edge.
    const GYO::Engine::Math::Rect box = Box(50, 0);
    const std::vector<Ui::UiGlyphDraw> right = GlyphsOf(list, box);
    REQUIRE(right.size() > 3);
    CHECK_MESSAGE(RightEdge(right) <= box.x + box.width + 1.0F, "[ui-overflow-fits] " << RightEdge(right));
    CHECK_MESSAGE(RightEdge(right) >= box.x + box.width - 4.0F, "[ui-overflow-aligned] " << RightEdge(right));
    CHECK(EndsWithFullStops(right));

    // Two lines: the first is cut, the second ("AB") kept, still on a line of its own.
    std::vector<Ui::UiGlyphDraw> lines = GlyphsOf(list, {100.0F, 20.0F, 80.0F, 60.0F});
    REQUIRE(lines.size() > 5);
    std::sort(lines.begin(), lines.end(), [](const auto& a, const auto& b) { return a.rect.y + a.rect.height < b.rect.y + b.rect.height; });
    const std::vector<Ui::UiGlyphDraw> second(lines.end() - 2, lines.end());
    const std::vector<Ui::UiGlyphDraw> first(lines.begin(), lines.end() - 2);
    CHECK_MESSAGE(second.front().rect.y > first.front().rect.y + 8.0F, "[ui-overflow-lines] the second line is below");
    CHECK_MESSAGE(RightEdge(first) <= 180.0F + 1.0F, "[ui-overflow-lines] " << RightEdge(first));
    CHECK_MESSAGE(EndsWithFullStops(first), "[ui-overflow-lines]");
    const std::vector<Ui::UiGlyphDraw> ab = GlyphsOf(list, Box(0, 10));
    REQUIRE(ab.size() == 2);
    CHECK_MESSAGE((SameGlyph(second[0], ab[0]) || SameGlyph(second[0], ab[1])), "[ui-overflow-lines] the second line is AB");
}

TEST_CASE("ui_layout: text_overflow ellipsis in a font without U+2026 or a full stop only cuts") {
    // GyoTextTestKana: kana only, each 1024 units wide (12 pixels here); 6 fit in 80 pixels, the 7th does not.
    const std::string document = GYO::Test::UiSupport::Replace(
        std::string(kOverflowDocument), R"("literal": "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, "point_size": 6, "text_overflow")",
        R"("literal": "あいうえおかきくけこさしすせそ"}, "point_size": 6, "text_overflow")");
    Ui::UiRuntime runtime = Runtime(document, "main");
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_KANA_FONT)));
    auto frame = runtime.Compose({}, kViewport, text);
    REQUIRE(frame);
    const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsOf(frame.value().drawList, Box(0, 0));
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
    Ui::UiRuntime runtime = Runtime(kKerned, "main");
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_LATIN_FONT)));
    auto frame = runtime.Compose({}, {200.0F, 50.0F}, text);
    REQUIRE(frame);
    const std::vector<Ui::UiGlyphDraw> glyphs = GlyphsOf(frame.value().drawList, {0.0F, 0.0F, 89.0F, 40.0F});
    CHECK_MESSAGE(glyphs.size() == 5, "[ui-overflow-shaped-again] " << glyphs.size());
    CHECK_MESSAGE(RightEdge(glyphs) <= 89.0F + 1.0F, "[ui-overflow-shaped-again] " << RightEdge(glyphs));
    CHECK(EndsWithFullStops(glyphs));
}
