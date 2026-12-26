// Version 9's frames (docs/architecture/target/v2/ui.zh-Hant.md, sections 4.5 and 4.7; UI-18): the border and the
// corners from the document to the pixels, an image in nine parts, the pointer at a round corner, a slider without its
// value. Tags "[ui-frame-...]", "[ui-slice]" and "[ui-slider-value]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "PassPicture.hpp"
#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"
#include "engine/ui_render/UiPass.hpp"
#include "engine/ui_render/UiRenderModule.hpp"

namespace GYO::Test::Ui {
using namespace GYO::Engine::Ui;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace U = GYO::Engine::UiRender;
using GYO::Test::UiSupport::All;
using GYO::Test::UiSupport::PassPicture;
using GYO::Test::UiSupport::UiWorld;
namespace {

using Four = std::array<float, 4>;

constexpr UiColor kRed{1.0F, 0.0F, 0.0F, 1.0F};
constexpr UiColor kGreen{0.0F, 1.0F, 0.0F, 1.0F};
constexpr UiColor kBlue{0.0F, 0.0F, 1.0F, 1.0F};

[[nodiscard]] std::string Document(const std::string_view size, const std::string_view bindings, const std::string_view children,
                                   const int version = 9) {
    return R"({"schema": "gyo.ui", "version": )" + std::to_string(version) + R"(, "design_canvas": {"size": )" +
           std::string(size) + R"(, "scale_mode": "fit"}, "fonts": {"ui": "test.font"}, "default_font": "ui",
  "colors": {"black": "#000000FF", "red": "#FF0000FF", "green": "#00FF00FF", "blue": "#0000FFFF", "white": "#FFFFFFFF"},
  "actions": [{"id": "go", "payload": "none"}, {"id": "set", "payload": "number"}],
  "bindings": [)" + std::string(bindings) +
           R"(], "canvases": [{"id": "main", "backdrop_color": "black", "focus_order": [], "children": [)" +
           std::string(children) + "]}]}";
}

[[nodiscard]] std::string At(const std::string_view position, const std::string_view size) {
    return R"("rect": {"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": )" + std::string(position) +
           R"(, "size_delta": )" + std::string(size) + "}";
}

[[nodiscard]] PassPicture Draw(const UiDrawList& list, const int width, const int height) {
    R::Pass2D pass;
    U::AppendUiDrawList(list, {}, U::UiAtlasTextures{}, pass);
    return PassPicture(pass, width, height);
}

// One of the pure colours, whole; the shares of a triangle's vertices add up to one but for the last bits.
[[nodiscard]] bool Is(const PassPicture::Pixel& pixel, const UiColor color) {
    const auto same = [](const float a, const float b) { return std::fabs(a - b) < 0.001F; };
    return same(pixel[0], color.red) && same(pixel[1], color.green) && same(pixel[2], color.blue);
}

// ---- Many frames of one kind at once: a list whose rows are where their item says, at every part of a pixel.

constexpr int kColumns = 16;
constexpr int kRows = 14;

[[nodiscard]] std::string Grid(const std::string_view elements, const int version) {
    return Document("[1920, 1080]", R"({"id": "places", "type": "list<object>", "item_fields": {"x": "number", "y": "number", "ix": "number", "iy": "number"}})",
                    R"({"type": "fixed_step_list", "id": "grid", "binding": "places", "max_items": 400, "item_step": [0, 0], "template": [)" +
                        std::string(elements) + "]}",
                    version);
}

[[nodiscard]] UiBindingTable Places(const double border) {
    UiList list;
    for (int i = 0; i < kColumns * kRows; ++i) {
        const double x = 10.0 + 115.0 * (i % kColumns) + 0.07 * i;
        const double y = 10.0 + 73.0 * (i / kColumns) + 0.11 * (i % 29);
        list.items.push_back({{{"x", x}, {"y", y}, {"ix", x + border}, {"iy", y + border}}});
    }
    return {{"places", list}};
}

// How many pixels of the frame's own colour each side has: left, top, right, bottom, on the lines through the middle.
struct Sides final {
    std::array<int, 4> count{};
    // The first pixel of the frame and the one past its last, on x and on y.
    std::array<int, 4> covers{};
};

[[nodiscard]] Sides SidesOf(const PassPicture& picture, const float middleX, const float middleY) {
    const int mx = static_cast<int>(middleX);
    const int my = static_cast<int>(middleY);
    Sides sides;
    const auto walk = [&](const std::size_t side, const int dx, const int dy) {
        int x = mx;
        int y = my;
        while (Is(picture.At(x, y), kBlue)) x += dx, y += dy;
        while (Is(picture.At(x, y), kRed)) x += dx, y += dy, ++sides.count[side];
        CHECK_MESSAGE(Is(picture.At(x, y), UiColor{0.0F, 0.0F, 0.0F, 1.0F}), "whole pixels only");
        sides.covers[side] = dx + dy < 0 ? (dx != 0 ? x : y) + 1 : (dx != 0 ? x : y);
    };
    walk(0, -1, 0);
    walk(1, 0, -1);
    walk(2, 1, 0);
    walk(3, 0, 1);
    return sides;
}

struct GridSides final {
    std::vector<Sides> frames;
};

[[nodiscard]] GridSides Measure(const std::string& json, const UiBindingTable& bindings, const int width, const int height) {
    UiWorld ui(json, "main", {static_cast<float>(width), static_cast<float>(height)}, UiSupport::TextWithFont());
    auto frame = ui.Compose(bindings);
    REQUIRE(frame);
    const PassPicture picture = Draw(frame.value().drawList, width, height);
    const float scale = static_cast<float>(width) / 1920.0F;
    GridSides result;
    for (const UiListItem& item : std::get<UiList>(bindings.at("places")).items) {
        const auto x = static_cast<float>(std::get<double>(item.fields.at("x")));
        const auto y = static_cast<float>(std::get<double>(item.fields.at("y")));
        result.frames.push_back(SidesOf(picture, (x + 42.0F) * scale, (y + 20.0F) * scale));
    }
    return result;
}

[[nodiscard]] std::string Framed(const int width) {
    return Grid(R"({"type": "panel", "id": "f", "color": {"color": "blue"}, "border": {"width": )" + std::to_string(width) +
                    R"(, "color": {"color": "red"}}, )" + At(R"([{"item_field": "x"}, {"item_field": "y"}])", "[84, 40]") + "}",
                9);
}

// The frame as pages before version 9 made it: a panel, and one smaller over it.
[[nodiscard]] std::string Stacked(const int width) {
    return Grid(R"({"type": "panel", "id": "edge", "color": {"color": "red"}, )" +
                    At(R"([{"item_field": "x"}, {"item_field": "y"}])", "[84, 40]") +
                    R"(}, {"type": "panel", "id": "face", "color": {"color": "blue"}, )" +
                    At(R"([{"item_field": "ix"}, {"item_field": "iy"}])",
                       "[" + std::to_string(84 - 2 * width) + ", " + std::to_string(40 - 2 * width) + "]") +
                    "}",
                8);
}

// ---- A shape as it should be, from many points in each pixel.

[[nodiscard]] bool InRound(const float x, const float y, const Math::Rect rect, const std::array<Math::Vec2, 4>& radii) {
    if (x < rect.x || y < rect.y || x > rect.x + rect.width || y > rect.y + rect.height) return false;
    const std::array<Math::Vec2, 4> inside{Math::Vec2{x - rect.x, y - rect.y}, {rect.x + rect.width - x, y - rect.y},
                                           {rect.x + rect.width - x, rect.y + rect.height - y}, {x - rect.x, rect.y + rect.height - y}};
    for (std::size_t i = 0; i < 4; ++i) {
        if (inside[i].x >= radii[i].x || inside[i].y >= radii[i].y) continue;
        const float u = 1.0F - inside[i].x / radii[i].x;
        const float v = 1.0F - inside[i].y / radii[i].y;
        if (u * u + v * v > 1.0F) return false;
    }
    return true;
}

[[nodiscard]] PassPicture::Pixel Ideal(const UiBoxDraw& box, const int px, const int py) {
    constexpr int kPoints = 8;
    std::array<Math::Vec2, 4> outer{};
    std::array<Math::Vec2, 4> inner{};
    for (std::size_t i = 0; i < 4; ++i) {
        const float across = box.border[i == 0 || i == 3 ? 0 : 2];
        const float down = box.border[i < 2 ? 1 : 3];
        outer[i] = {box.radius[i], box.radius[i]};
        const bool round = box.radius[i] > across && box.radius[i] > down;
        inner[i] = round ? Math::Vec2{box.radius[i] - across, box.radius[i] - down} : Math::Vec2{};
    }
    const Math::Rect inside{box.rect.x + box.border[0], box.rect.y + box.border[1], box.rect.width - box.border[0] - box.border[2],
                            box.rect.height - box.border[1] - box.border[3]};
    int border = 0;
    int fill = 0;
    for (int i = 0; i < kPoints * kPoints; ++i) {
        const float x = static_cast<float>(px) + (static_cast<float>(i % kPoints) + 0.5F) / kPoints;
        const float y = static_cast<float>(py) + (static_cast<float>(i / kPoints) + 0.5F) / kPoints;
        if (!InRound(x, y, box.rect, outer)) continue;
        const bool isFill = inside.width > 0.0F && inside.height > 0.0F && InRound(x, y, inside, inner);
        ++(isFill ? fill : border);
    }
    return {static_cast<float>(border) / (kPoints * kPoints), 0.0F, static_cast<float>(fill) / (kPoints * kPoints)};
}

} // namespace

TEST_CASE("ui_runtime: a frame one unit wide has all its sides in a small window; stacked panels lose some") {
    // The design canvas is 1920 wide: at 1280 a unit is two thirds of a pixel.
    const auto missing = [](const GridSides& grid) {
        return std::count_if(grid.frames.begin(), grid.frames.end(), [](const Sides& sides) {
            return *std::min_element(sides.count.begin(), sides.count.end()) == 0;
        });
    };
    const GridSides stacked = Measure(Stacked(1), Places(1.0), 1280, 720);
    CHECK_MESSAGE(missing(stacked) > kColumns * kRows / 4, "the fault: " << missing(stacked) << " of " << stacked.frames.size());
    const GridSides framed = Measure(Framed(1), Places(1.0), 1280, 720);
    CHECK_MESSAGE(missing(framed) == 0, "[ui-frame-thin] " << missing(framed));
}

TEST_CASE("ui_runtime: a border is whole pixels, as wide on every side, inside what a panel without one covers") {
    struct Window final {
        int width;
        int height;
        std::array<int, 3> pixels;  // a border 1, 2 and 3 units wide
    };
    // At 800 a unit is 0.42 of a pixel: rounded alone it would be none.
    for (const Window window : {Window{800, 450, {1, 1, 1}}, {1280, 720, {1, 1, 2}}, {1600, 900, {1, 2, 0}}, {1920, 1080, {1, 2, 3}}, {2560, 1440, {1, 3, 4}}}) {
        for (int width = 1; width <= 3; ++width) {
            CAPTURE(window.width);
            CAPTURE(width);
            const GridSides framed = Measure(Framed(width), Places(1.0), window.width, window.height);
            const GridSides stacked = Measure(Stacked(width), Places(width), window.width, window.height);
            // At 1600 three units are two and a half pixels: either way, but one way.
            const int expected = window.pixels[static_cast<std::size_t>(width - 1)] != 0
                ? window.pixels[static_cast<std::size_t>(width - 1)]
                : framed.frames.front().count[0];
            for (std::size_t i = 0; i < framed.frames.size(); ++i) {
                CHECK_MESSAGE((framed.frames[i].count == std::array<int, 4>{expected, expected, expected, expected}),
                              "[ui-frame-snap] " << framed.frames[i].count[0] << framed.frames[i].count[1]
                                                 << framed.frames[i].count[2] << framed.frames[i].count[3]);
                CHECK_MESSAGE(framed.frames[i].covers == stacked.frames[i].covers, "[ui-frame-snap] covers what a panel does");
            }
        }
    }
}

TEST_CASE("ui_runtime: an element without radius and border is the quad it was, at any part of a pixel") {
    const std::string children = R"({"type": "panel", "id": "p", "color": {"color": "red"}, )" + At("[10.3, 20.7]", "[30.4, 5.2]") +
                                 R"(}, {"type": "button", "id": "b", "action": "go", "text": {"literal": ""}, "background": {"normal": "blue"}, )" +
                                 At("[10.3, 40.7]", "[30.4, 5.2]") + "}";
    for (const int version : {8, 9}) {
        UiWorld ui(Document("[100, 100]", "", children, version), "main", {150.0F, 150.0F}, UiSupport::TextWithFont());
        auto frame = ui.Compose({});
        REQUIRE(frame);
        CHECK_MESSAGE(All<UiBoxDraw>(frame.value().drawList).empty(), "[ui-frame-old]");
        const std::vector<UiQuadDraw> quads = All<UiQuadDraw>(frame.value().drawList);
        REQUIRE(quads.size() == 3);
        CHECK_MESSAGE(quads[1].rect.x == 10.3F * 1.5F, "[ui-frame-old]");
        CHECK_MESSAGE(quads[1].rect.width == 30.4F * 1.5F, "[ui-frame-old]");
    }
}

TEST_CASE("ui_runtime: a border and corners that do not fit are held in the element") {
    const auto box = [](const std::string_view members, const std::string_view size) {
        UiWorld ui(Document("[100, 100]", "", R"({"type": "panel", "id": "p", "color": {"color": "blue"}, )" + std::string(members) +
                                                  ", " + At("[10, 10]", size) + "}"),
                   "main", {100.0F, 100.0F}, UiSupport::TextWithFont());
        auto frame = ui.Compose({});
        REQUIRE(frame);
        return All<UiBoxDraw>(frame.value().drawList);
    };
    const auto border = [](const std::string_view width) {
        return R"("border": {"color": {"color": "red"}, "width": )" + std::string(width) + "}";
    };
    // The edges are whole pixels, those of the pixels whose centres the element covers.
    const Math::Rect whole = box(border("1"), "[20.4, 10.7]").at(0).rect;
    CHECK_MESSAGE((whole.x == 10.0F && whole.y == 10.0F && whole.width == 20.0F && whole.height == 11.0F), "[ui-frame-snap] whole edges");
    // Whole pixels that share the element in their proportion.
    CHECK_MESSAGE((box(border("[6, 0, 2, 0]"), "[4, 10]").at(0).border == Four{3.0F, 0.0F, 1.0F, 0.0F}), "[ui-frame-fit]");
    const Four narrow = box(border("1"), "[1, 10]").at(0).border;
    CHECK_MESSAGE(narrow[0] + narrow[2] == 1.0F, "[ui-frame-fit] one pixel for two sides");
    // Widths whose sum, or whose pixels, are past a float's range.
    CHECK_MESSAGE((box(border("[2e38, 0, 2e38, 0]"), "[4, 10]").at(0).border == Four{2.0F, 0.0F, 2.0F, 0.0F}), "[ui-frame-fit]");
    UiWorld twice(Document("[100, 100]", "", R"({"type": "panel", "id": "p", )" + border("[3e38, 0, 0, 0]") + ", " + At("[10, 10]", "[4, 10]") + "}"),
                  "main", {200.0F, 200.0F}, UiSupport::TextWithFont());
    auto large = twice.Compose({});
    REQUIRE(large);
    CHECK_MESSAGE((All<UiBoxDraw>(large.value().drawList).at(0).border == Four{8.0F, 0.0F, 0.0F, 0.0F}), "[ui-frame-fit]");
    // Less than a pixel that covers no centre: nothing.
    CHECK_MESSAGE(box(border("1"), "[0.4, 10]").empty(), "[ui-frame-empty]");
    // A pill, and corners in proportion.
    CHECK_MESSAGE((box(R"("radius": 500)", "[40, 20]").at(0).radius == Four{10.0F, 10.0F, 10.0F, 10.0F}), "[ui-frame-fit]");
    CHECK_MESSAGE((box(R"("radius": [40, 40, 0, 0])", "[80, 40]").at(0).radius == Four{40.0F, 40.0F, 0.0F, 0.0F}), "[ui-frame-fit]");
    CHECK_MESSAGE((box(R"("radius": [30, 10, 0, 0])", "[20, 40]").at(0).radius == Four{15.0F, 5.0F, 0.0F, 0.0F}), "[ui-frame-fit]");
    // A corner does not reach under the border of the side across from it.
    CHECK_MESSAGE((box(R"("radius": [20, 0, 0, 0], )" + border("[0, 0, 4, 6]"), "[20, 20]").at(0).radius == Four{14.0F, 0.0F, 0.0F, 0.0F}),
                  "[ui-frame-fit]");
    // Each corner has the two sides across from it: in a tall element the ones left and right, in a wide one the others.
    for (std::size_t corner = 0; corner < 4; ++corner) {
        CAPTURE(corner);
        std::array<int, 4> written{};
        written[corner] = 100;
        const std::string members = R"("radius": [)" + std::to_string(written[0]) + ", " + std::to_string(written[1]) + ", " +
                                    std::to_string(written[2]) + ", " + std::to_string(written[3]) + "], " + border("[1, 2, 3, 4]");
        CHECK_MESSAGE(box(members, "[20, 40]").at(0).radius[corner] == (corner == 0 || corner == 3 ? 17.0F : 19.0F), "[ui-frame-fit]");
        CHECK_MESSAGE(box(members, "[40, 20]").at(0).radius[corner] == (corner < 2 ? 16.0F : 18.0F), "[ui-frame-fit]");
    }
    // Only a border, and only corners.
    UiWorld ui(Document("[100, 100]", "", R"({"type": "panel", "id": "p", )" + border("1") + ", " + At("[10, 10]", "[20, 20]") + "}"), "main",
               {100.0F, 100.0F}, UiSupport::TextWithFont());
    auto frame = ui.Compose({});
    REQUIRE(frame);
    CHECK_FALSE(All<UiBoxDraw>(frame.value().drawList).at(0).fill);
}

TEST_CASE("ui_runtime: a border's colour follows the element's state as its background does, and is read from bindings") {
    const std::string children =
        R"({"type": "button", "id": "all", "action": "go", "text": {"literal": ""}, "border": {"width": 1, "colors":
            {"normal": "red", "focused": "green", "pressed": "blue", "hovered": {"binding": "tint"}}}, )" + At("[0, 0]", "[20, 20]") +
        R"(}, {"type": "button", "id": "one", "action": "go", "text": {"literal": ""}, "border": {"width": 1, "colors": {"normal": "red"}}, )" +
        At("[0, 30]", "[20, 20]") +
        R"(}, {"type": "fixed_step_list", "id": "l", "binding": "rows", "max_items": 2, "item_step": [0, 10], "template": [
            {"type": "panel", "id": "row", "border": {"width": 1, "color": {"item_field": "tint"}}, )" + At("[0, 0]", "[5, 5]") + "}], " +
        At("[50, 0]", "[5, 20]") + "}";
    const std::string bindings = R"({"id": "tint", "type": "color"}, {"id": "rows", "type": "list<object>", "item_fields": {"tint": "color"}})";
    const UiColor tint{0.25F, 0.5F, 0.75F, 1.0F};
    const UiBindingTable values{{"tint", tint}, {"rows", UiList{{UiListItem{{{"tint", kGreen}}}, UiListItem{{{"tint", kBlue}}}}}}};
    // The focus starts on the first of the order.
    const std::string json = UiSupport::Replace(Document("[100, 100]", bindings, children), R"("focus_order": [])", R"("focus_order": ["one", "all"])");
    UiWorld ui(json, "main", {100.0F, 100.0F}, UiSupport::TextWithFont());
    // The pointer's state is drawn in the frame after the one it changed in.
    const auto colors = [&] {
        REQUIRE(ui.Compose(values));
        auto frame = ui.Compose(values);
        REQUIRE(frame);
        std::vector<UiColor> read;
        for (const UiBoxDraw& box : All<UiBoxDraw>(frame.value().drawList)) read.push_back(box.borderColor);
        return read;
    };
    REQUIRE(ui.Focused() == "one");
    REQUIRE(ui.FocusVisible());
    CHECK_MESSAGE((colors() == std::vector<UiColor>{kRed, kRed, kGreen, kBlue}),
                  "[ui-frame-state] normal; focused not written: normal; a row's own colour");
    ui.Move(5.0F, 5.0F);
    CHECK_MESSAGE(colors()[0] == tint, "[ui-frame-state] hovered, from a binding");
    ui.Press(5.0F, 5.0F);
    CHECK_MESSAGE(colors()[0] == kBlue, "[ui-frame-state] pressed");
    ui.Release(5.0F, 5.0F);
    ui.Leave();
    static_cast<void>(colors());
    UiInput next;
    next.focusNextPressed = true;
    for (int i = 0; i < 2 && !(ui.Focused() == "all" && ui.FocusVisible()); ++i) REQUIRE(ui.Update(next, values));
    REQUIRE(ui.Focused() == "all");
    CHECK_MESSAGE(colors()[0] == kGreen, "[ui-frame-state] focused");
}

