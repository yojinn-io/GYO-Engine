// The gyo.ui runtime (docs/architecture/target/v2/ui.zh-Hant.md, section 4.5; UI-3): ported from master's
// tests/common/ui/UiRuntimeTests.cpp. Text is no longer a draw command: a text's evaluation (compose, select, list
// items) is checked by the glyphs drawn in its bounds with the test font. Tags "[ui-...]" are the mutants'
// expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <tuple>
#include <string_view>
#include <variant>
#include <vector>

#include "UiLayoutGolden.hpp"
#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"

namespace GYO::Test::Ui {
using namespace GYO::Engine::Ui;
namespace Math = GYO::Engine::Math;
using GYO::Test::UiSupport::Replace;
using GYO::Test::UiSupport::UiWorld;
namespace {

constexpr std::string_view kDocument = R"json({
  "schema": "gyo.ui",
  "version": 1,
  "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
  "fonts": { "ui": "test.font" },
  "default_font": "ui",
  "colors": {
    "background": "#000000FF",
    "white": "#FFFFFFFF",
    "gray": "#808080FF",
    "normal": "#202020FF",
    "focused": "#804000FF",
    "pressed": "#C06000FF",
    "track": "#303030FF",
    "fill": "#E08020FF",
    "thumb": "#FFFFFFFF"
  },
  "actions": [
    { "id": "back", "payload": "none" },
    { "id": "one", "payload": "none" },
    { "id": "two", "payload": "none" },
    { "id": "set_gamma", "payload": "number" }
  ],
  "bindings": [
    { "id": "gamma", "type": "number", "preview": 1.0 },
    { "id": "outcome", "type": "enum", "values": ["win", "lose"], "preview": "win" },
    {
      "id": "rooms",
      "type": "list<object>",
      "item_fields": { "kills": "integer", "name": "string" },
      "preview": [
        { "kills": 2, "name": "A" },
        { "kills": 5, "name": "B" }
      ]
    }
  ],
  "canvases": [
    {
      "id": "screen",
      "backdrop_color": "background",
      "default_focus": "button_one",
      "cancel_action": "back",
      "focus_order": ["button_one", "button_two", "gamma_slider"],
      "children": [
        {
          "type": "container",
          "id": "stretch_parent",
          "rect": {
            "anchor_min": [0, 0], "anchor_max": [1, 1], "pivot": [0.5, 0.5],
            "position": [0, 0], "size_delta": [-20, -20]
          },
          "children": [
            {
              "type": "button",
              "id": "button_one",
              "rect": {
                "anchor_min": [0, 0], "anchor_max": [1, 1], "pivot": [0.5, 0.5],
                "position": [0, 0], "size_delta": [40, -40]
              },
              "text": { "literal": "ゲームスタート" },
              "point_size": 10,
              "text_color": { "color": "white" },
              "horizontal_align": "center",
              "vertical_align": "center",
              "action": "one",
              "background": { "normal": "normal", "focused": "focused", "pressed": "pressed" }
            }
          ]
        },
        {
          "type": "button",
          "id": "button_two",
          "rect": {
            "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0],
            "position": [65, 5], "size_delta": [30, 20]
          },
          "text": { "literal": "TWO" },
          "point_size": 10,
          "text_color": { "color": "white" },
          "action": "two",
          "background": { "normal": "normal", "focused": "focused", "pressed": "pressed" }
        },
        {
          "type": "horizontal_slider",
          "id": "gamma_slider",
          "rect": {
            "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0],
            "position": [10, 75], "size_delta": [80, 20]
          },
          "text": { "literal": "GAMMA" },
          "point_size": 8,
          "text_color": { "color": "white" },
          "action": "set_gamma",
          "background": { "normal": "normal", "focused": "focused", "pressed": "pressed" },
          "binding": "gamma",
          "minimum": 0.75,
          "maximum": 1.5,
          "step": 0.05,
          "value_format": { "decimals": 2, "show_plus": false },
          "track_color": "track",
          "fill_color": "fill",
          "thumb_color": "thumb"
        },
        {
          "type": "fixed_step_list",
          "id": "room_list",
          "rect": {
            "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0],
            "position": [5, 2], "size_delta": [40, 20]
          },
          "binding": "rooms",
          "max_items": 4,
          "item_step": [0, 9],
          "template": [
            {
              "type": "text",
              "id": "room_row",
              "rect": {
                "anchor_min": [0, 0], "anchor_max": [1, 0], "pivot": [0, 0],
                "position": [0, 0], "size_delta": [0, 8]
              },
              "text": {
                "compose": {
                  "format": "{name} {kills}",
                  "placeholders": {
                    "kills": { "item_field": "kills", "format": { "decimals": 0, "show_plus": false } },
                    "name": { "item_field": "name" }
                  }
                }
              },
              "point_size": 7,
              "text_color": { "color": "gray" }
            }
          ]
        },
        {
          "type": "text",
          "id": "outcome",
          "rect": {
            "anchor_min": [0.5, 0.5], "anchor_max": [0.5, 0.5], "pivot": [0.5, 0.5],
            "position": [0, 0], "size_delta": [30, 10]
          },
          "text": {
            "select": {
              "binding": "outcome",
              "cases": { "lose": "LOSE", "win": "WIN" }
            }
          },
          "point_size": 8,
          "text_color": { "color": "white" },
          "horizontal_align": "center",
          "vertical_align": "center"
        }
      ]
    }
  ]
})json";

// A UiText without fonts (text left out) for the cases that do not look at text.
[[nodiscard]] std::shared_ptr<const UiDocument> Document() { return GYO::Test::UiSupport::Parse(kDocument); }

[[nodiscard]] UiBindingTable Bindings() {
    UiList rooms;
    rooms.items.push_back({{{"kills", std::int64_t{2}}, {"name", std::string{"A"}}}});
    rooms.items.push_back({{{"kills", std::int64_t{5}}, {"name", std::string{"B"}}}});
    return {
        {"gamma", 1.0},
        {"outcome", std::string{"win"}},
        {"rooms", std::move(rooms)},
    };
}

[[nodiscard]] UiInput Activate() {
    UiInput input;
    input.activatePressed = true;
    return input;
}

