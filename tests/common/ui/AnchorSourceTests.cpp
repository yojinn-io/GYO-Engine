// Version 10 at run time (docs/architecture/target/v2/ui.zh-Hant.md, section 4.5; UI-19): an element's anchors read from
// a binding or a list item field, so its size is a share of its parent (a health bar's fill). Tags "[ui-anchor-...]" are
// the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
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

// Two pixels to a design unit; every rect below is a whole number of pixels at the shares the cases give.
constexpr Ui::UiViewport kViewport{200.0F, 100.0F};
constexpr float kScale = 2.0F;

constexpr std::string_view kDocument = R"json({
  "schema": "gyo.ui", "version": 10,
  "design_canvas": {"size": [100, 50], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000", "p": "#202020FF", "line": "#FF0000FF"},
  "actions": [],
  "bindings": [{"id": "left", "type": "number"}, {"id": "top", "type": "number"}, {"id": "right", "type": "number"},
               {"id": "bottom", "type": "number"}, {"id": "whole", "type": "integer"},
               {"id": "rows", "type": "list<object>", "item_fields": {"from": "number", "to": "number"}}],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "panel", "id": "track", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [10, 5], "size_delta": [40, 20]},
       "color": {"color": "p"},
       "children": [
         {"type": "panel", "id": "fill", "rect": {"anchor_min": [0, 0], "anchor_max": [{"binding": "right"}, 1]}, "color": {"color": "line"},
          "children": [{"type": "panel", "id": "fill_child"}]},
         {"type": "panel", "id": "level", "rect": {"anchor_min": [0, {"binding": "top"}], "anchor_max": [1, 1]}},
         {"type": "panel", "id": "four", "rect": {"anchor_min": [{"binding": "left"}, {"binding": "top"}], "anchor_max": [{"binding": "right"}, {"binding": "bottom"}]}},
         {"type": "panel", "id": "half", "rect": {"anchor_min": [0.5, 0], "anchor_max": [{"binding": "right"}, 1]}},
         {"type": "panel", "id": "integer", "rect": {"anchor_min": [0, 0], "anchor_max": [{"binding": "whole"}, 1]}},
         {"type": "panel", "id": "inset", "rect": {"anchor_min": [0, 0], "anchor_max": [{"binding": "right"}, 1], "size_delta": [-4, -4], "min_width": 0}},
         {"type": "panel", "id": "beside"}
       ]},
      {"type": "fixed_step_list", "id": "list", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [60, 5], "size_delta": [20, 5]},
       "binding": "rows", "max_items": 4, "item_step": [0, 5],
       "template": [{"type": "panel", "id": "row", "rect": {"anchor_min": [{"item_field": "from"}, 0], "anchor_max": [{"item_field": "to"}, 1]}}]}
    ]
  }, {
    "id": "fitted", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "panel", "id": "box", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "fit_content": [true, true]},
       "children": [
         {"type": "panel", "id": "wide", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 5]}},
         {"type": "panel", "id": "share", "rect": {"anchor_min": [0, 0], "anchor_max": [{"binding": "right"}, 0], "pivot": [0, 0], "position": [0, 5], "size_delta": [0, 5]},
          "children": [{"type": "panel", "id": "share_child", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [40, 5]}}]},
         {"type": "panel", "id": "share_from", "rect": {"anchor_min": [{"binding": "right"}, 0], "anchor_max": [1, 0], "pivot": [0, 0], "position": [0, 5], "size_delta": [0, 5]},
          "children": [{"type": "panel", "id": "from_child", "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [40, 5]}}]}
       ]},
      {"type": "text", "id": "note", "rect": {"anchor_min": [0, 0], "anchor_max": [{"binding": "right"}, 0], "pivot": [0, 0], "position": [0, 20], "fit_content": [false, true]},
       "text": {"literal": "AAAA BBBB"}, "point_size": 6, "line_break": "word_boundary"}
    ]
  }]
})json";

struct Shares final {
    double left = 0.25;
    double top = 0.5;
    double right = 0.75;
    double bottom = 1.0;
    std::int64_t whole = 1;
};

