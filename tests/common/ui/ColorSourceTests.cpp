// Colours read at run time (docs/architecture/target/v2/ui.zh-Hant.md, section 4.5; UI-17): a colour an element names
// read from a binding or its row's list item field, or selected by its row's boolean field (as a text is), through
// world_ui's layout System into the frame drawn. Tags "[ui-v8-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"

namespace GYO::Test::Ui {
using namespace GYO::Engine::Ui;
namespace Math = GYO::Engine::Math;
using GYO::Test::UiSupport::All;
using GYO::Test::UiSupport::UiWorld;
namespace {

// In a 100 by 100 viewport the design units are pixels.
constexpr std::string_view kDocument = R"json({
  "schema": "gyo.ui",
  "version": 8,
  "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
  "fonts": { "ui": "test.font" },
  "default_font": "ui",
  "colors": {
    "background": "#000000FF",
    "white": "#FFFFFFFF",
    "accent": "#E08020FF",
    "gray": "#808080FF",
    "pressed": "#C06000FF"
  },
  "actions": [
    { "id": "go", "payload": "none" },
    { "id": "set", "payload": "number" },
    { "id": "rename", "payload": "string" }
  ],
  "bindings": [
    { "id": "tint", "type": "color", "preview": "#FF0000" },
    { "id": "flag", "type": "boolean" },
    { "id": "amount", "type": "number" },
    { "id": "label", "type": "string" },
    { "id": "rows", "type": "list<object>", "item_fields": { "tint": "color", "on": "boolean" } }
  ],
  "canvases": [
    {
      "id": "main",
      "backdrop_color": "background",
      "focus_order": ["go", "volume", "name"],
      "children": [
        {
          "type": "panel", "id": "swatch", "color": { "binding": "tint" },
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [10, 10] }
        },
        {
          "type": "image", "id": "icon", "texture_asset": "icons", "tint": { "binding": "tint" },
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 10], "size_delta": [10, 10] }
        },
        {
          "type": "text", "id": "caption", "text": { "literal": "AB" }, "text_color": { "binding": "tint" },
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 20], "size_delta": [40, 12] }
        },
        {
          "type": "fixed_step_list", "id": "rows", "binding": "rows", "max_items": 3, "item_step": [0, 10],
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [50, 0], "size_delta": [40, 10] },
          "template": [
            {
              "type": "panel", "id": "row", "color": { "item_field": "tint" },
              "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [20, 10] }
            },
            {
              "type": "panel", "id": "mark",
              "color": { "select": { "item_field": "on", "cases": { "false": "white", "true": "accent" } } },
              "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [20, 0], "size_delta": [20, 10] }
            }
          ]
        },
        {
          "type": "button", "id": "go", "text": { "literal": "" }, "action": "go",
          "background": { "normal": { "binding": "tint" }, "pressed": "pressed" },
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 40], "size_delta": [30, 10] }
        },
        {
          "type": "horizontal_slider", "id": "volume", "text": { "literal": "" }, "action": "set", "binding": "amount",
          "minimum": 0, "maximum": 1, "step": 0.1, "value_format": { "decimals": 0, "show_plus": false },
          "track_color": { "binding": "tint" },
          "fill_color": { "select": { "binding": "flag", "cases": { "false": "gray", "true": "accent" } } },
          "thumb_color": "white",
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 60], "size_delta": [60, 10] }
        },
        {
          "type": "text_field", "id": "name", "action": "rename", "binding": "label", "max_length": 4,
          "placeholder": "AB", "placeholder_color": { "binding": "tint" },
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 80], "size_delta": [60, 12] }
        }
      ]
    }
  ]
})json";

constexpr UiColor kRed{1.0F, 0.0F, 0.0F, 1.0F};
constexpr UiColor kGreen{0.0F, 1.0F, 0.0F, 1.0F};
constexpr UiColor kBlue{0.0F, 0.0F, 1.0F, 0.5F};

[[nodiscard]] UiListItem Row(const UiColor tint, const bool on) {
    return UiListItem{{{"tint", UiScalarValue{tint}}, {"on", UiScalarValue{on}}}};
}

[[nodiscard]] UiBindingTable Bindings(const UiColor tint, const bool flag = true) {
    return {{"tint", tint},
            {"flag", flag},
            {"amount", 0.5},
            {"label", std::string{}},
            {"rows", UiList{{Row(kRed, true), Row(kGreen, false), Row(kBlue, false)}}}};
}

