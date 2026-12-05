#include "OverlayDocument.hpp"

#include <string>

#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

namespace GYO::Engine::WorldPerformanceOverlay::Detail {

namespace {

using PerformanceOverlay::kLines;

// The box and what is in it, in design units (the canvas is 1280 x 720, as every gyo.ui document of the engine's).
constexpr float kDesignWidth = 1280.0F;
constexpr float kDesignHeight = 720.0F;
constexpr float kMargin = 8.0F;
constexpr float kPadding = 8.0F;
constexpr float kBoxWidth = 304.0F;
constexpr float kSummaryHeight = 22.0F;
constexpr float kSummaryPoints = 16.0F;
constexpr float kGraphHeight = 56.0F;
constexpr float kGap = 4.0F;
constexpr float kLineStep = 17.0F;
constexpr float kLineHeight = 16.0F;
constexpr float kLinePoints = 13.0F;

constexpr float kBoxX = kDesignWidth - kMargin - kBoxWidth;
constexpr float kBoxY = kMargin;
constexpr float kInnerX = kBoxX + kPadding;
constexpr float kInnerWidth = kBoxWidth - 2.0F * kPadding;
constexpr float kSummaryY = kBoxY + kGap;
constexpr float kGraphY = kSummaryY + kSummaryHeight + kGap;
constexpr float kLinesY = kGraphY + kGraphHeight + kGap + kPadding / 2.0F;
constexpr float kLinesHeight = kLineStep * static_cast<float>(kLines);
constexpr float kBoxHeight = kLinesY + kLinesHeight + kPadding - kBoxY;

std::string Number(const float value) { return std::to_string(static_cast<int>(value)); }

// A rect anchored to the canvas's top-left corner, as the engine's other documents place theirs.
std::string Rect(const float x, const float y, const float width, const float height) {
    return R"({"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [)" + Number(x) + ", " + Number(y) +
           R"(], "size_delta": [)" + Number(width) + ", " + Number(height) + "]}";
}

std::string Json() {
    std::string json = R"({"schema": "gyo.ui", "version": 1,
 "design_canvas": {"size": [)" + Number(kDesignWidth) + ", " + Number(kDesignHeight) + R"(], "scale_mode": "fit"},
 "fonts": {"overlay": ")" + std::string(kFontId) + R"("}, "default_font": "overlay",
 "colors": {"none": "#00000000", "box": "#000000A8", "text": "#FFFFFFFF", "muted": "#C8D2DCFF"},
 "actions": [],
 "bindings": [
  {"id": ")" + std::string(kSummaryBinding) + R"(", "type": "string", "preview": "60.0 FPS  16.7 ms  max 33.4 ms"},
  {"id": ")" + std::string(kLinesBinding) + R"(", "type": "list<object>", "item_fields": {")" + std::string(kLineField) +
                       R"(": "string"}, "preview": []}
 ],
 "canvases": [
  {"id": ")" + std::string(kShownCanvas) + R"(", "backdrop_color": "none", "focus_order": [], "children": [
   {"type": "panel", "id": "box", "rect": )" + Rect(kBoxX, kBoxY, kBoxWidth, kBoxHeight) + R"(, "color": {"color": "box"}},
   {"type": "text", "id": "summary", "rect": )" + Rect(kInnerX, kSummaryY, kInnerWidth, kSummaryHeight) +
                       R"(, "text": {"binding": ")" + std::string(kSummaryBinding) + R"("}, "point_size": )" + Number(kSummaryPoints) +
                       R"(, "text_color": {"color": "text"}, "vertical_align": "center"},
   {"type": "fixed_step_list", "id": "lines", "rect": )" + Rect(kInnerX, kLinesY, kInnerWidth, kLinesHeight) +
                       R"(, "binding": ")" + std::string(kLinesBinding) + R"(", "max_items": )" + std::to_string(kLines) +
                       R"(, "item_step": [0, )" + Number(kLineStep) + R"(], "template": [
    {"type": "text", "id": "line", "rect": {"anchor_min": [0, 0], "anchor_max": [1, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [0, )" +
                       Number(kLineHeight) + R"(]}, "text": {"item_field": ")" + std::string(kLineField) + R"("}, "point_size": )" +
                       Number(kLinePoints) + R"(, "text_color": {"color": "muted"}, "vertical_align": "center"}
   ]}
  ]},
  {"id": ")" + std::string(kHiddenCanvas) + R"(", "backdrop_color": "none", "focus_order": [], "children": []}
 ]})";
    return json;
}

} // namespace

Math::Vec2 DesignSize() noexcept { return {kDesignWidth, kDesignHeight}; }

Math::Rect GraphArea() noexcept { return {kInnerX, kGraphY, kInnerWidth, kGraphHeight}; }

Ui::UiResult<std::shared_ptr<const Ui::UiDocument>> MakeOverlayDocument() {
    auto parsed = Ui::UiDocumentCodec::Parse(Json(), "performance_overlay");
    if (!parsed) return Base::Err(std::move(parsed.error()));
    return std::make_shared<const Ui::UiDocument>(std::move(*parsed));
}

} // namespace GYO::Engine::WorldPerformanceOverlay::Detail
