// gyo.ui version 4 at run time (docs/architecture/target/v2/ui.zh-Hant.md, sections 4.4 and 4.5): a text's lines
// broken to fit its box (line_break) and, with text_overflow ellipsis, the last line that fits ending with the ellipsis;
// an element shown or left out by a binding (visible); a position read from a binding or a list item field; and a
// size from the element's content (fit_content) held in its limits. Tags "[ui-...]" are the mutants' expectations.
//
// The text is GyoTextTestEllipsis: every ASCII glyph half an em wide, U+2026 an em. At point_size 6 and the fit of 2
// that is 12 pixels per em: a letter is 6 pixels (3 design units); a line is the text Module's line height (LinePixels).
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"

namespace Ui = GYO::Engine::Ui;
using GYO::Engine::Math::Rect;
using GYO::Test::UiSupport::All;
using GYO::Test::UiSupport::UiWorld;

namespace {

constexpr Ui::UiViewport kViewport{200.0F, 100.0F};
constexpr float kScale = 2.0F;

Ui::UiText EllipsisFont() {
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_ELLIPSIS_FONT)));
    return text;
}

// The height of a line at 12 pixels per em, in pixels.
float LinePixels() {
    Ui::UiText text = EllipsisFont();
    const GYO::Engine::Text::TextLayout* layout = text.Layout("test.font", 12.0F, "A");
    REQUIRE(layout != nullptr);
    return layout->height;
}

// The glyphs clipped to box (whole pixels): those of the element whose box it is.
std::vector<Ui::UiGlyphDraw> GlyphsOf(const Ui::UiDrawList& list, const Rect box) {
    std::vector<Ui::UiGlyphDraw> out;
    for (const Ui::UiGlyphDraw& g : All<Ui::UiGlyphDraw>(list)) {
        if (g.clip.x == box.x && g.clip.y == box.y && g.clip.width == box.width && g.clip.height == box.height) {
            out.push_back(g);
        }
    }
    return out;
}

// The glyphs' rows, top to bottom, each left to right (by the glyph's top: one font, one size).
std::vector<std::vector<Ui::UiGlyphDraw>> Rows(std::vector<Ui::UiGlyphDraw> glyphs) {
    std::sort(glyphs.begin(), glyphs.end(), [](const auto& a, const auto& b) {
        return a.rect.y != b.rect.y ? a.rect.y < b.rect.y : a.rect.x < b.rect.x;
    });
    std::vector<std::vector<Ui::UiGlyphDraw>> rows;
    for (const Ui::UiGlyphDraw& g : glyphs) {
        if (rows.empty() || g.rect.y > rows.back().front().rect.y + 4.0F) rows.emplace_back();
        rows.back().push_back(g);
    }
    return rows;
}

float Right(const std::vector<Ui::UiGlyphDraw>& glyphs) {
    float right = 0.0F;
    for (const Ui::UiGlyphDraw& g : glyphs) right = std::max(right, g.rect.x + g.rect.width);
    return right;
}

bool SameGlyph(const Ui::UiGlyphDraw& a, const Ui::UiGlyphDraw& b) {
    return a.page == b.page && a.atlasX == b.atlasX && a.atlasY == b.atlasY;
}

// The pixels of a design rect at the fit of 2.
Rect Pixels(const float x, const float y, const float width, const float height) {
    return {x * kScale, y * kScale, width * kScale, height * kScale};
}

const Ui::UiEvaluatedElement* Find(const Ui::UiLayout& layout, const std::string_view id,
                                   const std::optional<std::size_t> item = std::nullopt) {
    for (const Ui::UiEvaluatedElement& element : layout.elements) {
        if (element.id == id && element.listItemIndex == item) return &element;
    }
    return nullptr;
}

// ---- line_break and text_overflow: texts in 30-unit (60-pixel) wide boxes; "AAAA BBBB" is 54 pixels, so the
// alphabet groups below break into lines of two groups. The reference text "mark" is U+2026 alone.
constexpr std::string_view kWrapDocument = R"json({
  "schema": "gyo.ui", "version": 4,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "n": "#202020FF"},
  "actions": [{"id": "go", "payload": "none"}],
  "bindings": [],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "wrap", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [30, 20]},
       "text": {"literal": "AAAA BBBB CCCC DDDD"}, "point_size": 6, "line_break": "word_boundary"},
      {"type": "text", "id": "unwrapped", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [35, 0], "size_delta": [30, 20]},
       "text": {"literal": "AAAA BBBB CCCC DDDD"}, "point_size": 6, "line_break": "no_wrap"},
      {"type": "text", "id": "hard", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [70, 0], "size_delta": [30, 20]},
       "text": {"literal": "AA\nBB"}, "point_size": 6, "line_break": "word_boundary"},
      {"type": "text", "id": "long", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 21], "size_delta": [30, 6]},
       "text": {"literal": "ABCDEFGHIJKLMNOP"}, "point_size": 6, "line_break": "word_boundary"},
      {"type": "text", "id": "centred", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [35, 21], "size_delta": [30, 12]},
       "text": {"literal": "AAAA BBBB CC"}, "point_size": 6, "horizontal_align": "center", "line_break": "word_boundary"},
      {"type": "button", "id": "go", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [70, 21], "size_delta": [30, 12]},
       "text": {"literal": "AAAA BBBB CCCC"}, "point_size": 6, "horizontal_align": "left", "vertical_align": "top",
       "line_break": "word_boundary", "action": "go", "background": {"normal": "n"}},
      {"type": "text", "id": "mark", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 44], "size_delta": [10, 6]},
       "text": {"literal": "…"}, "point_size": 6}
    ]
  }, {
    "id": "overflow", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "cut", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [30, 15]},
       "text": {"literal": "AAAA BBBB CCCC DDDD EEEE"}, "point_size": 6, "text_overflow": "ellipsis", "line_break": "word_boundary"},
      {"type": "text", "id": "clipped", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [35, 0], "size_delta": [30, 15]},
       "text": {"literal": "AAAA BBBB CCCC DDDD EEEE"}, "point_size": 6, "text_overflow": "clip", "line_break": "word_boundary"},
      {"type": "text", "id": "wide", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [70, 0], "size_delta": [30, 15]},
       "text": {"literal": "ABCDEFGHIJKLMNOP QR"}, "point_size": 6, "text_overflow": "ellipsis", "line_break": "word_boundary"},
      {"type": "text", "id": "fits", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 20], "size_delta": [30, 15]},
       "text": {"literal": "AAAA BBBB CCCC"}, "point_size": 6, "text_overflow": "ellipsis", "line_break": "word_boundary"},
      {"type": "text", "id": "low", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [35, 20], "size_delta": [30, 4]},
       "text": {"literal": "AAAA BBBB CCCC"}, "point_size": 6, "text_overflow": "ellipsis", "line_break": "word_boundary"},
      {"type": "text", "id": "mark", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 44], "size_delta": [10, 6]},
       "text": {"literal": "…"}, "point_size": 6}
    ]
  }]
})json";

} // namespace