TEST_CASE("ui_runtime: a slider that does not show its value gives its label the line") {
    const auto glyphs = [](const std::string_view members) {
        UiWorld ui(Document("[200, 100]", R"({"id": "amount", "type": "number"})",
                            R"({"type": "horizontal_slider", "id": "s", "text": {"literal": "ABABABABABABABABAB"}, "text_overflow": "ellipsis",
                                "action": "set", "binding": "amount", "minimum": 0, "maximum": 10000, "step": 1, "point_size": 20,
                                "value_format": {"decimals": 4, "show_plus": true}, )" + std::string(members) + At("[0, 0]", "[180, 60]") + "}"),
                   "main", {200.0F, 100.0F}, UiSupport::TextWithFont());
        auto frame = ui.Compose({{"amount", 1111.0}});
        REQUIRE(frame);
        return All<UiGlyphDraw>(frame.value().drawList);
    };
    // Beside a value this long only the label's ellipsis (dots) is left; without it the label begins with its letters,
    // and the ellipsis where the element ends is the last thing drawn.
    const auto isDot = [](const UiGlyphDraw& glyph) { return glyph.rect.height < 5.0F; };
    for (const std::string_view members : {"", R"("show_value": true, )"}) {
        const std::vector<UiGlyphDraw> shown = glyphs(members);
        CHECK_MESSAGE(isDot(shown.front()), "[ui-slider-value] shown");
        CHECK_MESSAGE(!isDot(shown.back()), "[ui-slider-value] shown");
    }
    const std::vector<UiGlyphDraw> hidden = glyphs(R"("show_value": false, )");
    CHECK_MESSAGE(!isDot(hidden.front()), "[ui-slider-value] the label has the whole line");
    CHECK_MESSAGE(isDot(hidden.back()), "[ui-slider-value] no value");
}

