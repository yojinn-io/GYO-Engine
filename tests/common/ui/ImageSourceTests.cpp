// Version 11 at run time (docs/architecture/target/v2/ui.zh-Hant.md, section 4.5; UI-21): an image's picture read from a
// binding or a list item field. Tags "[ui-image-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"

namespace Ui = GYO::Engine::Ui;
using GYO::Test::UiSupport::All;
using GYO::Test::UiSupport::UiWorld;

namespace {

constexpr std::string_view kDocument = R"json({
  "schema": "gyo.ui", "version": 11,
  "design_canvas": {"size": [100, 100], "scale_mode": "fit"},
  "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"bg": "#00000000"},
  "actions": [],
  "bindings": [{"id": "quick", "type": "string"},
               {"id": "rows", "type": "list<object>", "item_fields": {"icon": "string"}}],
  "canvases": [{
    "id": "main", "backdrop_color": "bg", "focus_order": [],
    "children": [
      {"type": "image", "id": "quick", "texture_asset": {"binding": "quick"},
       "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [10, 20], "size_delta": [16, 16]}},
      {"type": "image", "id": "frame", "texture_asset": "ui.frame",
       "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [40, 20], "size_delta": [16, 16]}},
      {"type": "fixed_step_list", "id": "list", "binding": "rows", "max_items": 3, "item_step": [0, 20],
       "rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [70, 0], "size_delta": [16, 16]},
       "template": [{"type": "image", "id": "row", "texture_asset": {"item_field": "icon"}}]}
    ]
  }]
})json";

Ui::UiBindingTable Values(std::string quick, std::vector<std::string> icons = {}) {
    Ui::UiList rows;
    for (std::string& icon : icons) rows.items.push_back({{{"icon", std::move(icon)}}});
    return {{"quick", std::move(quick)}, {"rows", std::move(rows)}};
}

UiWorld Shown() { return UiWorld(kDocument, "main", {100.0F, 100.0F}, GYO::Test::UiSupport::TextWithFont()); }

// The pictures one frame with values drew, in the draw list's order.
std::vector<std::string> Pictures(UiWorld& ui, const Ui::UiBindingTable& values) {
    auto frame = ui.Compose(values);
    REQUIRE_MESSAGE(frame, (frame ? std::string() : frame.error().message));
    CHECK(frame.value().skipped.empty());
    std::vector<std::string> ids;
    for (const Ui::UiImageDraw& image : All<Ui::UiImageDraw>(frame.value().drawList)) ids.push_back(image.textureAsset);
    return ids;
}

} // namespace

TEST_CASE("ui_runtime: a picture read from a binding is the one it names, frame by frame, and is requested") {
    UiWorld ui = Shown();
    for (const std::string icon : {"icons.bandage", "icons.potion", "icons.bandage"}) {
        CHECK_MESSAGE((Pictures(ui, Values(icon)) == std::vector<std::string>{icon, "ui.frame"}), "[ui-image-drawn] " << icon);
        CHECK_MESSAGE(ui.State().Texture(icon) != nullptr, "[ui-image-requested] " << icon);
    }
}

TEST_CASE("ui_runtime: each row of a list draws the picture its own field names") {
    UiWorld ui = Shown();
    CHECK_MESSAGE((Pictures(ui, Values("q", {"a", "b", "c"})) == std::vector<std::string>{"q", "ui.frame", "a", "b", "c"}),
                  "[ui-image-row]");
    CHECK_MESSAGE((Pictures(ui, Values("q", {"b", "", "a"})) == std::vector<std::string>{"q", "ui.frame", "b", "a"}),
                  "[ui-image-row] the rows changed places, one has none");
}

TEST_CASE("ui_runtime: an empty id draws and requests nothing, is no failure, and leaves the layout as it is") {
    UiWorld ui = Shown();
    const auto bounds = [&ui] {
        auto layout = ui.Laid();
        REQUIRE(layout);
        for (const Ui::UiEvaluatedElement& element : layout.value().elements) {
            if (element.id == "quick") return element.boundsPixels;
        }
        FAIL("the image is not laid out");
        return GYO::Engine::Math::Rect{};
    };
    CHECK_MESSAGE((Pictures(ui, Values("")) == std::vector<std::string>{"ui.frame"}), "[ui-image-empty]");
    CHECK_MESSAGE(ui.State().Texture("") == nullptr, "[ui-image-empty]");
    const GYO::Engine::Math::Rect empty = bounds();
    CHECK((empty.x == 10.0F && empty.y == 20.0F && empty.width == 16.0F && empty.height == 16.0F));
    CHECK(Pictures(ui, Values("icons.bandage")) == std::vector<std::string>{"icons.bandage", "ui.frame"});
    const GYO::Engine::Math::Rect shown = bounds();
    CHECK((empty.x == shown.x && empty.y == shown.y && empty.width == shown.width && empty.height == shown.height));
}

TEST_CASE("ui_runtime: a picture's binding of the wrong type, or not there, leaves out that image and it is told") {
    UiWorld ui = Shown();
    const std::vector<Ui::UiBindingTable> wrong{{{"quick", std::int64_t{3}}, {"rows", Ui::UiList{}}}, {{"rows", Ui::UiList{}}}};
    for (const Ui::UiBindingTable& values : wrong) {
        auto frame = ui.Compose(values);
        REQUIRE(frame);
        REQUIRE_MESSAGE(frame.value().skipped.size() == 1U, "[ui-image-wrong]");
        CHECK(frame.value().skipped[0].id == "quick");
        const std::vector<Ui::UiImageDraw> images = All<Ui::UiImageDraw>(frame.value().drawList);
        REQUIRE(images.size() == 1U);
        CHECK(images[0].textureAsset == "ui.frame");
    }
}