TEST_CASE("ui_layout: line_break word_boundary breaks a text's lines to fit its box, at its break opportunities") {
    UiWorld ui(kWrapDocument, "main", kViewport, EllipsisFont());
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;

    // Two lines of two groups, each within the 60 pixels.
    const auto wrap = Rows(GlyphsOf(list, Pixels(0, 0, 30, 20)));
    REQUIRE_MESSAGE(wrap.size() == 2, "[ui-wrap-breaks] " << wrap.size() << " lines");
    for (const auto& row : wrap) CHECK_MESSAGE(Right(row) <= 60.0F + 1.0F, "[ui-wrap-breaks] " << Right(row));
    CHECK(std::abs(wrap[1].front().rect.y - wrap[0].front().rect.y - LinePixels()) <= 1.0F);

    // no_wrap (and not written) is one line, past the box.
    const auto unwrapped = Rows(GlyphsOf(list, Pixels(35, 0, 30, 20)));
    REQUIRE_MESSAGE(unwrapped.size() == 1, "[ui-wrap-breaks] no_wrap is " << unwrapped.size() << " lines");
    CHECK_MESSAGE(Right(unwrapped[0]) > 70.0F + 60.0F + 1.0F, "[ui-wrap-breaks] no_wrap stays one line");

    // A line feed still breaks; a word with no break opportunity runs past the box, not cut.
    CHECK_MESSAGE(Rows(GlyphsOf(list, Pixels(70, 0, 30, 20))).size() == 2, "[ui-wrap-hard-break]");
    const auto longWord = Rows(GlyphsOf(list, Pixels(0, 21, 30, 6)));
    REQUIRE(longWord.size() == 1);
    CHECK_MESSAGE(longWord[0].size() == 16, "[ui-wrap-overflows] " << longWord[0].size());
    CHECK(Right(longWord[0]) > 60.0F + 1.0F);

    // Each line aligned within the box: the short second line is centred on the box's centre (100 pixels).
    const auto centred = Rows(GlyphsOf(list, Pixels(35, 21, 30, 12)));
    REQUIRE(centred.size() == 2);
    const float middle = (centred[1].front().rect.x + Right(centred[1])) * 0.5F;
    CHECK_MESSAGE(std::abs(middle - 100.0F) <= 1.0F, "[ui-wrap-aligned] " << middle);

    // A button's text breaks too.
    CHECK_MESSAGE(Rows(GlyphsOf(list, Pixels(70, 21, 30, 12))).size() == 2, "[ui-wrap-button]");
}

TEST_CASE("ui_layout: word_boundary with ellipsis ends the last line that fits with the ellipsis, the lines below left out") {
    UiWorld ui(kWrapDocument, "overflow", kViewport, EllipsisFont());
    auto frame = ui.Compose({});
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;
    const std::vector<Ui::UiGlyphDraw> mark = GlyphsOf(list, Pixels(0, 44, 10, 6));
    REQUIRE(mark.size() == 1);

    // Three lines in a box two lines high: two drawn, the second cut ("CCCC DDD" and the ellipsis fill the 60 pixels).
    const auto cut = Rows(GlyphsOf(list, Pixels(0, 0, 30, 15)));
    REQUIRE_MESSAGE(cut.size() == 2, "[ui-wrap-ellipsis-rows] " << cut.size());
    CHECK_MESSAGE(SameGlyph(cut[1].back(), mark[0]), "[ui-wrap-ellipsis-last] the last line shown ends with U+2026");
    CHECK_FALSE(SameGlyph(cut[0].back(), mark[0]));
    CHECK_MESSAGE(Right(cut[1]) <= 60.0F + 1.0F, "[ui-wrap-ellipsis-fits] " << Right(cut[1]));
    CHECK_MESSAGE(Right(cut[1]) >= 60.0F - 6.0F, "[ui-wrap-ellipsis-fits-most] " << Right(cut[1]));

    // clip draws every line; the clip hides the third.
    CHECK_MESSAGE(Rows(GlyphsOf(list, Pixels(35, 0, 30, 15))).size() == 3, "[ui-wrap-clip]");

    // A word still wider than the box after breaking is cut as version 3 cuts a line; the line after it is kept.
    const auto wide = Rows(GlyphsOf(list, Pixels(70, 0, 30, 15)));
    REQUIRE(wide.size() == 2);
    CHECK_MESSAGE(SameGlyph(wide[0].back(), mark[0]), "[ui-wrap-ellipsis-wide]");
    CHECK(Right(wide[0]) <= 140.0F + 60.0F + 1.0F);
    CHECK(wide[1].size() == 2);

    // Lines that fit are drawn as they are.
    const auto fits = Rows(GlyphsOf(list, Pixels(0, 20, 30, 15)));
    REQUIRE(fits.size() == 2);
    for (const auto& row : fits) CHECK_FALSE_MESSAGE(SameGlyph(row.back(), mark[0]), "[ui-wrap-ellipsis-kept]");

    // No line fits (4 units for a line over 7): the first is kept, ending with the ellipsis.
    const auto low = Rows(GlyphsOf(list, Pixels(35, 20, 30, 4)));
    REQUIRE(low.size() == 1);
    CHECK(SameGlyph(low[0].back(), mark[0]));
}