Ui::UiBindingTable Values(const Shares shares = {}) {
    Ui::UiList rows;
    rows.items.push_back({{{"from", 0.0}, {"to", 0.5}}});
    rows.items.push_back({{{"from", 0.25}, {"to", 1.0}}});
    return {{"left", shares.left},     {"top", shares.top},     {"right", shares.right},
            {"bottom", shares.bottom}, {"whole", shares.whole}, {"rows", std::move(rows)}};
}

const Ui::UiEvaluatedElement* Find(const Ui::UiLayout& layout, const std::string_view id,
                                   const std::optional<std::size_t> item = std::nullopt) {
    for (const Ui::UiEvaluatedElement& element : layout.elements) {
        if (element.id == id && element.listItemIndex == item) return &element;
    }
    return nullptr;
}

// The element is laid out at expected, in design units.
void CheckAt(const Ui::UiLayout& layout, const std::string_view id, const Rect expected, const std::string_view tag,
             const std::optional<std::size_t> item = std::nullopt) {
    const Ui::UiEvaluatedElement* element = Find(layout, id, item);
    REQUIRE_MESSAGE(element != nullptr, tag << " " << id);
    const Rect at = element->boundsPixels;
    CHECK_MESSAGE((at.x == expected.x * kScale && at.y == expected.y * kScale && at.width == expected.width * kScale &&
                   at.height == expected.height * kScale),
                  tag << " " << id << ": " << at.x << ", " << at.y << ", " << at.width << ", " << at.height);
}

Ui::UiLayout LayoutOf(UiWorld& ui, const Ui::UiBindingTable& values) {
    auto layout = ui.EvaluateLayout(values);
    REQUIRE(layout);
    return std::move(layout).value();
}

} // namespace

TEST_CASE("ui_layout: an anchor read from a binding or a list item field makes an element a share of its parent") {
    UiWorld ui(kDocument, "main", kViewport, Ui::UiText{});
    // The track is 40 by 20 at (10, 5).
    const Ui::UiLayout layout = LayoutOf(ui, Values());
    CHECK(layout.skipped.empty());
    CheckAt(layout, "fill", {10.0F, 5.0F, 30.0F, 20.0F}, "[ui-anchor-read] the right edge");
    CheckAt(layout, "fill_child", {10.0F, 5.0F, 30.0F, 20.0F}, "[ui-anchor-read] a child in it");
    CheckAt(layout, "level", {10.0F, 15.0F, 40.0F, 10.0F}, "[ui-anchor-read] the top edge");
    CheckAt(layout, "four", {20.0F, 15.0F, 20.0F, 10.0F}, "[ui-anchor-read] all four");
    CheckAt(layout, "integer", {10.0F, 5.0F, 40.0F, 20.0F}, "[ui-anchor-read] an integer");
    CheckAt(layout, "row", {60.0F, 5.0F, 10.0F, 5.0F}, "[ui-anchor-read] a row's own", 0);
    CheckAt(layout, "row", {65.0F, 10.0F, 15.0F, 5.0F}, "[ui-anchor-read] a row's own", 1);

    // Each frame's own values, and what is drawn is what is laid out.
    auto frame = ui.Compose(Values({.right = 0.25}));
    REQUIRE(frame);
    const std::vector<Ui::UiQuadDraw> quads = All<Ui::UiQuadDraw>(frame.value().drawList);
    CHECK_MESSAGE(std::any_of(quads.begin(), quads.end(),
                              [](const Ui::UiQuadDraw& quad) {
                                  return quad.rect.x == 20.0F && quad.rect.y == 10.0F && quad.rect.width == 20.0F &&
                                         quad.rect.height == 40.0F;
                              }),
                  "[ui-anchor-read] drawn");
}