TEST_CASE("ui_render: a box's pixels are its shape's: no gap between fill and border, no corner outside the curve") {
    std::size_t boxes = 0;
    float worst = 0.0F;
    for (const Four& border : {Four{}, Four{1, 1, 1, 1}, Four{2, 2, 2, 2}, Four{5, 5, 5, 5}, Four{0, 0, 0, 1}, Four{0, 3, 0, 3},
                              Four{1, 4, 2, 0}, Four{6, 1, 1, 6}, Four{12, 12, 12, 12}}) {
        for (const Four& radius : {Four{}, Four{0.3F, 0.3F, 0.3F, 0.3F}, Four{1, 1, 1, 1}, Four{2.6F, 2.6F, 2.6F, 2.6F}, Four{4, 4, 4, 4}, Four{5, 5, 5, 5},
                                  Four{8.5F, 8.5F, 8.5F, 8.5F}, Four{12, 12, 12, 12}, Four{10, 0, 0, 0}, Four{0, 7, 0, 3}, Four{18, 18, 0, 0},
                                  Four{0, 0, 9.25F, 14.5F}}) {
            for (const bool filled : {true, false}) {
                UiBoxDraw box;
                box.rect = {3.0F, 4.0F, 37.0F, 24.0F};
                if (filled) box.fill = kBlue;
                box.border = border;
                box.borderColor = kRed;
                box.radius = radius;
                // As ui holds them: a corner does not reach under the border across from it.
                box.radius[0] = std::min(box.radius[0], std::min(37.0F - border[2], 24.0F - border[3]));
                box.radius[1] = std::min(box.radius[1], std::min(37.0F - border[0], 24.0F - border[3]));
                box.radius[2] = std::min(box.radius[2], std::min(37.0F - border[0], 24.0F - border[1]));
                box.radius[3] = std::min(box.radius[3], std::min(37.0F - border[2], 24.0F - border[1]));
                UiDrawList list;
                list.commands.emplace_back(box);
                const PassPicture picture = Draw(list, 44, 32);
                ++boxes;
                for (int y = 0; y < picture.height; ++y) {
                    for (int x = 0; x < picture.width; ++x) {
                        PassPicture::Pixel ideal = Ideal(box, x, y);
                        if (!filled) ideal[2] = 0.0F;
                        const PassPicture::Pixel& drawn = picture.At(x, y);
                        const float off = std::max(std::fabs(drawn[0] - ideal[0]), std::fabs(drawn[2] - ideal[2]));
                        worst = std::max(worst, off);
                        const bool onCurve = ideal[0] + ideal[2] != 0.0F && ideal[0] != 1.0F && ideal[2] != 1.0F;
                        // Where the sides differ the inner curve is an ellipse, its band not everywhere a pixel wide.
                        const bool even = std::equal(border.begin() + 1, border.end(), border.begin());
                        if (off > (!onCurve ? 0.13F : even ? 0.3F : 0.4F)) {
                            FAIL_CHECK("[ui-frame-shape] (" << x << ", " << y << ") border " << border[0] << border[1] << border[2] << border[3]
                                       << " radius " << box.radius[0] << " " << box.radius[1] << " " << box.radius[2] << " " << box.radius[3]
                                       << (filled ? " filled" : "") << ": " << drawn[0] << ", " << drawn[2] << " for " << ideal[0] << ", " << ideal[2]);
                        }
                    }
                }
            }
        }
    }
    MESSAGE(boxes << " boxes; the pixel farthest from its shape: " << worst);
}