namespace {

// ---- visible and position: a tooltip panel shown by a boolean and placed by two numbers, a button shown by the same
// boolean, a text field that can be hidden, and a list whose rows are shown and moved by their items.
constexpr std::string_view kBindingDocument = R"json({
  "schema": "gyo.ui", "version": 4,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "tip": "#202020FF", "row": "#404040FF", "n": "#606060FF"},
  "actions": [{"id": "first", "payload": "none"}, {"id": "hidden", "payload": "none"}, {"id": "last", "payload": "none"},
              {"id": "submit", "payload": "string"}],
  "bindings": [
    {"id": "show", "type": "boolean"}, {"id": "edit", "type": "boolean"},
    {"id": "x", "type": "number"}, {"id": "y", "type": "integer"}, {"id": "name", "type": "string"},
    {"id": "rows", "type": "list<object>", "item_fields": {"shown": "boolean", "dx": "number"}}
  ],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": ["first", "hidden", "last"],
    "children": [
      {"type": "button", "id": "first", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [10, 5]},
       "text": {"literal": ""}, "action": "first"},
      {"type": "button", "id": "hidden", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [20, 0], "size_delta": [10, 5]},
       "visible": {"binding": "show"}, "text": {"literal": ""}, "action": "hidden"},
      {"type": "button", "id": "last", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [40, 0], "size_delta": [10, 5]},
       "text": {"literal": ""}, "action": "last"},
      {"type": "text_field", "id": "field", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [60, 0], "size_delta": [20, 5]},
       "visible": {"binding": "edit"}, "binding": "name", "max_length": 8, "action": "submit"},
      {"type": "fixed_step_list", "id": "list", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 30], "size_delta": [20, 5]},
       "binding": "rows", "max_items": 4, "item_step": [0, 5],
       "template": [
         {"type": "panel", "id": "row", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [{"item_field": "dx"}, 0], "size_delta": [10, 5]},
          "visible": {"item_field": "shown"}, "color": {"color": "row"}}
       ]},
      {"type": "panel", "id": "tip", "rect": {"anchor_min": [1, 1], "anchor_max": [1, 1], "pivot": [1, 1], "position": [{"binding": "x"}, {"binding": "y"}], "size_delta": [20, 10]},
       "visible": {"binding": "show"}, "color": {"color": "tip"},
       "children": [
         {"type": "panel", "id": "tip_inner", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 1], "pivot": [0, 0], "position": [1, 1], "size_delta": [-2, -2]},
          "color": {"color": "n"}}
       ]}
    ]
  }]
})json";

Ui::UiList Rows3() {
    Ui::UiList list;
    list.items.push_back({{{"shown", true}, {"dx", 0.0}}});
    list.items.push_back({{{"shown", false}, {"dx", 0.0}}});
    list.items.push_back({{{"shown", true}, {"dx", 7.5}}});
    return list;
}

Ui::UiBindingTable BindingValues(const bool show, const double x = -10.0, const std::int64_t y = -5) {
    return {{"show", show}, {"edit", true}, {"x", x}, {"y", y}, {"name", std::string("abc")}, {"rows", Rows3()}};
}

} // namespace

TEST_CASE("ui_runtime: visible false leaves an element out with its children, which is no failure") {
    UiWorld ui(kBindingDocument, "main", kViewport, Ui::UiText{});
    auto hidden = ui.EvaluateLayout(BindingValues(false));
    REQUIRE(hidden);
    CHECK_MESSAGE(Find(hidden.value(), "tip") == nullptr, "[ui-visible-false]");
    CHECK_MESSAGE(Find(hidden.value(), "tip_inner") == nullptr, "[ui-visible-children]");
    CHECK(Find(hidden.value(), "hidden") == nullptr);
    CHECK_MESSAGE(hidden.value().skipped.empty(), "[ui-visible-not-skipped]");
    auto frame = ui.Compose(BindingValues(false));
    REQUIRE(frame);
    CHECK(frame.value().skipped.empty());
    // The backdrop and the two rows shown; neither tooltip panel.
    CHECK(All<Ui::UiQuadDraw>(frame.value().drawList).size() == 3);

    auto shown = ui.EvaluateLayout(BindingValues(true));
    REQUIRE(shown);
    CHECK(Find(shown.value(), "tip") != nullptr);
    CHECK(Find(shown.value(), "tip_inner") != nullptr);
    auto shownFrame = ui.Compose(BindingValues(true));
    REQUIRE(shownFrame);
    CHECK_MESSAGE(All<Ui::UiQuadDraw>(shownFrame.value().drawList).size() == 5, "[ui-visible-true]");

    // A list item's field decides for its own row.
    CHECK(Find(shown.value(), "row", 0) != nullptr);
    CHECK_MESSAGE(Find(shown.value(), "row", 1) == nullptr, "[ui-visible-item]");
    CHECK(Find(shown.value(), "row", 2) != nullptr);

    // A binding not supplied is a failure: the element is left out and told.
    Ui::UiBindingTable missing = BindingValues(true);
    missing.erase("show");
    auto failed = ui.EvaluateLayout(missing);
    REQUIRE(failed);
    REQUIRE(failed.value().skipped.size() == 2);
    CHECK(failed.value().skipped[0].id == "hidden");
    CHECK(failed.value().skipped[1].id == "tip");
    CHECK(failed.value().skipped[1].failure.code == Ui::UiFailureCode::MissingBinding);
}