// The glyphs drawn inside an evaluated element's bounds.
std::size_t GlyphsIn(const UiDrawList& list, const Math::Rect bounds) {
    std::size_t n = 0;
    for (const UiGlyphDraw& g : GYO::Test::UiSupport::All<UiGlyphDraw>(list)) {
        const float cx = g.rect.x + g.rect.width * 0.5F;
        const float cy = g.rect.y + g.rect.height * 0.5F;
        if (cx >= bounds.x && cx < bounds.x + bounds.width && cy >= bounds.y && cy < bounds.y + bounds.height) ++n;
    }
    return n;
}

} // namespace

TEST_CASE("ui_runtime: compose and select text and list items are evaluated with the bindings") {
    UiWorld ui(Document(), "screen", {1000.0F, 1000.0F}, GYO::Test::UiSupport::TextWithFont());
    auto layout = ui.EvaluateLayout(Bindings());
    REQUIRE(layout);
    auto frame = ui.Compose(Bindings());
    REQUIRE(frame);
    std::vector<std::size_t> rows;
    std::size_t outcome = 0;
    for (const UiEvaluatedElement& element : layout.value().elements) {
        if (element.id == "room_row") rows.push_back(GlyphsIn(frame.value().drawList, element.boundsPixels));
        if (element.id == "outcome") outcome = GlyphsIn(frame.value().drawList, element.boundsPixels);
    }
    // "A 2" and "B 5": two glyphs each (a space draws nothing).
    REQUIRE(rows.size() == 2);
    CHECK_MESSAGE((rows[0] == 2 && rows[1] == 2), "[ui-list-items] " << rows[0] << " " << rows[1]);
    UiBindingTable lose = Bindings();
    lose["outcome"] = std::string{"lose"};
    auto losing = ui.Compose(lose);
    REQUIRE(losing);
    // The outcome's box also holds part of button_one's centred text; "LOSE" is one glyph more than "WIN".
    for (const UiEvaluatedElement& element : layout.value().elements) {
        if (element.id == "outcome") {
            CHECK_MESSAGE(GlyphsIn(losing.value().drawList, element.boundsPixels) == outcome + 1, "[ui-select-text]");
        }
    }
}

// Each draw's rectangle, in the draw list's order.
std::vector<std::array<float, 4>> DrawRects(const UiDrawList& list) {
    std::vector<std::array<float, 4>> rects;
    for (const UiDrawCommand& command : list.commands) {
        std::visit([&rects](const auto& draw) { rects.push_back({draw.rect.x, draw.rect.y, draw.rect.width, draw.rect.height}); },
                   command);
    }
    return rects;
}

TEST_CASE("ui_runtime: a list's rows added later are drawn in the document's order, not in the order they were made") {
    UiBindingTable one = Bindings();
    std::get<UiList>(one.at("rooms")).items.pop_back();
    UiWorld grown(Document(), "screen", {1000.0F, 1000.0F}, GYO::Test::UiSupport::TextWithFont());
    REQUIRE(grown.Compose(one));
    auto later = grown.Compose(Bindings());
    REQUIRE(later);
    UiWorld whole(Document(), "screen", {1000.0F, 1000.0F}, GYO::Test::UiSupport::TextWithFont());
    auto atOnce = whole.Compose(Bindings());
    REQUIRE(atOnce);
    CHECK_MESSAGE(DrawRects(later.value().drawList) == DrawRects(atOnce.value().drawList), "[ui-draw-order]");
}

TEST_CASE("ui_runtime: UiRuntime applies nested stretch layout and parent clipping") {
    UiWorld ui(Document(), "screen", {200.0F, 100.0F}, UiText{});
    auto composed = ui.Compose(PreviewBindings(*Document()));
    REQUIRE(composed);

    // The rows and the outcome text are checked with a font in "compose and select text ..." above.
    bool foundStretchedButton = false;
    for (const UiDrawCommand& command : composed.value().drawList.commands) {
        if (const auto* quad = std::get_if<UiQuadDraw>(&command);
            quad != nullptr && quad->rect.width == doctest::Approx(120.0F)) {
            foundStretchedButton = true;
            CHECK(quad->rect.x == doctest::Approx(40.0F));
            CHECK_MESSAGE(quad->clip.x == doctest::Approx(60.0F), "[ui-parent-clip]");
            CHECK(quad->clip.width == doctest::Approx(80.0F));
        }
    }
    CHECK(foundStretchedButton);
}

TEST_CASE("ui_runtime: UiRuntime reverse hit test honors the nested clip rectangle") {
    UiWorld ui(Document(), "screen", {200.0F, 100.0F}, UiText{});
    auto outside = ui.Click(55.0F, 40.0F, Bindings());
    REQUIRE(outside);
    CHECK(outside.value().empty());

    auto inside = ui.Click(65.0F, 40.0F, Bindings());
    REQUIRE(inside);
    REQUIRE(inside.value().size() == 1);
    CHECK(inside.value()[0].action == "one");
    CHECK(std::holds_alternative<std::monostate>(inside.value()[0].payload));
}

TEST_CASE("ui_runtime: shared evaluated layout exposes draw order, clipping, and list instances") {
    UiWorld ui(Document(), "screen", {200.0F, 100.0F}, UiText{});
    auto layout = ui.EvaluateLayout(PreviewBindings(*Document()));
    REQUIRE(layout);

    // The pointer's hits (picking's, on the layout drawn): outside the nested clip no button, inside it button_one.
    ui.Move(55.0F, 40.0F);
    REQUIRE(ui.Update({}, PreviewBindings(*Document())));
    const std::vector<std::string> outside = ui.Hovered();
    CHECK(std::find(outside.begin(), outside.end(), "button_one") == outside.end());
    ui.Move(65.0F, 40.0F);
    REQUIRE(ui.Update({}, PreviewBindings(*Document())));
    const std::vector<std::string> inside = ui.Hovered();
    REQUIRE_FALSE(inside.empty());
    CHECK(inside.front() == "button_one");
    const auto button = std::find_if(layout.value().elements.begin(), layout.value().elements.end(),
                                     [](const UiEvaluatedElement& element) { return element.id == "button_one"; });
    REQUIRE(button != layout.value().elements.end());
    CHECK(button->clipPixels.x == doctest::Approx(60.0F));

    std::size_t rowInstances = 0;
    for (const UiEvaluatedElement& element : layout.value().elements) {
        if (element.id == "room_row") {
            REQUIRE(element.listItemIndex.has_value());
            CHECK(*element.listItemIndex == rowInstances);
            ++rowInstances;
        }
    }
    CHECK(rowInstances == 2);
}