TEST_CASE("ui_render: a box is one draw with the white texture, clipped as the element is") {
    UiDrawList list;
    list.commands.emplace_back(UiBoxDraw{{0, 0, 40, 20}, kBlue, {2, 2, 2, 2}, kRed, {8, 8, 8, 8}, {0, 0, 40, 20}});
    R::Pass2D pass;
    U::AppendUiDrawList(list, {}, U::UiAtlasTextures{}, pass);
    REQUIRE(pass.draws.size() == 1);
    CHECK(pass.draws[0].texture == R::TextureId{});
    REQUIRE(pass.draws[0].clip);
    CHECK(pass.draws[0].clip->width == 40.0F);
    CHECK(pass.draws[0].indexCount == pass.indices.size());
    MESSAGE("radius 8, border 2: " << pass.vertices.size() << " vertices, " << pass.indices.size() << " indices");
    // A square one is rectangles: its four sides, and its inside when it is filled.
    for (const bool filled : {false, true}) {
        UiDrawList square;
        square.commands.emplace_back(UiBoxDraw{{0, 0, 40, 20}, filled ? std::optional(kBlue) : std::nullopt, {2, 2, 2, 2}, kRed, {}, kNoClip});
        pass = {};
        U::AppendUiDrawList(square, {}, U::UiAtlasTextures{}, pass);
        CHECK_MESSAGE(pass.vertices.size() == (filled ? 20U : 16U), "[ui-frame-shape] square");
    }
    list.commands.emplace_back(UiBoxDraw{{0, 0, 40, 20}, kBlue, {}, {}, {}, {0, 0, 0, 20}});
    pass = {};
    U::AppendUiDrawList(list, {}, U::UiAtlasTextures{}, pass);
    CHECK(pass.draws.size() == 1);
}