TEST_CASE("ui_runtime: an element hidden takes no hit, the focus order passes it, and its edit ends") {
    UiWorld ui(kBindingDocument, "main", kViewport, Ui::UiText{});
    // Clicking where the hidden button would be fires nothing.
    auto pressed = ui.Click(50.0F, 5.0F, BindingValues(false));
    REQUIRE(pressed);
    CHECK_MESSAGE(pressed.value().empty(), "[ui-visible-no-hit]");
    // The frame it is shown the pointer still hits the layout drawn, where it was hidden; from the next it is hit.
    ui.Press(50.0F, 5.0F);
    auto pressedShowing = ui.Update({}, BindingValues(true));
    REQUIRE(pressedShowing);
    CHECK_MESSAGE(pressedShowing.value().empty(), "[ui-visible-no-hit] the layout drawn hides it");
    ui.Release(50.0F, 5.0F);
    REQUIRE(ui.Update({}, BindingValues(true)));
    auto pressedShown = ui.Click(50.0F, 5.0F, BindingValues(true));
    REQUIRE(pressedShown);
    REQUIRE(pressedShown.value().size() == 1);
    CHECK(pressedShown.value()[0].action == "hidden");

    // Focus on first (the canvas shown anew); the next is last while hidden is hidden.
    UiWorld again(kBindingDocument, "main", kViewport, Ui::UiText{});
    Ui::UiInput next;
    next.focusNextPressed = true;
    REQUIRE(again.Update(next, BindingValues(false)));
    CHECK_MESSAGE(again.Focused() == "last", "[ui-visible-focus-order]");

    // The field being edited is hidden: the edit ends.
    REQUIRE(again.Click(130.0F, 5.0F, BindingValues(true)));
    REQUIRE(again.Editing() == "field");
    Ui::UiBindingTable hideField = BindingValues(true);
    hideField["edit"] = false;
    REQUIRE(again.Update({}, hideField));
    CHECK_MESSAGE(again.Editing().empty(), "[ui-visible-edit-ends]");
}

TEST_CASE("ui_runtime: an element hidden keeps its focus, which takes no activation until it is shown again") {
    UiWorld ui(kBindingDocument, "main", kViewport, Ui::UiText{});
    // Drawn once shown, then pressed where it is drawn.
    REQUIRE(ui.Update({}, BindingValues(true)));
    REQUIRE(ui.Click(50.0F, 5.0F, BindingValues(true)));
    REQUIRE(ui.Focused() == "hidden");
    Ui::UiInput activate;
    activate.activatePressed = true;
    auto whileHidden = ui.Update(activate, BindingValues(false));
    REQUIRE(whileHidden);
    CHECK_MESSAGE(whileHidden.value().empty(), "[ui-visible-focus-kept] activated while hidden");
    CHECK_MESSAGE(ui.Focused() == "hidden", "[ui-visible-focus-kept]");
    auto shownAgain = ui.Update(activate, BindingValues(true));
    REQUIRE(shownAgain);
    REQUIRE_MESSAGE(shownAgain.value().size() == 1, "[ui-visible-focus-kept] not activated when shown again");
    CHECK(shownAgain.value()[0].action == "hidden");
}

TEST_CASE("ui_runtime: a position read from a binding or a list item field places the element, and hits follow it") {
    UiWorld ui(kBindingDocument, "main", kViewport, Ui::UiText{});
    // tip: anchored at the canvas's bottom-right corner with its pivot there, moved by (x, y) = (-10, -5): its
    // bottom-right corner at (90, 45), 20 x 10 units.
    auto layout = ui.EvaluateLayout(BindingValues(true, -10.0, -5));
    REQUIRE(layout);
    const Ui::UiEvaluatedElement* tip = Find(layout.value(), "tip");
    REQUIRE(tip != nullptr);
    CHECK_MESSAGE(tip->boundsPixels.x == 140.0F, "[ui-position-binding] x " << tip->boundsPixels.x);
    CHECK_MESSAGE(tip->boundsPixels.y == 70.0F, "[ui-position-binding-y] y " << tip->boundsPixels.y);
    CHECK(tip->boundsPixels.width == 40.0F);
    CHECK(tip->boundsPixels.height == 20.0F);
    // Its child is laid out in it.
    const Ui::UiEvaluatedElement* inner = Find(layout.value(), "tip_inner");
    REQUIRE(inner != nullptr);
    CHECK(inner->boundsPixels.x == 142.0F);

    // Moved: a different x only.
    auto moved = ui.EvaluateLayout(BindingValues(true, -30.0, -5));
    REQUIRE(moved);
    CHECK_MESSAGE(Find(moved.value(), "tip")->boundsPixels.x == 100.0F, "[ui-position-binding]");
    CHECK(Find(moved.value(), "tip")->boundsPixels.y == 70.0F);

    // A list item's field: the third row moved 7.5 units right of its step.
    const Ui::UiEvaluatedElement* row = Find(layout.value(), "row", 2);
    REQUIRE(row != nullptr);
    CHECK_MESSAGE(row->boundsPixels.x == 15.0F, "[ui-position-item] " << row->boundsPixels.x);
    CHECK(row->boundsPixels.y == 80.0F);

    // Hits follow the element where it was drawn: there once drawn there, elsewhere once drawn moved (the frame its
    // binding moves it, the pointer still hits where the player saw it).
    REQUIRE(ui.EvaluateLayout(BindingValues(true, -10.0, -5)));
    ui.Move(150.0F, 75.0F);
    REQUIRE(ui.Update({}, BindingValues(true, -10.0, -5)));
    REQUIRE_FALSE(ui.Hovered().empty());
    CHECK(ui.Hovered().front() == "tip_inner");
    ui.Move(151.0F, 75.0F);
    REQUIRE(ui.Update({}, BindingValues(true, -30.0, -5)));
    REQUIRE_FALSE(ui.Hovered().empty());
    CHECK_MESSAGE(ui.Hovered().front() == "tip_inner", "[ui-pointer-last-frame] the layout drawn");
    ui.Move(150.0F, 75.0F);
    REQUIRE(ui.Update({}, BindingValues(true, -30.0, -5)));
    const std::vector<std::string> after = ui.Hovered();
    CHECK_MESSAGE(std::find(after.begin(), after.end(), "tip_inner") == after.end(), "[ui-pointer-last-frame] moved");

    // A position that is not finite leaves the element out, told.
    auto notFinite = ui.EvaluateLayout(BindingValues(true, std::numeric_limits<double>::quiet_NaN(), -5));
    REQUIRE(notFinite);
    CHECK(Find(notFinite.value(), "tip") == nullptr);
    REQUIRE(notFinite.value().skipped.size() == 1);
    CHECK(notFinite.value().skipped[0].id == "tip");
    CHECK_MESSAGE(notFinite.value().skipped[0].failure.code == Ui::UiFailureCode::RuntimeState, "[ui-position-finite]");
}