TEST_CASE("ui_layout: an anchor read is held in [0, 1], and a maximum below its minimum is the minimum") {
    UiWorld ui(kDocument, "main", kViewport, Ui::UiText{});
    for (const double full : {1.0, 1.5, 1e300}) {
        CheckAt(LayoutOf(ui, Values({.right = full})), "fill", {10.0F, 5.0F, 40.0F, 20.0F}, "[ui-anchor-held]");
    }
    for (const double none : {0.0, -0.5, -1e300}) {
        const Ui::UiLayout layout = LayoutOf(ui, Values({.right = none}));
        CHECK_MESSAGE(layout.skipped.empty(), "[ui-anchor-held] nothing of it is no failure");
        CheckAt(layout, "fill", {10.0F, 5.0F, 0.0F, 20.0F}, "[ui-anchor-held]");
        CheckAt(layout, "inset", {10.0F, 7.0F, 0.0F, 16.0F}, "[ui-anchor-held] min_width holds an inset one at nothing");
    }
    CheckAt(LayoutOf(ui, Values({.top = -3.0})), "level", {10.0F, 5.0F, 40.0F, 20.0F}, "[ui-anchor-held] the minimum");
    CheckAt(LayoutOf(ui, Values({.whole = 7})), "integer", {10.0F, 5.0F, 40.0F, 20.0F}, "[ui-anchor-held] an integer");

    // right is left of left, and bottom above top: no size, at the minimum.
    const Ui::UiLayout crossed = LayoutOf(ui, Values({.left = 0.75, .top = 0.5, .right = 0.25, .bottom = 0.0}));
    CHECK_MESSAGE(crossed.skipped.empty(), "[ui-anchor-order]");
    CheckAt(crossed, "four", {40.0F, 15.0F, 0.0F, 0.0F}, "[ui-anchor-order] both read");
    CheckAt(crossed, "half", {30.0F, 5.0F, 0.0F, 20.0F}, "[ui-anchor-order] one read");
}

TEST_CASE("ui_layout: an element whose anchor does not resolve is left out with its children, and told") {
    UiWorld ui(kDocument, "main", kViewport, Ui::UiText{});
    const auto checkLeftOut = [&](const Ui::UiBindingTable& values, const Ui::UiFailureCode code) {
        const Ui::UiLayout layout = LayoutOf(ui, values);
        CHECK_MESSAGE(Find(layout, "fill") == nullptr, "[ui-anchor-finite]");
        CHECK_MESSAGE(Find(layout, "fill_child") == nullptr, "[ui-anchor-finite]");
        CHECK(Find(layout, "level") != nullptr);
        CHECK(Find(layout, "beside") != nullptr);
        const auto told = std::find_if(layout.skipped.begin(), layout.skipped.end(),
                                       [](const auto& skipped) { return skipped.id == "fill"; });
        REQUIRE_MESSAGE(told != layout.skipped.end(), "[ui-anchor-finite]");
        CHECK_MESSAGE(told->failure.code == code, "[ui-anchor-finite] " << told->failure.message);
    };
    checkLeftOut(Values({.right = std::numeric_limits<double>::quiet_NaN()}), Ui::UiFailureCode::RuntimeState);
    checkLeftOut(Values({.right = std::numeric_limits<double>::infinity()}), Ui::UiFailureCode::RuntimeState);
    Ui::UiBindingTable missing = Values();
    missing.erase("right");
    checkLeftOut(missing, Ui::UiFailureCode::MissingBinding);
}

TEST_CASE("ui_layout: a parent sized by its content does not count a child on the axis its anchors are read on") {
    Ui::UiText text;
    REQUIRE(text.AddFont("test.font", GYO::Test::UiSupport::Font(GYO_UI_TEST_ELLIPSIS_FONT)));
    UiWorld ui(kDocument, "fitted", kViewport, std::move(text));
    // Counted, share and share_from would need 40 across for their children. Down, their anchors are written: 5 + 5.
    for (const double share : {0.0, 0.5, 1.0}) {
        const Ui::UiLayout layout = LayoutOf(ui, Values({.right = share}));
        CheckAt(layout, "box", {0.0F, 0.0F, 20.0F, 10.0F}, "[ui-anchor-fit]");
        CheckAt(layout, "share", {0.0F, 5.0F, 20.0F * static_cast<float>(share), 5.0F}, "[ui-anchor-fit]");
    }
    // A text's height follows the width it reads: two lines of four letters (12 units each) in 20, one line in 50.
    const auto height = [&](const double share) {
        const Ui::UiLayout layout = LayoutOf(ui, Values({.right = share}));
        const Ui::UiEvaluatedElement* note = Find(layout, "note");
        REQUIRE(note != nullptr);
        return note->boundsPixels.height;
    };
    const float two = height(0.2);
    const float one = height(0.5);
    CHECK(one > 0.0F);
    CHECK_MESSAGE(two == one * 2.0F, "[ui-anchor-read] a text breaks at the width read");
}