TEST_CASE("ui_runtime: UiRuntime wraps focus and quantizes typed slider actions") {
    UiWorld ui(Document(), "screen", {100.0F, 100.0F}, UiText{});
    UiInput next{};
    next.focusNextPressed = true;
    REQUIRE(ui.Update(next, Bindings()));
    REQUIRE(ui.Update(next, Bindings()));
    CHECK_MESSAGE(ui.Focused() == "gamma_slider", "[ui-focus-wrap]");

    UiInput adjust{};
    adjust.adjustNextPressed = true;
    auto adjusted = ui.Update(adjust, Bindings());
    REQUIRE(adjusted);
    REQUIRE(adjusted.value().size() == 1);
    CHECK(adjusted.value()[0].action == "set_gamma");
    CHECK_MESSAGE(std::get<double>(adjusted.value()[0].payload) == doctest::Approx(1.05), "[ui-slider-step]");

    ui.Press(89.0F, 80.0F);
    auto maximum = ui.Update({}, Bindings());
    REQUIRE(maximum);
    REQUIRE(maximum.value().size() == 1);
    CHECK_MESSAGE(std::get<double>(maximum.value()[0].payload) == doctest::Approx(1.5), "[ui-slider-clamp]");
    CHECK(ui.HeldSlider() == "gamma_slider");

    ui.Release(89.0F, 80.0F);
    REQUIRE(ui.Update({}, Bindings()));
    CHECK(ui.HeldSlider().empty());
}

TEST_CASE("ui_runtime: UiRuntime gives cancel priority and never falls back to previews") {
    UiWorld ui(Document(), "screen", {100.0F, 100.0F}, UiText{});
    UiInput input{};
    input.cancelPressed = true;
    input.activatePressed = true;
    auto events = ui.Update(input, Bindings());
    REQUIRE(events);
    REQUIRE(events.value().size() == 1);
    CHECK_MESSAGE(events.value()[0].action == "back", "[ui-cancel-first]");

    // No binding supplied: the elements that read one are left out (never drawn from their previews), told.
    auto missing = ui.Compose({});
    REQUIRE(missing);
    auto whole = ui.Compose(Bindings());
    REQUIRE(whole);
    CHECK(whole.value().skipped.empty());
    std::vector<std::string> ids;
    for (const UiSkippedElement& skipped : missing.value().skipped) {
        ids.push_back(skipped.id);
        CHECK_MESSAGE(skipped.failure.code == UiFailureCode::MissingBinding, "[ui-no-preview-fallback] " << skipped.id);
        CHECK_FALSE(skipped.listItemIndex.has_value());
    }
    CHECK_MESSAGE((ids == std::vector<std::string>{"gamma_slider", "room_list", "outcome"}), "[ui-no-preview-fallback]");
    // Without fonts the list's rows and the outcome draw no glyphs: what is missing is the slider's background, track,
    // fill and thumb.
    CHECK_MESSAGE(missing.value().drawList.commands.size() + 4 == whole.value().drawList.commands.size(),
                  "[ui-no-preview-fallback] what they would draw is not drawn");
}

// An element of negative size is left out with its children by the layout, the composition and the update alike:
// a child that is not drawn takes no focus and fires no action.
TEST_CASE("ui_runtime: an element left out takes its children with it, in the layout, the frame and the update") {
    // The parent's width comes to 100 - 120 = -20 design units.
    const std::string text = Replace(std::string(kDocument), R"("position": [0, 0], "size_delta": [-20, -20])",
                                                           R"("position": [0, 0], "size_delta": [-120, -20])");
    UiWorld ui(text, "screen", {100.0F, 100.0F}, UiText{});
    auto layout = ui.EvaluateLayout(Bindings());
    REQUIRE(layout);
    REQUIRE_MESSAGE(layout.value().skipped.size() == 1, "[ui-skip-negative-size]");
    CHECK(layout.value().skipped.front().id == "stretch_parent");
    CHECK(layout.value().skipped.front().failure.code == UiFailureCode::RuntimeState);
    for (const UiEvaluatedElement& element : layout.value().elements) {
        CHECK_MESSAGE(element.id != "stretch_parent", "[ui-skip-negative-size]");
        CHECK_MESSAGE(element.id != "button_one", "[ui-skip-takes-children]");
    }
    auto frame = ui.Compose(Bindings());
    REQUIRE(frame);
    REQUIRE(frame.value().skipped.size() == 1);
    CHECK(frame.value().skipped.front().id == "stretch_parent");

    // button_one has the focus from default_focus; it is not drawn, so activate fires nothing.
    REQUIRE(ui.Focused() == "button_one");
    auto activated = ui.Update(Activate(), Bindings());
    REQUIRE(activated);
    CHECK_MESSAGE(activated.value().empty(), "[ui-skipped-child-no-event]");
    // The focus goes round the elements drawn only: two, the slider, two again.
    UiInput next;
    next.focusNextPressed = true;
    std::vector<std::string> visited;
    for (int step = 0; step < 3; ++step) {
        REQUIRE(ui.Update(next, Bindings()));
        visited.push_back(ui.Focused());
    }
    CHECK_MESSAGE((visited == std::vector<std::string>{"button_two", "gamma_slider", "button_two"}),
                  "[ui-skipped-child-no-focus]");
}