namespace {

// ---- fit_content and the size limits. Rows of texts and panels at y 0, 10, 20 and 30.
constexpr std::string_view kFitDocument = R"json({
  "schema": "gyo.ui", "version": 4,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "p": "#202020FF"},
  "actions": [],
  "bindings": [{"id": "note", "type": "string"}, {"id": "shown", "type": "boolean"},
               {"id": "names", "type": "list<object>", "item_fields": {"name": "string"}}],
  "canvases": [{
    "id": "texts", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "four", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "fit_content": [true, true]},
       "text": {"literal": "AAAA"}, "point_size": 6},
      {"type": "text", "id": "capped", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 10], "fit_content": [true, true], "max_width": 30},
       "text": {"literal": "AAAAAAAAAAAAAAAAAAAA"}, "point_size": 6, "text_overflow": "ellipsis"},
      {"type": "text", "id": "floor", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [40, 10], "fit_content": [true, true], "min_width": 20, "min_height": 8},
       "text": {"literal": "A"}, "point_size": 6},
      {"type": "text", "id": "leftward", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [1, 0], "position": [100, 0], "fit_content": [true, true]},
       "text": {"literal": "AAAA"}, "point_size": 6},
      {"type": "text", "id": "middle", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0.5, 0.5], "position": [70, 25], "fit_content": [true, true]},
       "text": {"literal": "AAAA"}, "point_size": 6},
      {"type": "text", "id": "wrapped", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 20], "fit_content": [true, true], "max_width": 30},
       "text": {"binding": "note"}, "point_size": 6, "line_break": "word_boundary"},
      {"type": "text", "id": "short", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 40], "fit_content": [true, true], "max_width": 30, "max_height": 6},
       "text": {"literal": "AAAA BBBB CCCC DDDD"}, "point_size": 6, "text_overflow": "ellipsis", "line_break": "word_boundary"},
      {"type": "text", "id": "sized", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [40, 40], "size_delta": [50, 9], "max_width": 25, "min_height": 10},
       "text": {"literal": "A"}, "point_size": 6},
      {"type": "text", "id": "mark", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [90, 44], "size_delta": [10, 6]},
       "text": {"literal": "…"}, "point_size": 6}
    ]
  }, {
    "id": "panels", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "panel", "id": "box", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "fit_content": [true, true]},
       "color": {"color": "p"},
       "children": [
         {"type": "text", "id": "box_text", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 1], "pivot": [0, 0], "position": [2, 2], "size_delta": [-4, -4]},
          "text": {"literal": "AAAA"}, "point_size": 6},
         {"type": "panel", "id": "box_foot", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 20], "size_delta": [10, 5]}},
         {"type": "panel", "id": "box_hidden", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [90, 45]},
          "visible": {"binding": "shown"}},
         {"type": "panel", "id": "box_centre", "rect": {"anchor_min": [0.5, 0.5], "anchor_max": [0.5, 0.5], "pivot": [0.5, 0.5], "position": [0, 0], "size_delta": [80, 40]}}
       ]},
      {"type": "panel", "id": "tooltip", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [40, 0], "fit_content": [true, true], "max_width": 32},
       "color": {"color": "p"},
       "children": [
         {"type": "text", "id": "tooltip_text", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 1], "pivot": [0, 0], "position": [2, 2], "size_delta": [-4, -4]},
          "text": {"literal": "AAAA BBBB CCCC DDDD"}, "point_size": 6, "line_break": "word_boundary"}
       ]},
      {"type": "fixed_step_list", "id": "list", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 30], "size_delta": [50, 6]},
       "binding": "names", "max_items": 3, "item_step": [0, 6],
       "template": [
         {"type": "text", "id": "name", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "fit_content": [true, false], "size_delta": [0, 6]},
          "text": {"item_field": "name"}, "point_size": 6}
       ]}
    ]
  }]
})json";

std::string FitDocument() {
    return std::string(kFitDocument);
}

Ui::UiBindingTable FitValues(std::string note = "AAAA BBBB CCCC DDDD") {
    Ui::UiList names;
    for (const char* name : {"A", "AAAAAA", "AAA"}) names.items.push_back({{{"name", std::string(name)}}});
    return {{"note", std::move(note)}, {"shown", false}, {"names", std::move(names)}};
}

// The element's bounds in design units.
Rect Design(const Ui::UiLayout& layout, const std::string_view id, const std::optional<std::size_t> item = std::nullopt) {
    const Ui::UiEvaluatedElement* element = Find(layout, id, item);
    REQUIRE_MESSAGE(element != nullptr, id);
    const Rect pixels = element->boundsPixels;
    return {pixels.x / kScale, pixels.y / kScale, pixels.width / kScale, pixels.height / kScale};
}

} // namespace