TEST_CASE("ui_render: an image in nine parts keeps its corners' shape") {
    const auto parts = [](const Math::Rect rect, const Math::Rect uv, const UiImageSlice slice) {
        UiDrawList list;
        list.commands.emplace_back(UiImageDraw{rect, uv, "card", UiColor{}, kNoClip, slice});
        R::Pass2D pass;
        U::AppendUiDrawList(list, {U::UiPicture{R::TextureId{3}, {64.0F, 32.0F}}}, U::UiAtlasTextures{}, pass);
        return pass;
    };
    // 100 by 50 at (10, 20); insets 16, 8, 8, 4 of a 64 by 32 picture at half size: 8, 4, 4, 2 pixels.
    const R::Pass2D pass = parts({10, 20, 100, 50}, {0, 0, 1, 1}, {{16, 8, 8, 4}, 0.5F});
    REQUIRE(pass.vertices.size() == 36);
    CHECK_MESSAGE(pass.draws.size() == 1, "[ui-slice] one draw");
    const auto& topLeft = pass.vertices[2];
    CHECK_MESSAGE((topLeft.position.x == 18.0F && topLeft.position.y == 24.0F), "[ui-slice]");
    CHECK_MESSAGE((topLeft.uv.x == 0.25F && topLeft.uv.y == 0.25F), "[ui-slice]");
    const auto& bottomRight = pass.vertices[32];
    CHECK_MESSAGE((bottomRight.position.x == 106.0F && bottomRight.position.y == 68.0F), "[ui-slice]");
    CHECK_MESSAGE((bottomRight.uv.x == 0.875F && bottomRight.uv.y == 0.875F), "[ui-slice]");
    CHECK((pass.vertices[34].position.x == 110.0F && pass.vertices[34].uv.x == 1.0F));

    // From the edges of the part source_uv selects: the right half, 32 by 32.
    const R::Pass2D half = parts({0, 0, 100, 50}, {0.5F, 0, 0.5F, 1}, {{16, 8, 8, 8}, 1.0F});
    CHECK_MESSAGE(half.vertices[2].uv.x == 0.75F, "[ui-slice] from source_uv's edges");
    CHECK_MESSAGE(half.vertices[32].uv.x == 0.875F, "[ui-slice] from source_uv's edges");

    // Too small for its corners: all of them smaller in one proportion.
    const R::Pass2D small = parts({0, 0, 12, 50}, {0, 0, 1, 1}, {{16, 8, 8, 8}, 1.0F});
    CHECK_MESSAGE((small.vertices[2].position.x == 8.0F && small.vertices[2].position.y == 4.0F), "[ui-slice-fit]");
    CHECK_MESSAGE(small.vertices[2].uv.x == 0.25F, "[ui-slice-fit] of the same part of the picture");

    // Insets past the picture are held in it: 128 and 64 of 64 pixels are 42.67 and 21.33.
    const R::Pass2D past = parts({0, 0, 200, 50}, {0, 0, 1, 1}, {{128, 0, 64, 0}, 1.0F});
    CHECK_MESSAGE(past.vertices[2].uv.x == doctest::Approx(2.0F / 3.0F), "[ui-slice-fit]");
    CHECK_MESSAGE(past.vertices[2].position.x == 43.0F, "[ui-slice-fit]");
    CHECK_MESSAGE(past.vertices.size() == 12, "[ui-slice-thin] an inset of nothing is no row of its own");

    // Too low for its corners, whatever its width.
    CHECK_MESSAGE(parts({0, 0, 100, 12}, {0, 0, 1, 1}, {{2, 16, 2, 8}, 1.0F}).vertices[2].position.y == 8.0F, "[ui-slice-fit]");

    // Two of a pixel and a half in three: whole pixels, and not past each other.
    const R::Pass2D rounded = parts({0, 0, 3, 50}, {0, 0, 1, 1}, {{3, 3, 3, 3}, 0.5F});
    CHECK_MESSAGE((rounded.vertices[2].position.x == 2.0F && rounded.vertices[4].position.x == 2.0F), "[ui-slice-fit]");

    // A line of the picture is a pixel at least.
    CHECK_MESSAGE(parts({0, 0, 100, 50}, {0, 0, 1, 1}, {{1, 1, 1, 1}, 0.1F}).vertices[2].position.x == 1.0F, "[ui-slice-thin]");

    // Not loaded yet: not drawn, and the next image has its own picture.
    UiDrawList list;
    list.commands.emplace_back(UiImageDraw{{0, 0, 10, 10}, {0, 0, 1, 1}, "a", UiColor{}, kNoClip, UiImageSlice{{1, 1, 1, 1}, 1.0F}});
    list.commands.emplace_back(UiImageDraw{{0, 0, 10, 10}, {0, 0, 1, 1}, "b", UiColor{}, kNoClip});
    R::Pass2D waiting;
    U::AppendUiDrawList(list, {U::UiPicture{}, U::UiPicture{R::TextureId{4}, {8.0F, 8.0F}}}, U::UiAtlasTextures{}, waiting);
    REQUIRE(waiting.draws.size() == 1);
    CHECK(waiting.draws[0].texture == R::TextureId{4});
    CHECK(waiting.draws[0].indexCount == 6);
}