// An element of a list's template left out (here for a binding it reads besides the item's fields) is told once per
// item, with the item.
TEST_CASE("ui_runtime: an element of a list's template left out is told with its item") {
    const std::string text = Replace(
        std::string(kDocument), R"("text_color": { "color": "gray" })",
        R"("text_color": { "select": { "binding": "outcome", "cases": { "lose": "white", "win": "gray" } } })");
    UiWorld ui(text, "screen", {100.0F, 100.0F}, UiText{});
    UiBindingTable bindings = Bindings();
    bindings.erase("outcome");
    auto layout = ui.EvaluateLayout(bindings);
    REQUIRE(layout);
    std::vector<std::pair<std::string, std::optional<std::size_t>>> skipped;
    for (const UiSkippedElement& element : layout.value().skipped) skipped.emplace_back(element.id, element.listItemIndex);
    const std::vector<std::pair<std::string, std::optional<std::size_t>>> expected{
        {"room_row", 0U}, {"room_row", 1U}, {"outcome", std::nullopt}};
    CHECK_MESSAGE(skipped == expected, "[ui-skip-list-item]");
    bool listLaidOut = false;
    for (const UiEvaluatedElement& element : layout.value().elements) listLaidOut = listLaidOut || element.id == "room_list";
    CHECK_MESSAGE(listLaidOut, "[ui-skip-list-item] the list itself is laid out");
}

// The presentation members a document may leave out (gyo.ui reader defaults): a rect fills its parent, a fill not
// written is not drawn, an image's tint and a text colour not written are white, a placeholder colour not written is the field's text
// colour at 0.6 of its alpha. The writer does not write back what was not written.
constexpr std::string_view kSparseDocument = R"json({
  "schema": "gyo.ui",
  "version": 2,
  "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
  "fonts": { "ui": "test.font" },
  "default_font": "ui",
  "colors": { "background": "#000000FF", "gray": "#808080FF", "normal": "#202020FF" },
  "actions": [
    { "id": "go", "payload": "none" },
    { "id": "set_gamma", "payload": "number" },
    { "id": "submit", "payload": "string" }
  ],
  "bindings": [
    { "id": "gamma", "type": "number", "preview": 1.0 },
    { "id": "address", "type": "string", "preview": "" }
  ],
  "canvases": [
    {
      "id": "main",
      "backdrop_color": "background",
      "focus_order": [],
      "children": [
        { "type": "panel", "id": "plain" },
        { "type": "image", "id": "picture", "texture_asset": "tex" },
        { "type": "text", "id": "title", "text": { "literal": "AB" } },
        { "type": "button", "id": "go_button", "rect": { "size_delta": [-80, -80] }, "text": { "literal": "" }, "action": "go" },
        {
          "type": "horizontal_slider", "id": "gamma_slider", "text": { "literal": "" }, "action": "set_gamma",
          "binding": "gamma", "minimum": 0.5, "maximum": 1.5, "step": 0.1,
          "value_format": { "decimals": 0, "show_plus": false }
        },
        {
          "type": "text_field", "id": "field", "text_color": { "color": "gray" }, "action": "submit",
          "background": { "normal": "normal" }, "binding": "address", "max_length": 8, "placeholder": "ab"
        }
      ]
    }
  ]
})json";

TEST_CASE("ui_runtime: a document that leaves presentation members out reads with their defaults") {
    auto parsed = UiDocumentCodec::Parse(kSparseDocument, "sparse");
    REQUIRE_MESSAGE(parsed, "[ui-reader-defaults] " << (parsed ? std::string() : parsed.error().message + " at " +
                                                                                    parsed.error().jsonPointer));
    const UiDocument& document = parsed.value();
    const std::vector<UiElement>& children = document.canvases[0].children;
    const UiRectTransform& rect = children[2].rect;
    CHECK_MESSAGE((rect.anchorMin.x == 0.0F && rect.anchorMin.y == 0.0F && rect.anchorMax.x == 1.0F &&
                   rect.anchorMax.y == 1.0F && rect.pivot.x == 0.5F && rect.pivot.y == 0.5F && rect.position.x == 0.0F &&
                   rect.position.y == 0.0F && rect.sizeDelta.x == 0.0F && rect.sizeDelta.y == 0.0F),
                  "[ui-rect-default-fills]");
    // A rect written in part keeps the defaults for the rest.
    CHECK_MESSAGE((children[3].rect.sizeDelta.x == -80.0F && children[3].rect.anchorMax.x == 1.0F &&
                   children[3].rect.pivot.y == 0.5F),
                  "[ui-rect-default-fills] in part");
    CHECK_FALSE(children[0].color.has_value());
    CHECK_FALSE(children[2].textStyle.color.has_value());
    CHECK_FALSE(children[3].background.normal.has_value());
    CHECK_FALSE(children[5].placeholderColor.has_value());

    UiWorld ui(std::make_shared<const UiDocument>(document), "main", {100.0F, 100.0F},
               GYO::Test::UiSupport::TextWithFont());
    const UiBindingTable bindings{{"gamma", 1.0}, {"address", std::string()}};
    auto frame = ui.Compose(bindings);
    REQUIRE(frame);
    REQUIRE(frame.value().skipped.empty());
    // The backdrop and the field's background; the panel, the button's and the slider's fills are not written, so not
    // drawn.
    CHECK_MESSAGE(GYO::Test::UiSupport::All<UiQuadDraw>(frame.value().drawList).size() == 2,
                  "[ui-fill-unwritten-not-drawn]");
    // The image is drawn as its texture is: its tint, not written, is white.
    const std::vector<UiImageDraw> images = GYO::Test::UiSupport::All<UiImageDraw>(frame.value().drawList);
    REQUIRE_MESSAGE(images.size() == 1, "[ui-image-tint-default-white] the image is drawn");
    CHECK_MESSAGE((images[0].tint == UiColor{1.0F, 1.0F, 1.0F, 1.0F}), "[ui-image-tint-default-white]");
    // The title and the slider's value ("1") are white; the field's placeholder is the field's gray at 0.6 of its alpha.
    UiColor placeholder = document.colors.at("gray");
    placeholder.alpha *= 0.6F;
    std::size_t white = 0;
    std::size_t faded = 0;
    for (const UiGlyphDraw& glyph : GYO::Test::UiSupport::All<UiGlyphDraw>(frame.value().drawList)) {
        if (glyph.color == UiColor{1.0F, 1.0F, 1.0F, 1.0F}) ++white;
        if (glyph.color == placeholder) ++faded;
    }
    CHECK_MESSAGE(white == 3, "[ui-text-color-default-white] " << white);
    CHECK_MESSAGE(faded == 2, "[ui-placeholder-color-default] " << faded);

    // Written back: what was not written is not written; the rect is written whole.
    auto serialized = UiDocumentCodec::Serialize(document);
    REQUIRE(serialized);
    // (The document's colors have no white: a white written back would name a colour it does not have.)
    for (const char* key : {"white", "\"tint\"", "\"track_color\"", "\"placeholder_color\"", "\"normal\": \"\""}) {
        CHECK_MESSAGE(serialized.value().find(key) == std::string::npos, "[ui-unwritten-not-written] " << key);
    }
    auto again = UiDocumentCodec::Parse(serialized.value(), "again");
    REQUIRE_MESSAGE(again, "[ui-unwritten-not-written] " << (again ? std::string() : again.error().message));
    CHECK_FALSE(again.value().canvases[0].children[0].color.has_value());
    CHECK_FALSE(again.value().canvases[0].children[2].textStyle.color.has_value());
    CHECK(again.value().canvases[0].children[3].rect.sizeDelta.x == -80.0F);
    CHECK(UiDocumentCodec::Serialize(again.value()).value() == serialized.value());

    // Written, still checked: a fill that names a colour the document does not have is refused.
    const std::string named = Replace(std::string(kSparseDocument), R"({ "type": "panel", "id": "plain" })",
                                      R"({ "type": "panel", "id": "plain", "color": { "color": "nope" } })");
    auto refused = UiDocumentCodec::Parse(named, "named");
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == UiFailureCode::MissingReference);
    CHECK(refused.error().jsonPointer == "/canvases/0/children/0/color");
    // A colour name written empty is refused: colors has no empty name, so validation refuses it like any name not there.
    for (const auto& [from, to, pointer] :
         {std::tuple{R"("background": { "normal": "normal" })", R"("background": { "normal": "" })",
                     "/canvases/0/children/5/background/normal"},
          std::tuple{R"("action": "set_gamma",)", R"("action": "set_gamma", "thumb_color": "",)",
                     "/canvases/0/children/4/thumb_color"},
          std::tuple{R"("placeholder": "ab")", R"("placeholder": "ab", "placeholder_color": "")",
                     "/canvases/0/children/5/placeholder_color"}}) {
        auto empty = UiDocumentCodec::Parse(Replace(std::string(kSparseDocument), from, to), "empty");
        CHECK_MESSAGE(!empty, "[ui-color-name-empty-refused] " << pointer);
        if (!empty) CHECK((empty.error().code == UiFailureCode::MissingReference && empty.error().jsonPointer == pointer));
    }
}