[[nodiscard]] UiColor Named(const std::string_view name) {
    auto parsed = UiDocumentCodec::Parse(kDocument, "colours");
    REQUIRE(parsed);
    return parsed.value().colors.at(std::string(name));
}

// The colours of the quads drawn exactly over rect, in the draw list's order.
[[nodiscard]] std::vector<UiColor> QuadsAt(const UiFrame& frame, const Math::Rect rect) {
    std::vector<UiColor> colors;
    for (const UiQuadDraw& quad : All<UiQuadDraw>(frame.drawList)) {
        if (quad.rect.x == rect.x && quad.rect.y == rect.y && quad.rect.width == rect.width &&
            quad.rect.height == rect.height) {
            colors.push_back(quad.color);
        }
    }
    return colors;
}

// The colours of the glyphs drawn inside rect.
[[nodiscard]] std::vector<UiColor> GlyphColorsIn(const UiFrame& frame, const Math::Rect rect) {
    std::vector<UiColor> colors;
    for (const UiGlyphDraw& glyph : All<UiGlyphDraw>(frame.drawList)) {
        if (glyph.rect.x >= rect.x && glyph.rect.y >= rect.y && glyph.rect.x < rect.x + rect.width &&
            glyph.rect.y < rect.y + rect.height) {
            colors.push_back(glyph.color);
        }
    }
    return colors;
}

// How many glyphs are drawn inside rect.
[[nodiscard]] std::size_t GlyphCountIn(const UiFrame& frame, const Math::Rect rect) {
    return GlyphColorsIn(frame, rect).size();
}

[[nodiscard]] bool AllAre(const std::vector<UiColor>& colors, const UiColor color) {
    return !colors.empty() && std::all_of(colors.begin(), colors.end(), [&](const UiColor& c) { return c == color; });
}

// What one frame drew with bindings, and the bounds of each element (a list's rows by their item).
struct Drawn final {
    UiFrame frame;
    UiLayout layout;

    [[nodiscard]] Math::Rect Bounds(const std::string_view id, const std::size_t item = 0) const {
        for (const UiEvaluatedElement& element : layout.elements) {
            if (element.id == id && element.listItemIndex.value_or(0) == item) return element.boundsPixels;
        }
        FAIL("no element " << id);
        return {};
    }
};

[[nodiscard]] Drawn Draw(UiWorld& ui, const UiBindingTable& bindings) {
    auto frame = ui.Compose(bindings);
    REQUIRE_MESSAGE(frame, (frame ? std::string() : frame.error().message));
    auto layout = ui.Laid();
    REQUIRE(layout);
    return {std::move(frame).value(), std::move(layout).value()};
}

} // namespace

TEST_CASE("ui_runtime: a colour read from a binding is drawn as the binding holds it, frame by frame") {
    UiWorld ui(kDocument, "main", {100.0F, 100.0F}, GYO::Test::UiSupport::TextWithFont());
    for (const UiColor tint : {kRed, kGreen}) {
        const Drawn drawn = Draw(ui, Bindings(tint));
        const std::vector<UiColor> swatch = QuadsAt(drawn.frame, drawn.Bounds("swatch"));
        CHECK_MESSAGE(swatch == std::vector<UiColor>{tint}, "[ui-v8-value-drawn] a panel's colour");
        const std::vector<UiImageDraw> images = All<UiImageDraw>(drawn.frame.drawList);
        REQUIRE(images.size() == 1U);
        CHECK_MESSAGE(images[0].tint == tint, "[ui-v8-value-drawn] an image's tint");
        CHECK_MESSAGE(AllAre(GlyphColorsIn(drawn.frame, drawn.Bounds("caption")), tint),
                      "[ui-v8-value-drawn] a text's colour");
        CHECK_MESSAGE(QuadsAt(drawn.frame, drawn.Bounds("go")) == std::vector<UiColor>{tint},
                      "[ui-v8-value-drawn] a button's background");
        CHECK_MESSAGE(AllAre(GlyphColorsIn(drawn.frame, drawn.Bounds("name")), tint),
                      "[ui-v8-value-drawn] a placeholder's colour");
    }

    // The slider: its track read from the binding, its fill selected by flag, its thumb named.
    for (const bool flag : {true, false}) {
        const Drawn drawn = Draw(ui, Bindings(kGreen, flag));
        const Math::Rect bounds = drawn.Bounds("volume");
        std::vector<UiColor> inside;
        for (const UiQuadDraw& quad : All<UiQuadDraw>(drawn.frame.drawList)) {
            if (quad.rect.y >= bounds.y && quad.rect.y < bounds.y + bounds.height && quad.rect.width < bounds.width) {
                inside.push_back(quad.color);
            }
        }
        // Track, fill, thumb.
        REQUIRE(inside.size() == 3U);
        CHECK_MESSAGE(inside[0] == kGreen, "[ui-v8-value-drawn] a slider's track");
        CHECK_MESSAGE(inside[1] == Named(flag ? "accent" : "gray"), "[ui-v8-select-drawn] a slider's fill");
        CHECK_MESSAGE(inside[2] == Named("white"), "a thumb named as before");
    }

    // The root shows the document again: its elements are spawned again and read the bindings as they are.
    ui.Show(kDocument);
    const Drawn again = Draw(ui, Bindings(kBlue));
    CHECK_MESSAGE(QuadsAt(again.frame, again.Bounds("swatch")) == std::vector<UiColor>{kBlue},
                  "[ui-v8-value-drawn] after the document is shown again");
}