TEST_CASE("ui_runtime: a sliced image is drawn on whole pixels at its scale; one that is not is where it was") {
    const auto image = [](const std::string_view members) {
        UiWorld ui(Document("[100, 100]", "", R"({"type": "image", "id": "i", "texture_asset": "icons", )" + std::string(members) +
                                                  At("[10.4, 10]", "[20, 20]") + "}"),
                   "main", {150.0F, 150.0F}, UiSupport::TextWithFont());
        auto frame = ui.Compose({});
        REQUIRE(frame);
        return All<UiImageDraw>(frame.value().drawList).at(0);
    };
    const UiImageDraw plain = image("");
    CHECK_FALSE(plain.slice);
    CHECK_MESSAGE(plain.rect.x == 10.4F * 1.5F, "[ui-frame-old]");
    const UiImageDraw sliced = image(R"("slice": {"insets": [1, 2, 3, 4], "scale": 0.5}, )");
    REQUIRE(sliced.slice);
    CHECK(sliced.rect.x == 16.0F);
    CHECK((sliced.slice->insets == Four{1.0F, 2.0F, 3.0F, 4.0F}));
    CHECK_MESSAGE(sliced.slice->scale == 0.75F, "[ui-slice] a design unit's pixels");
    CHECK(image(R"("slice": {"insets": 1}, )").slice->scale == 1.5F);
    CHECK_MESSAGE(std::isfinite(image(R"("slice": {"insets": 1, "scale": 3e38}, )").slice->scale), "[ui-slice] past a float's range");
}