TEST_CASE("ui_runtime: a background state left empty is the state before it, drawn and written alike") {
    auto parsed = UiDocumentCodec::Parse(kDocument, "states");
    REQUIRE(parsed);
    UiDocument built = parsed.value();
    // Built by a program: button_one (the default focus) has its normal colour only.
    UiElement& one = built.canvases[0].children[0].children[0];
    REQUIRE(one.id == "button_one");
    one.background.focused.reset();
    one.background.pressed.reset();
    const UiColor normal = built.colors.at("normal");
    const auto normalFills = [&](const UiDocument& document) {
        UiWorld ui(std::make_shared<const UiDocument>(document), "screen", {100.0F, 100.0F}, UiText{});
        auto frame = ui.Compose(Bindings());
        REQUIRE(frame);
        std::size_t count = 0;
        for (const UiQuadDraw& quad : GYO::Test::UiSupport::All<UiQuadDraw>(frame.value().drawList)) {
            count += quad.color == normal ? 1U : 0U;
        }
        return count;
    };
    // The same button with its focused and pressed colours written as its normal one.
    UiDocument written = built;
    written.canvases[0].children[0].children[0].background.focused = UiColorSource{.color = "normal"};
    written.canvases[0].children[0].children[0].background.pressed = UiColorSource{.color = "normal"};
    const std::size_t expected = normalFills(written);
    // button_one has the focus: not written, its focused colour is its normal one.
    CHECK_MESSAGE(normalFills(built) == expected, "[ui-state-color-falls-back] focused, not written: the normal colour");
    auto serialized = UiDocumentCodec::Serialize(built);
    REQUIRE(serialized);
    auto again = UiDocumentCodec::Parse(serialized.value(), "again");
    REQUIRE(again);
    CHECK_MESSAGE(normalFills(again.value()) == expected, "[ui-state-color-falls-back] written and read again, drawn alike");
}

TEST_CASE("ui_runtime: from an element the focus order does not list, the next is the first and the previous the last") {
    const std::string text = Replace(std::string(kDocument), R"("focus_order": ["button_one", "button_two", "gamma_slider"])",
                                     R"("focus_order": ["button_one", "gamma_slider"])");
    for (const bool forward : {true, false}) {
        CAPTURE(forward);
        UiWorld ui(text, "screen", {100.0F, 100.0F}, UiText{});
        // The pointer focuses button_two, which the order does not list.
        ui.Press(80.0F, 15.0F);
        REQUIRE(ui.Update({}, Bindings()));
        REQUIRE(ui.Focused() == "button_two");
        ui.Release(80.0F, 15.0F);
        REQUIRE(ui.Update({}, Bindings()));
        UiInput step{};
        step.focusNextPressed = forward;
        step.focusPreviousPressed = !forward;
        REQUIRE(ui.Update(step, Bindings()));
        CHECK_MESSAGE(ui.Focused() == (forward ? "button_one" : "gamma_slider"),
                      "[ui-focus-from-unlisted] " << ui.Focused());
    }
}