TEST_CASE("ui_runtime: each row of a list reads its own colour and is selected by its own field") {
    UiWorld ui(kDocument, "main", {100.0F, 100.0F}, GYO::Test::UiSupport::TextWithFont());
    const Drawn drawn = Draw(ui, Bindings(kRed));
    const std::vector<UiColor> rows{kRed, kGreen, kBlue};
    const std::vector<bool> on{true, false, false};
    for (std::size_t item = 0; item < rows.size(); ++item) {
        CHECK_MESSAGE(QuadsAt(drawn.frame, drawn.Bounds("row", item)) == std::vector<UiColor>{rows[item]},
                      "[ui-v8-item-field-drawn] row " << item);
        CHECK_MESSAGE(QuadsAt(drawn.frame, drawn.Bounds("mark", item)) ==
                          std::vector<UiColor>{Named(on[item] ? "accent" : "white")},
                      "[ui-v8-select-by-item-field] row " << item);
    }
}

TEST_CASE("ui_runtime: each row of a list selects its own text by its own field") {
    constexpr std::string_view kRows = R"json({
  "schema": "gyo.ui",
  "version": 8,
  "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
  "fonts": { "ui": "test.font" },
  "default_font": "ui",
  "colors": { "background": "#000000FF" },
  "actions": [],
  "bindings": [ { "id": "rows", "type": "list<object>", "item_fields": { "on": "boolean" } } ],
  "canvases": [
    {
      "id": "main",
      "backdrop_color": "background",
      "focus_order": [],
      "children": [
        {
          "type": "fixed_step_list", "id": "rows", "binding": "rows", "max_items": 3, "item_step": [0, 20],
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [100, 20] },
          "template": [
            {
              "type": "text", "id": "state", "text": { "select": { "item_field": "on", "cases": { "false": "A", "true": "BB" } } },
              "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [100, 20] }
            }
          ]
        }
      ]
    }
  ]
})json";
    UiWorld ui(kRows, "main", {100.0F, 100.0F}, GYO::Test::UiSupport::TextWithFont());
    const auto row = [](const bool on) { return UiListItem{{{"on", UiScalarValue{on}}}}; };
    const Drawn drawn = Draw(ui, {{"rows", UiList{{row(true), row(false), row(true)}}}});
    CHECK(drawn.frame.skipped.empty());
    const std::array<std::size_t, 3> glyphs{2U, 1U, 2U};
    for (std::size_t item = 0; item < glyphs.size(); ++item) {
        CHECK_MESSAGE(GlyphCountIn(drawn.frame, drawn.Bounds("state", item)) == glyphs[item],
                      "[ui-v8-text-select-by-item-field] row " << item);
    }
}