TEST_CASE("ui_runtime: what a round corner leaves out is not in the element, each corner on its own") {
    const Math::Rect rect{10.0F, 10.0F, 160.0F, 40.0F};
    CHECK_FALSE_MESSAGE(ContainsUiPoint(rect, {40, 40, 0, 0}, {12.0F, 12.0F}), "[ui-frame-pick]");
    CHECK_FALSE_MESSAGE(ContainsUiPoint(rect, {40, 40, 0, 0}, {168.0F, 12.0F}), "[ui-frame-pick]");
    // Below the middle and still cut off by the top left corner's curve, which is as tall as the element.
    CHECK_FALSE_MESSAGE(ContainsUiPoint(rect, {40, 40, 0, 0}, {10.5F, 35.0F}), "[ui-frame-pick] longer than half a side");
    CHECK(ContainsUiPoint(rect, {40, 40, 0, 0}, {10.5F, 49.0F}));
    CHECK(ContainsUiPoint(rect, {40, 40, 0, 0}, {50.0F, 10.0F}));
    CHECK_FALSE(ContainsUiPoint(rect, {0, 0, 20, 0}, {168.0F, 48.0F}));
    CHECK_FALSE(ContainsUiPoint(rect, {0, 0, 0, 20}, {12.0F, 48.0F}));
    CHECK(ContainsUiPoint(rect, {0, 0, 20, 0}, {12.0F, 48.0F}));
    // Within the curve of a corner at the bottom.
    CHECK_MESSAGE(ContainsUiPoint(rect, {0, 0, 20, 0}, {160.0F, 40.0F}), "[ui-frame-pick]");
    CHECK_MESSAGE(ContainsUiPoint(rect, {0, 0, 0, 20}, {20.0F, 40.0F}), "[ui-frame-pick]");
    CHECK(ContainsUiPoint(rect, {0, 0, 0, 0}, {10.0F, 10.0F}));
    CHECK_FALSE(ContainsUiPoint(rect, {0, 0, 0, 0}, {170.0F, 20.0F}));
}