TEST_CASE("ui_runtime: an expanded canvas has fit's scale and reaches the viewport's edges") {
    const UiDesignCanvas fitted{.size = {1280.0F, 720.0F}, .scaleMode = UiScaleMode::Fit};
    const UiDesignCanvas expanded{.size = {1280.0F, 720.0F}, .scaleMode = UiScaleMode::Expand};
    struct Case final {
        const char* shape;
        UiViewport viewport;
        Math::Vec2 size;
    };
    // The axis that sets the scale is the design size, exactly; the other is longer.
    for (const Case& each : {Case{"16:10", {3072.0F, 1920.0F}, {1280.0F, 800.0F}},
                             Case{"21:9", {3440.0F, 1440.0F}, {1720.0F, 720.0F}},
                             Case{"portrait", {1080.0F, 1920.0F}, {1280.0F, 1920.0F * 1280.0F / 1080.0F}}}) {
        INFO(each.shape);
        const UiCanvasFit fit = FitDesignCanvas(expanded, each.viewport);
        CHECK_MESSAGE(fit.scale == FitDesignCanvas(fitted, each.viewport).scale, "[ui-expand-fit] the scale is fit's");
        CHECK_MESSAGE((fit.offset.x == 0.0F && fit.offset.y == 0.0F), "[ui-expand-fit] no empty bar");
        CHECK_MESSAGE(fit.size.x == doctest::Approx(each.size.x), "[ui-expand-fit] " << fit.size.x);
        CHECK_MESSAGE(fit.size.y == doctest::Approx(each.size.y), "[ui-expand-fit] " << fit.size.y);
        CHECK_MESSAGE((fit.size.x == 1280.0F || fit.size.y == 720.0F), "[ui-expand-fit] the tight axis is the design's");
    }
    // A viewport of the design's shape: the two modes are the same fit.
    for (const UiViewport viewport : {UiViewport{1280.0F, 720.0F}, UiViewport{1600.0F, 900.0F}, UiViewport{1920.0F, 1080.0F},
                                      UiViewport{2560.0F, 1440.0F}}) {
        INFO(viewport.width);
        const UiCanvasFit fit = FitDesignCanvas(fitted, viewport);
        const UiCanvasFit expand = FitDesignCanvas(expanded, viewport);
        CHECK_MESSAGE(expand.scale == fit.scale, "[ui-expand-fit] of the design's shape");
        CHECK_MESSAGE((expand.offset.x == fit.offset.x && expand.offset.y == fit.offset.y), "[ui-expand-fit] of the design's shape");
        CHECK_MESSAGE((expand.size.x == fit.size.x && expand.size.y == fit.size.y), "[ui-expand-fit] of the design's shape");
    }
}

TEST_CASE("ui_runtime: on an expanded canvas anchors reach the viewport's edges, and a full rect fills it") {
    // 10 x 10 panels in the four corners and one over the whole canvas.
    const std::string expand = R"json({
  "schema": "gyo.ui", "version": 7,
  "design_canvas": {"size": [200, 100], "scale_mode": "expand"},
  "fonts": {"ui": "test.font"}, "default_font": "ui", "colors": {"bg": "#00000000", "n": "#202020FF"},
  "actions": [], "bindings": [],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "panel", "id": "all", "color": {"color": "n"}},
      {"type": "panel", "id": "top_left", "color": {"color": "n"},
       "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [10, 10]}},
      {"type": "panel", "id": "top_right", "color": {"color": "n"},
       "rect": {"anchor_min": [1, 0], "anchor_max": [1, 0], "pivot": [1, 0], "position": [0, 0], "size_delta": [10, 10]}},
      {"type": "panel", "id": "bottom_left", "color": {"color": "n"},
       "rect": {"anchor_min": [0, 1], "anchor_max": [0, 1], "pivot": [0, 1], "position": [0, 0], "size_delta": [10, 10]}},
      {"type": "panel", "id": "bottom_right", "color": {"color": "n"},
       "rect": {"anchor_min": [1, 1], "anchor_max": [1, 1], "pivot": [1, 1], "position": [0, 0], "size_delta": [10, 10]}}
    ]
  }]
})json";
    struct Placed final {
        const char* id;
        Math::Rect bounds;
    };
    const auto check = [](const std::string& json, const std::vector<Placed>& expected) {
        UiWorld ui(json, "main", {400.0F, 300.0F}, GYO::Test::UiSupport::TextWithFont());
        auto layout = ui.EvaluateLayout({});
        REQUIRE(layout);
        REQUIRE(layout.value().elements.size() == expected.size());
        for (std::size_t i = 0; i < expected.size(); ++i) {
            const UiEvaluatedElement& element = layout.value().elements[i];
            const Math::Rect& bounds = expected[i].bounds;
            REQUIRE(element.id == expected[i].id);
            const auto same = [&bounds](const Math::Rect& rect) {
                return rect.x == bounds.x && rect.y == bounds.y && rect.width == bounds.width && rect.height == bounds.height;
            };
            // Whole: no edge of the canvas cuts it.
            CHECK_MESSAGE(same(element.boundsPixels), "[ui-expand-anchors] " << element.id << " at " << element.boundsPixels.x
                                                                             << "," << element.boundsPixels.y);
            CHECK_MESSAGE(same(element.clipPixels), "[ui-expand-anchors] " << element.id << " is clipped");
        }
    };
    // 400 x 300 at scale 2: the canvas is 200 x 150.
    check(expand, {{"all", {0.0F, 0.0F, 400.0F, 300.0F}},
                   {"top_left", {0.0F, 0.0F, 20.0F, 20.0F}},
                   {"top_right", {380.0F, 0.0F, 20.0F, 20.0F}},
                   {"bottom_left", {0.0F, 280.0F, 20.0F, 20.0F}},
                   {"bottom_right", {380.0F, 280.0F, 20.0F, 20.0F}}});
    // The same document fitted stops at the design's shape, 50 pixels from the top and the bottom.
    check(Replace(expand, R"("scale_mode": "expand")", R"("scale_mode": "fit")"),
          {{"all", {0.0F, 50.0F, 400.0F, 200.0F}},
           {"top_left", {0.0F, 50.0F, 20.0F, 20.0F}},
           {"top_right", {380.0F, 50.0F, 20.0F, 20.0F}},
           {"bottom_left", {0.0F, 230.0F, 20.0F, 20.0F}},
           {"bottom_right", {380.0F, 230.0F, 20.0F, 20.0F}}});
}