TEST_CASE("ui_layout: fit_content sizes a text by its content, held in its limits, growing away from its pivot") {
    UiWorld ui(FitDocument(), "texts", kViewport, EllipsisFont());
    auto evaluated = ui.EvaluateLayout(FitValues());
    REQUIRE(evaluated);
    const Ui::UiLayout& layout = evaluated.value();
    const float line = LinePixels() / kScale;

    // Four letters: 12 units by a line.
    const Rect four = Design(layout, "four");
    CHECK_MESSAGE(four.width == 12.0F, "[ui-fit-content] " << four.width);
    CHECK_MESSAGE(four.height == line, "[ui-fit-content-height] " << four.height);

    // Twenty letters (60 units) held at max_width; the line is cut with the ellipsis to fit.
    const Rect capped = Design(layout, "capped");
    CHECK_MESSAGE(capped.width == 30.0F, "[ui-fit-max] " << capped.width);
    CHECK(capped.height == line);
    // One letter held up at min_width and min_height.
    const Rect floor = Design(layout, "floor");
    CHECK_MESSAGE(floor.width == 20.0F, "[ui-fit-min] " << floor.width);
    CHECK(floor.height == 8.0F);

    // Pivot 1 grows left of its point (x 100); pivot 0.5 grows both ways around (70, 25).
    const Rect leftward = Design(layout, "leftward");
    CHECK_MESSAGE(leftward.x + leftward.width == 100.0F, "[ui-fit-pivot] " << leftward.x);
    CHECK(leftward.width == 12.0F);
    const Rect middle = Design(layout, "middle");
    CHECK_MESSAGE(middle.x == 64.0F, "[ui-fit-pivot] " << middle.x);
    CHECK(middle.y == 25.0F - line * 0.5F);

    // word_boundary within max_width: two lines of nine letters (27 units by two lines).
    const Rect wrapped = Design(layout, "wrapped");
    CHECK_MESSAGE(wrapped.width == 27.0F, "[ui-fit-wrap-width] " << wrapped.width);
    CHECK_MESSAGE(wrapped.height == line * 2.0F, "[ui-fit-wrap-height] " << wrapped.height);

    // The limits hold a size not from content too.
    const Rect sized = Design(layout, "sized");
    CHECK_MESSAGE(sized.width == 25.0F, "[ui-limit-max]");
    CHECK_MESSAGE(sized.height == 10.0F, "[ui-limit-min]");

    // Held at max_height: one line shown, ending with the ellipsis.
    const Rect shortBox = Design(layout, "short");
    CHECK(shortBox.height == 6.0F);
    auto frame = ui.Compose(FitValues());
    REQUIRE(frame);
    const Ui::UiDrawList& list = frame.value().drawList;
    const std::vector<Ui::UiGlyphDraw> mark = GlyphsOf(list, Pixels(90, 44, 10, 6));
    REQUIRE(mark.size() == 1);
    const auto rows = Rows(GlyphsOf(list, Pixels(shortBox.x, shortBox.y, shortBox.width, shortBox.height)));
    REQUIRE(rows.size() == 1);
    CHECK_MESSAGE(SameGlyph(rows[0].back(), mark[0]), "[ui-fit-ellipsis]");
    const auto cappedRows = Rows(GlyphsOf(list, Pixels(capped.x, capped.y, capped.width, capped.height)));
    REQUIRE(cappedRows.size() == 1);
    CHECK(SameGlyph(cappedRows[0].back(), mark[0]));
    CHECK(Right(cappedRows[0]) <= 60.0F + 1.0F);
}

TEST_CASE("ui_layout: fit_content sizes a panel to hold its children, and its children break at the width it ends with") {
    UiWorld ui(FitDocument(), "panels", kViewport, EllipsisFont());
    auto evaluated = ui.EvaluateLayout(FitValues());
    REQUIRE(evaluated);
    const Ui::UiLayout& layout = evaluated.value();

    // The stretched text needs its 12 x 6 and the 2-unit margins its size_delta leaves; the foot anchored at the start
    // needs y 20 + 5. The hidden child and the centred one are not counted.
    const Rect box = Design(layout, "box");
    CHECK_MESSAGE(box.width == 16.0F, "[ui-fit-panel-stretch] " << box.width);
    CHECK_MESSAGE(box.height == 25.0F, "[ui-fit-panel-start] " << box.height);
    const Rect boxText = Design(layout, "box_text");
    CHECK(boxText.x == 2.0F);
    CHECK(boxText.width == 12.0F);

    // The tooltip: the text wants one line of 57 units (61 with the margins), held at 32; the text then breaks at 28
    // into two lines, so the tooltip is two lines and the margins high.
    const Rect tooltip = Design(layout, "tooltip");
    CHECK_MESSAGE(tooltip.width == 32.0F, "[ui-fit-panel-max] " << tooltip.width);
    CHECK_MESSAGE(tooltip.height == LinePixels() + 4.0F, "[ui-fit-child-wraps] " << tooltip.height);

    // Each list row measured on its own.
    CHECK_MESSAGE(Design(layout, "name", 0).width == 3.0F, "[ui-fit-list-rows]");
    CHECK(Design(layout, "name", 1).width == 18.0F);
    CHECK(Design(layout, "name", 2).width == 9.0F);

    // What the layout gives is what is drawn: the panel's quad.
    auto frame = ui.Compose(FitValues());
    REQUIRE(frame);
    const Ui::UiEvaluatedElement* tooltipLayout = Find(layout, "tooltip");
    bool drawn = false;
    for (const Ui::UiQuadDraw& quad : All<Ui::UiQuadDraw>(frame.value().drawList)) {
        drawn = drawn || (quad.rect.x == tooltipLayout->boundsPixels.x && quad.rect.y == tooltipLayout->boundsPixels.y &&
                          quad.rect.width == tooltipLayout->boundsPixels.width &&
                          quad.rect.height == tooltipLayout->boundsPixels.height);
    }
    CHECK_MESSAGE(drawn, "[ui-fit-drawn-as-laid-out]");
}