TEST_CASE("ui_picking: the pointer goes past a round corner to what is under it; the corners are those drawn") {
    const auto document = [](const std::string_view radius) {
        return Document("[200, 100]", "", R"({"type": "panel", "id": "back", "color": {"color": "red"}}, {"type": "button", "id": "tab",
            "action": "go", "text": {"literal": ""}, "background": {"normal": "blue"}, )" + std::string(radius) + At("[10, 10]", "[80, 20]") + "}");
    };
    UiWorld ui(document(R"("radius": [20, 20, 0, 0], )"), "main", {400.0F, 200.0F}, UiSupport::TextWithFont());
    const auto top = [&](const float x, const float y) {
        ui.Move(x, y);
        REQUIRE(ui.Compose({}));
        REQUIRE(ui.Compose({}));
        const std::vector<std::string> hovered = ui.Hovered();
        REQUIRE_FALSE(hovered.empty());
        return hovered.front();
    };
    CHECK_MESSAGE(top(22.0F, 22.0F) == "back", "[ui-frame-pick] the corner");
    CHECK_MESSAGE(top(100.0F, 40.0F) == "tab", "[ui-frame-pick] the middle");
    CHECK_MESSAGE(top(22.0F, 58.0F) == "tab", "[ui-frame-pick] a square corner");
    ui.Show(document(""));
    static_cast<void>(top(100.0F, 40.0F));
    CHECK_MESSAGE(top(22.0F, 22.0F) == "tab", "[ui-frame-pick] square now");
}

// The cost of a page full of round frames (ui-frame-declaration, section 6.4): told, not held to a number here, as a CI
// machine's time is not steady.
TEST_CASE("ui_render: the time 200 round frames take, from composing the draw list to the pass") {
    std::string children;
    for (int i = 0; i < 200; ++i) {
        if (i != 0) children += ", ";
        children += R"({"type": "panel", "id": "p)" + std::to_string(i) + R"(", "color": {"color": "blue"}, "radius": 12, "border": {"width": 2, "color": {"color": "red"}}, )" +
                    At("[" + std::to_string(i % 20 * 90) + ", " + std::to_string(i / 20 * 100) + "]", "[80, 80]") + "}";
    }
    UiWorld ui(Document("[1920, 1080]", "", children), "main", {1920.0F, 1080.0F}, UiSupport::TextWithFont());
    REQUIRE(ui.Compose({}));
    std::vector<UiLaidOutElement> elements;
    for (const GYO::Kernel::EntityId id : ui.World().Entities()) {
        const UiNode* node = ui.World().Get<UiNode>(id);
        const UiComputedNode* computed = ui.World().Get<UiComputedNode>(id);
        if (node == nullptr || computed == nullptr || !computed->shown) continue;
        elements.push_back({node->element.get(), computed->boundsPixels, computed->clipPixels, ui.World().Get<UiNodeReads>(id), id,
                            nullptr, false, false, computed->radiusPixels});
    }
    REQUIRE(elements.size() == 200);
    const UiAppearance appearance = *ui.World().Resource<UiAppearance>();
    double best = 1e9;
    std::size_t bytes = 0;
    for (int run = 0; run < 50; ++run) {
        R::Pass2D pass;
        const auto start = std::chrono::steady_clock::now();
        const auto frame = ComposeUiNodes(ui.State(), elements, appearance, ui.Text());
        REQUIRE(frame);
        U::AppendUiDrawList(frame.value().drawList, {}, U::UiAtlasTextures{}, pass);
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        bytes = pass.vertices.size() * sizeof(R::Vertex2D) + pass.indices.size() * sizeof(std::uint32_t);
    }
    MESSAGE("200 frames, radius 12, border 2: " << best << " ms (best of 50), " << bytes << " bytes");
    CHECK(bytes > 0);
}

} // namespace GYO::Test::Ui