TEST_CASE("ui_runtime: ToCanvasPoint takes a pointer's logical pixels to the design units of its root's canvas") {
    auto document = std::make_shared<UiDocument>();
    document->designCanvas = {.size = {1280.0F, 720.0F}, .scaleMode = UiScaleMode::Fit};
    UiRootState state;
    state.scaleFactor = 2.0F;
    state.viewport = {2560.0F, 1080.0F};
    CHECK_MESSAGE(!CanvasFitOf(state).has_value(), "[ui-canvas-point] no document");
    CHECK_MESSAGE(!ToCanvasPoint(state, {}).has_value(), "[ui-canvas-point] no document");
    state.spawnedDocument = document;

    const auto check = [&state](const Math::Vec2 logical, const Math::Vec2 expected) {
        const std::optional<Math::Vec2> point = ToCanvasPoint(state, logical);
        REQUIRE(point.has_value());
        CHECK_MESSAGE(point->x == doctest::Approx(expected.x), "[ui-canvas-point] x " << point->x);
        CHECK_MESSAGE(point->y == doctest::Approx(expected.y), "[ui-canvas-point] y " << point->y);
    };
    // Twice the logical pixels; the canvas at 1.5, 320 pixels in from the left.
    check({160.0F, 0.0F}, {0.0F, 0.0F});
    check({640.0F, 270.0F}, {640.0F, 360.0F});
    // The viewport's own place on the target is taken off.
    state.viewportPosition = {100.0F, 60.0F};
    check({210.0F, 30.0F}, {0.0F, 0.0F});

    // Expanded: the canvas starts at the viewport's corner and is as wide as it.
    document->designCanvas.scaleMode = UiScaleMode::Expand;
    check({50.0F, 30.0F}, {0.0F, 0.0F});
    check({1330.0F, 570.0F}, {2560.0F / 1.5F, 720.0F});
    const std::optional<UiCanvasFit> fit = CanvasFitOf(state);
    REQUIRE(fit.has_value());
    CHECK_MESSAGE(fit->size.x == doctest::Approx(2560.0F / 1.5F), "[ui-canvas-point] " << fit->size.x);

    state.viewport = {};
    CHECK_MESSAGE(!CanvasFitOf(state).has_value(), "[ui-canvas-point] no viewport");
    CHECK_MESSAGE(!ToCanvasPoint(state, {}).has_value(), "[ui-canvas-point] no viewport");
}

} // namespace GYO::Test::Ui

TEST_CASE("ui_runtime: shared UI layout rules: canvas fit, half-open containment and text alignment") {
    using namespace GYO::Engine::Ui;
    // Pillarbox: the height limits the scale and the canvas is centred.
    const UiCanvasFit fit = FitDesignCanvas({.size = {1920.0F, 1080.0F}}, {1000.0F, 1000.0F});
    CHECK(fit.scale == 1000.0F / 1920.0F);
    CHECK(fit.offset.x == (1000.0F - 1920.0F * fit.scale) * 0.5F);
    CHECK(fit.offset.y == (1000.0F - 1080.0F * fit.scale) * 0.5F);
    CHECK_MESSAGE((fit.size.x == 1920.0F && fit.size.y == 1080.0F), "[ui-expand-fit] fitted, the canvas is the design size");

    const GYO::Engine::Math::Rect rect{10.0F, 20.0F, 30.0F, 40.0F};
    CHECK(ContainsUiPoint(rect, {10.0F, 20.0F}));
    // The one hit test (picking's UI backend uses it): half-open, the right and bottom edges excluded.
    CHECK_FALSE_MESSAGE(ContainsUiPoint(rect, {40.0F, 30.0F}), "[ui-half-open] right edge excluded");
    CHECK_FALSE_MESSAGE(ContainsUiPoint(rect, {20.0F, 60.0F}), "[ui-half-open] bottom edge excluded");
    CHECK_FALSE(ContainsUiPoint({5.0F, 5.0F, 0.0F, 10.0F}, {5.0F, 6.0F}));  // empty never hit

    const GYO::Engine::Math::Rect bounds{100.0F, 50.0F, 200.0F, 80.0F};
    const GYO::Engine::Math::Vec2 extent{40.0F, 10.0F};
    const auto topLeft = AlignUiText(bounds, extent, UiHorizontalAlign::Left, UiVerticalAlign::Top);
    CHECK(topLeft.x == 100.0F);
    CHECK(topLeft.y == 50.0F);
    const auto centred = AlignUiText(bounds, extent, UiHorizontalAlign::Center, UiVerticalAlign::Center);
    CHECK(centred.x == 180.0F);
    CHECK(centred.y == 85.0F);
    const auto far = AlignUiText(bounds, extent, UiHorizontalAlign::Right, UiVerticalAlign::Bottom);
    CHECK(far.x == 260.0F);
    CHECK(far.y == 120.0F);
}

// ---- master's exact layout (UiLayoutGolden.hpp): the layout and the quad and image draws bit for bit. Text rows are
// master's text draw commands; here text becomes glyphs, checked above, so they are left out of the comparison.