TEST_CASE("ui_layout: the size a layout gives is this frame's, from the bindings it is given") {
    UiWorld ui(FitDocument(), "texts", kViewport, EllipsisFont());
    auto before = ui.EvaluateLayout(FitValues("AAAA"));
    REQUIRE(before);
    const Ui::UiEvaluatedElement* first = Find(before.value(), "wrapped");
    REQUIRE(first != nullptr);
    CHECK(first->boundsPixels.width == 24.0F);
    CHECK(first->boundsPixels.height == LinePixels());
    // Written and laid out again in the same frame (the same-frame query in Update): the new text's size, in design
    // units once divided by the fit.
    auto after = ui.LayoutNow(FitValues("AAAA BBBB CCCC DDDD"));
    REQUIRE(after);
    const Ui::UiEvaluatedElement* second = Find(after.value(), "wrapped");
    REQUIRE(second != nullptr);
    const Ui::UiCanvasFit fit = Ui::FitDesignCanvas({.size = {100.0F, 50.0F}}, kViewport);
    CHECK_MESSAGE(second->boundsPixels.width / fit.scale == 27.0F, "[ui-fit-same-frame]");
    CHECK(second->boundsPixels.height / fit.scale == LinePixels() * 2.0F / kScale);
}

TEST_CASE("ui_layout: the same-frame query gives what the layout System then writes in UiComputedNode") {
    UiWorld ui(FitDocument(), "texts", kViewport, EllipsisFont());
    REQUIRE(ui.EvaluateLayout(FitValues("AAAA")));
    auto now = ui.LayoutNow(FitValues("AAAA BBBB CCCC DDDD"));
    REQUIRE(now);
    auto laid = ui.Laid();
    REQUIRE(laid);
    REQUIRE_MESSAGE(now.value().elements.size() == laid.value().elements.size(), "[ui-layout-query]");
    for (std::size_t i = 0; i < now.value().elements.size(); ++i) {
        const Ui::UiEvaluatedElement& asked = now.value().elements[i];
        const Ui::UiEvaluatedElement& written = laid.value().elements[i];
        INFO("element " << asked.id);
        CHECK_MESSAGE(asked.node == written.node, "[ui-layout-query]");
        CHECK(asked.id == written.id);
        CHECK(asked.drawOrder == written.drawOrder);
        CHECK(asked.listItemIndex == written.listItemIndex);
        CHECK_MESSAGE((asked.boundsPixels.x == written.boundsPixels.x && asked.boundsPixels.y == written.boundsPixels.y &&
                       asked.boundsPixels.width == written.boundsPixels.width &&
                       asked.boundsPixels.height == written.boundsPixels.height),
                      "[ui-layout-query]");
        CHECK((asked.clipPixels.x == written.clipPixels.x && asked.clipPixels.y == written.clipPixels.y &&
               asked.clipPixels.width == written.clipPixels.width && asked.clipPixels.height == written.clipPixels.height));
    }
    CHECK(now.value().skipped.size() == laid.value().skipped.size());

    // A list made shorter in Update: the query lays out the rows the list has now, as the layout System does once the
    // rows are brought to the binding.
    UiWorld lists(FitDocument(), "panels", kViewport, EllipsisFont());
    auto three = lists.EvaluateLayout(FitValues());
    REQUIRE(three);
    REQUIRE(Find(three.value(), "name", 2) != nullptr);
    Ui::UiBindingTable shorter = FitValues();
    auto& names = std::get<Ui::UiList>(shorter.at("names")).items;
    names.erase(names.begin() + 1, names.end());
    auto fewer = lists.LayoutNow(shorter);
    REQUIRE(fewer);
    REQUIRE(Find(fewer.value(), "name", 0) != nullptr);
    auto fewerLaid = lists.Laid();
    REQUIRE(fewerLaid);
    CHECK_MESSAGE(fewer.value().elements.size() == fewerLaid.value().elements.size(), "[ui-layout-query-rows]");
    CHECK_MESSAGE(Find(fewer.value(), "name", 1) == nullptr, "[ui-layout-query-rows]");
    // The rows past the list's length are not there at all: not laid out, not told left out.
    CHECK_MESSAGE(fewer.value().skipped.size() == fewerLaid.value().skipped.size(), "[ui-layout-query-rows]");
    for (const Ui::UiSkippedElement& left : fewer.value().skipped) {
        CHECK_MESSAGE(left.listItemIndex.value_or(0) == 0, "[ui-layout-query-rows] " << left.id);
    }
}

TEST_CASE("ui_layout: a text sized by its content whose font is not in UiText measures as nothing, held at its minimum") {
    UiWorld ui(FitDocument(), "texts", kViewport, Ui::UiText{});
    auto evaluated = ui.EvaluateLayout(FitValues());
    REQUIRE(evaluated);
    CHECK(evaluated.value().skipped.empty());
    const Rect floor = Design(evaluated.value(), "floor");
    CHECK(floor.width == 20.0F);
    CHECK(floor.height == 8.0F);
    CHECK(Design(evaluated.value(), "four").width == 0.0F);
}

// Widths a valid document can give a text that breaks: below zero (a stretched box narrower than its margins, or a
// child of a box held narrow by max_width) and far wider than any viewport. Neither ends the program.
constexpr std::string_view kWidthDocument = R"json({
  "schema": "gyo.ui", "version": 4,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000"},
  "actions": [],
  "bindings": [],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "narrow", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [-500, 0], "fit_content": [false, true]},
       "text": {"literal": "AAAA BBBB"}, "point_size": 6, "line_break": "word_boundary"},
      {"type": "panel", "id": "held", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 10], "fit_content": [true, true], "max_width": 10},
       "children": [
         {"type": "text", "id": "held_text", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 1], "pivot": [0, 0], "position": [20, 2], "size_delta": [-40, -4]},
          "text": {"literal": "AAAA BBBB"}, "point_size": 6, "line_break": "word_boundary"}
       ]},
      {"type": "panel", "id": "held_start", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [50, 10], "fit_content": [true, true]},
       "children": [
         {"type": "panel", "id": "start_child", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [30, 2], "size_delta": [-10, 5]}}
       ]},
      {"type": "text", "id": "vast", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 30], "fit_content": [true, true], "max_width": 10000000},
       "text": {"literal": "AAAA"}, "point_size": 6, "line_break": "word_boundary"}
    ]
  }]
})json";