TEST_CASE("ui_runtime: a colour binding of the wrong type leaves out the elements that read it, and they are told") {
    UiWorld ui(kDocument, "main", {100.0F, 100.0F}, GYO::Test::UiSupport::TextWithFont());
    UiBindingTable bindings = Bindings(kRed);
    bindings["tint"] = std::string{"#FF0000"};
    const Drawn drawn = Draw(ui, bindings);
    std::vector<std::string> skipped;
    for (const UiSkippedElement& element : drawn.frame.skipped) {
        CHECK(element.failure.code == UiFailureCode::BindingTypeMismatch);
        skipped.push_back(element.id);
    }
    std::sort(skipped.begin(), skipped.end());
    const std::vector<std::string> expected{"caption", "go", "icon", "name", "swatch", "volume"};
    CHECK_MESSAGE(skipped == expected, "[ui-v8-runtime-type]");
    // The rows do not read it: drawn.
    CHECK_MESSAGE(QuadsAt(drawn.frame, drawn.Bounds("row", 1)) == std::vector<UiColor>{kGreen}, "[ui-v8-runtime-type]");
}

TEST_CASE("ui_runtime: a background state not written falls back to the colour its fallback resolved to") {
    UiWorld ui(kDocument, "main", {100.0F, 100.0F}, GYO::Test::UiSupport::TextWithFont());
    const Drawn before = Draw(ui, Bindings(kGreen));
    const Math::Rect go = before.Bounds("go");
    // Under the pointer: hovered is not written, so it is normal's colour, read from the binding.
    ui.Move(go.x + 1.0F, go.y + 1.0F);
    const Drawn hovered = Draw(ui, Bindings(kGreen));
    CHECK_MESSAGE(QuadsAt(hovered.frame, go) == std::vector<UiColor>{kGreen}, "[ui-v8-state-fallback] hovered");
    // Pressed is written.
    ui.Press(go.x + 1.0F, go.y + 1.0F);
    const Drawn pressed = Draw(ui, Bindings(kGreen));
    CHECK_MESSAGE(QuadsAt(pressed.frame, go) == std::vector<UiColor>{Named("pressed")}, "[ui-v8-state-fallback] pressed");
}

TEST_CASE("ui_runtime: a text reading a color shows it as colors writes one") {
    // The colour, read by one text, against its hex written as a literal by the other: the same glyphs, in place.
    constexpr std::string_view kTexts = R"json({
  "schema": "gyo.ui",
  "version": 8,
  "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
  "fonts": { "ui": "test.font" },
  "default_font": "ui",
  "colors": { "background": "#000000FF" },
  "actions": [],
  "bindings": [ { "id": "tint", "type": "color" } ],
  "canvases": [
    {
      "id": "main",
      "backdrop_color": "background",
      "focus_order": [],
      "children": [
        {
          "type": "text", "id": "read", "text": { "binding": "tint" },
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [100, 20] }
        },
        {
          "type": "text", "id": "written", "text": { "literal": "#7A8C5CFF" },
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 40], "size_delta": [100, 20] }
        }
      ]
    }
  ]
})json";
    UiWorld ui(kTexts, "main", {100.0F, 100.0F}, GYO::Test::UiSupport::TextWithFont());
    auto tint = DecodeSrgbHexColor("#7A8C5C");
    REQUIRE(tint);
    const Drawn drawn = Draw(ui, {{"tint", tint.value()}});
    CHECK(drawn.frame.skipped.empty());
    // Each glyph's atlas cell and size, and its place in the text's box.
    const auto glyphsIn = [&](const std::string_view id) {
        const Math::Rect box = drawn.Bounds(id);
        std::vector<std::array<float, 7>> glyphs;
        for (const UiGlyphDraw& glyph : All<UiGlyphDraw>(drawn.frame.drawList)) {
            if (glyph.rect.y < box.y || glyph.rect.y >= box.y + box.height) continue;
            glyphs.push_back({glyph.rect.x - box.x, glyph.rect.y - box.y, glyph.rect.width, glyph.rect.height,
                              static_cast<float>(glyph.page), static_cast<float>(glyph.atlasX),
                              static_cast<float>(glyph.atlasY)});
        }
        return glyphs;
    };
    const auto read = glyphsIn("read");
    CHECK(read.size() == 9U);
    CHECK_MESSAGE(read == glyphsIn("written"), "[ui-v8-text-shows-color]");
}

TEST_CASE("ui_runtime: a colour binding's preview is the editor's value") {
    auto parsed = UiDocumentCodec::Parse(kDocument, "preview");
    REQUIRE(parsed);
    const UiBindingTable preview = PreviewBindings(parsed.value());
    REQUIRE(preview.contains("tint"));
    CHECK_MESSAGE(std::get<UiColor>(preview.at("tint")) == kRed, "[ui-v8-color-preview]");
}

} // namespace GYO::Test::Ui