namespace {

namespace LG = GYO::Test::Ui::LayoutGolden;

template <class Rect>
LG::Bits4 RectBits(const Rect& rect) noexcept {
    return {std::bit_cast<std::uint32_t>(rect.x), std::bit_cast<std::uint32_t>(rect.y),
            std::bit_cast<std::uint32_t>(rect.width), std::bit_cast<std::uint32_t>(rect.height)};
}

void CheckColor(const GYO::Engine::Ui::UiColor& actual, std::string_view expectedHex) {
    auto expected = GYO::Engine::Ui::DecodeSrgbHexColor(expectedHex);
    REQUIRE(expected);
    CHECK(std::bit_cast<std::uint32_t>(actual.red) == std::bit_cast<std::uint32_t>(expected.value().red));
    CHECK(std::bit_cast<std::uint32_t>(actual.green) == std::bit_cast<std::uint32_t>(expected.value().green));
    CHECK(std::bit_cast<std::uint32_t>(actual.blue) == std::bit_cast<std::uint32_t>(expected.value().blue));
    CHECK(std::bit_cast<std::uint32_t>(actual.alpha) == std::bit_cast<std::uint32_t>(expected.value().alpha));
}

std::string Contract(const char* name) {
    return GYO::Test::UiSupport::ReadFile((std::string(GYO_UI_TEST_CONTRACT_DIR) + "/" + name).c_str());
}

void CheckGolden(const std::string& document, std::string_view canvas, GYO::Engine::Ui::UiViewport viewport,
                 std::span<const LG::LayoutRow> layoutRows, std::span<const LG::DrawRow> drawRows) {
    using namespace GYO::Engine::Ui;
    GYO::Test::UiSupport::UiWorld ui(document, canvas, viewport, UiText{});
    const UiBindingTable previews = PreviewBindings(*GYO::Test::UiSupport::Parse(document));
    auto layout = ui.EvaluateLayout(previews);
    REQUIRE(layout);
    CHECK(layout.value().skipped.empty());
    REQUIRE(layout.value().elements.size() == layoutRows.size());
    for (std::size_t i = 0; i < layoutRows.size(); ++i) {
        CAPTURE(i);
        const UiEvaluatedElement& actual = layout.value().elements[i];
        CHECK(actual.id == layoutRows[i].id);
        CHECK(actual.drawOrder == layoutRows[i].drawOrder);
        CHECK(actual.listItemIndex.value_or(LG::kNoItem) == layoutRows[i].listItemIndex);
        CHECK_MESSAGE(RectBits(actual.boundsPixels) == layoutRows[i].boundsPixels, "[ui-master-layout]");
        CHECK(RectBits(actual.clipPixels) == layoutRows[i].clipPixels);
    }
    auto composed = ui.Compose(previews);
    REQUIRE(composed);
    std::vector<const LG::DrawRow*> expected;
    for (const LG::DrawRow& row : drawRows) {
        if (row.kind != LG::DrawKind::Text) expected.push_back(&row);
    }
    const auto& commands = composed.value().drawList.commands;
    REQUIRE(commands.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CAPTURE(i);
        const LG::DrawRow& row = *expected[i];
        if (row.kind == LG::DrawKind::Quad) {
            const auto* quad = std::get_if<UiQuadDraw>(&commands[i]);
            REQUIRE(quad != nullptr);
            CHECK_MESSAGE(RectBits(quad->rect) == row.rect, "[ui-master-draws]");
            CHECK(RectBits(quad->clip) == row.clipPixels);
            CheckColor(quad->color, row.colorHex);
        } else {
            const auto* image = std::get_if<UiImageDraw>(&commands[i]);
            REQUIRE(image != nullptr);
            CHECK(RectBits(image->rect) == row.rect);
            CHECK(RectBits(image->clip) == row.clipPixels);
            CHECK(RectBits(image->sourceUv) == row.sourceUv);
            CHECK(image->textureAsset == row.text);
            CheckColor(image->tint, row.colorHex);
        }
    }
}

} // namespace

TEST_CASE("ui_runtime: the layout and the quad and image draws match master's geometry bit for bit") {
    const std::string document = Contract("document_v1.json");
    const std::string golden = Contract("golden_v1.json");
    CheckGolden(document, "screen", {200.0F, 100.0F}, LG::kTestDocument200x100Layout, LG::kTestDocument200x100Draws);
    CheckGolden(document, "screen", {1920.0F, 1080.0F}, LG::kTestDocument1920x1080Layout, LG::kTestDocument1920x1080Draws);
    CheckGolden(document, "screen", {1000.0F, 333.0F}, LG::kTestDocument1000x333Layout, LG::kTestDocument1000x333Draws);
    CheckGolden(golden, "main", {200.0F, 100.0F}, LG::kGolden200x100Layout, LG::kGolden200x100Draws);
    CheckGolden(golden, "main", {1920.0F, 1080.0F}, LG::kGolden1920x1080Layout, LG::kGolden1920x1080Draws);
    CheckGolden(golden, "main", {1000.0F, 333.0F}, LG::kGolden1000x333Layout, LG::kGolden1000x333Draws);
}

TEST_CASE("ui_runtime: the focus wraps round the focus order both ways") {
    GYO::Test::UiSupport::UiWorld ui(Contract("document_v1.json"), "screen", {100.0F, 100.0F},
                                     GYO::Engine::Ui::UiText{});
    GYO::Engine::Ui::UiInput previous;
    previous.focusPreviousPressed = true;
    REQUIRE(ui.Update(previous, GYO::Test::Ui::Bindings()));
    CHECK_MESSAGE(ui.Focused() == "gamma_slider", "[ui-focus-wrap] back from the first");
    GYO::Engine::Ui::UiInput next;
    next.focusNextPressed = true;
    REQUIRE(ui.Update(next, GYO::Test::Ui::Bindings()));
    CHECK_MESSAGE(ui.Focused() == "button_one", "[ui-focus-wrap] on from the last");
}

// An editor's preview (each binding at its preview value, Ui::PreviewBindings; declaration 3.8: a small World with the
// preview values, as Godot's editor instances real nodes) leaves out the elements that read a binding without one.
TEST_CASE("ui_runtime: an editor's preview leaves out the elements that read a binding without a preview") {
    const std::string text = GYO::Test::UiSupport::Replace(Contract("document_v1.json"),
                                                           R"({ "id": "gamma", "type": "number", "preview": 1.0 })",
                                                           R"({ "id": "gamma", "type": "number" })");
    const auto document = GYO::Test::UiSupport::Parse(text);
    GYO::Test::UiSupport::UiWorld ui(document, document->canvases[0].id, {200.0F, 100.0F}, GYO::Engine::Ui::UiText{});
    auto preview = ui.Compose(GYO::Engine::Ui::PreviewBindings(*document));
    REQUIRE(preview);
    REQUIRE_MESSAGE(preview.value().skipped.size() == 1, "[ui-preview-absent-skipped]");
    CHECK(preview.value().skipped.front().id == "gamma_slider");
    CHECK(preview.value().skipped.front().failure.code == GYO::Engine::Ui::UiFailureCode::MissingBinding);
    auto layout = ui.Laid();
    REQUIRE(layout);
    REQUIRE(layout.value().skipped.size() == 1);
    CHECK(layout.value().skipped.front().id == "gamma_slider");
}