TEST_CASE("ui_layout: a breaking text of a width below zero is left out as a negative size; a vast one is laid out") {
    UiWorld ui(std::string(kWidthDocument), "main", kViewport, EllipsisFont());
    auto evaluated = ui.EvaluateLayout({});
    REQUIRE(evaluated);
    const Ui::UiLayout& layout = evaluated.value();
    std::set<std::string> skipped;
    for (const Ui::UiSkippedElement& element : layout.skipped) {
        CHECK(element.failure.code == Ui::UiFailureCode::RuntimeState);
        skipped.insert(element.id);
    }
    CHECK_MESSAGE((skipped == std::set<std::string>{"narrow", "held_text", "start_child"}), "[ui-fit-negative-width]");
    // On x the child's content (27 units less its -40 margins) is held at max_width; at that width the child is
    // negative, left out, and holds nothing on y.
    const Rect held = Design(layout, "held");
    CHECK(held.width == 10.0F);
    CHECK_MESSAGE(held.height == 0.0F, "[ui-fit-negative-width] " << held.height);
    // A child anchored at the start, of negative width, holds nothing either (counted, it would need 30 - 10).
    const Rect heldStart = Design(layout, "held_start");
    CHECK_MESSAGE(heldStart.width == 0.0F, "[ui-fit-negative-width] " << heldStart.width);
    CHECK(heldStart.height == 0.0F);
    const Rect vast = Design(layout, "vast");
    CHECK(vast.width == 12.0F);
    CHECK(vast.height == LinePixels() / kScale);
    REQUIRE(ui.Compose({}));
}

// Fits at the fits a viewport gives other than 2: a box sized by its text holds it, though its size goes through design
// units and back (a float or so off); the box never takes the ellipsis or leaves a line out.
constexpr std::string_view kScaleDocument = R"json({
  "schema": "gyo.ui", "version": 4,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000"},
  "actions": [],
  "bindings": [],
  "canvases": [{
    "id": "name", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "name_text", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [1, 1], "fit_content": [true, true], "max_width": 90},
       "text": {"literal": "AAAA BBB"}, "point_size": 6, "text_overflow": "ellipsis"}
    ]
  }, {
    "id": "tip", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "tip_text", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [1, 1], "fit_content": [true, true], "max_width": 30},
       "text": {"literal": "AAAA BBBB CCCC DDDD"}, "point_size": 6, "text_overflow": "ellipsis", "line_break": "word_boundary"}
    ]
  }, {
    "id": "box", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "panel", "id": "box_panel", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [1, 1], "fit_content": [true, true], "max_width": 32},
       "children": [
         {"type": "text", "id": "box_text", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 1], "pivot": [0, 0], "position": [2, 2], "size_delta": [-4, -4]},
          "text": {"literal": "AAAA BBBB CCCC DDDD"}, "point_size": 6, "text_overflow": "ellipsis", "line_break": "word_boundary"}
       ]}
    ]
  }, {
    "id": "mark", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "text", "id": "mark_text", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [1, 1], "size_delta": [20, 10]},
       "text": {"literal": "\u2026"}, "point_size": 6}
    ]
  }]
})json";

TEST_CASE("ui_layout: a box sized by its text holds it at fits other than 2, with no ellipsis and no line left out") {
    UiWorld ui(std::string(kScaleDocument), "mark", kViewport, EllipsisFont());
    struct Expected final {
        const char* canvas;
        std::size_t glyphs;
        std::size_t rows;
    };
    std::size_t failures = 0;
    for (int width = 101; width < 400; ++width) {
        // The camera's target is whole pixels: a square viewport gives the fit of width / 100, as the 2:1 one did.
        ui.Resize({static_cast<float>(width), static_cast<float>(width)});
        ui.Activate("mark");
        auto markFrame = ui.Compose({});
        REQUIRE(markFrame);
        const std::vector<Ui::UiGlyphDraw> mark = All<Ui::UiGlyphDraw>(markFrame.value().drawList);
        REQUIRE(mark.size() == 1);
        for (const Expected& expected : {Expected{"name", 7, 1}, Expected{"tip", 16, 2}, Expected{"box", 16, 2}}) {
            ui.Activate(expected.canvas);
            auto frame = ui.Compose({});
            REQUIRE(frame);
            const std::vector<Ui::UiGlyphDraw> glyphs = All<Ui::UiGlyphDraw>(frame.value().drawList);
            const bool ellipsis = std::any_of(glyphs.begin(), glyphs.end(),
                                              [&](const Ui::UiGlyphDraw& g) { return SameGlyph(g, mark[0]); });
            const std::size_t rows = Rows(glyphs).size();
            if (ellipsis || glyphs.size() != expected.glyphs || rows != expected.rows) {
                ++failures;
                INFO("viewport width " << width << ", canvas " << expected.canvas);
                CHECK_MESSAGE(!ellipsis, "[ui-fit-scale-holds] took the ellipsis");
                CHECK_MESSAGE(glyphs.size() == expected.glyphs, "[ui-fit-scale-holds] " << glyphs.size() << " glyphs");
                CHECK_MESSAGE(rows == expected.rows, "[ui-fit-scale-holds] " << rows << " rows");
            }
        }
    }
    CHECK(failures == 0U);
}
