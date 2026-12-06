#include "OverlayDocument.hpp"

#include <string>

#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

namespace GYO::Engine::WorldPerformanceOverlay::Detail {

namespace {

using PerformanceOverlay::kMaxLines;

// In whole design units (the canvas is 1280 x 720, as every gyo.ui document of the engine's). The box is anchored to
// the canvas's top-right corner; what is in it, to the box's top-left corner.
constexpr int kDesignWidth = 1280;
constexpr int kDesignHeight = 720;
constexpr int kMargin = 8;
constexpr int kPadding = 8;
constexpr int kGap = 4;
constexpr int kBoxWidth = 304;
constexpr int kInnerWidth = kBoxWidth - 2 * kPadding;
constexpr int kSummaryY = kGap;
constexpr int kSummaryHeight = 22;
constexpr int kSummaryPoints = 16;
constexpr int kGraphY = kSummaryY + kSummaryHeight + kGap;
constexpr int kGraphHeight = 56;
constexpr int kLinesY = kGraphY + kGraphHeight + kGap + kPadding / 2;
constexpr int kLineStep = 17;
constexpr int kLineHeight = 16;
constexpr int kLinePoints = 13;
constexpr int kLinesHeight = kLineStep * static_cast<int>(kMaxLines);
constexpr int kBoxHeight = kLinesY + kLinesHeight + kPadding;

std::string N(const int value) { return std::to_string(value); }

// A rect anchored to its parent's top-left corner.
std::string InBox(const int x, const int y, const int width, const int height) {
    return R"({"anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [)" + N(x) + ", " + N(y) +
           R"(], "size_delta": [)" + N(width) + ", " + N(height) + "]}";
}

std::string Json() {
    const std::string box = R"({"anchor_min": [1, 0], "anchor_max": [1, 0], "pivot": [1, 0], "position": [)" + N(-kMargin) +
                            ", " + N(kMargin) + R"(], "size_delta": [)" + N(kBoxWidth) + ", " + N(kBoxHeight) + "]}";
    const std::string line = R"({"anchor_min": [0, 0], "anchor_max": [1, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [0, )" +
                             N(kLineHeight) + "]}";
    return R"({"schema": "gyo.ui", "version": 3,
 "design_canvas": {"size": [)" + N(kDesignWidth) + ", " + N(kDesignHeight) + R"(], "scale_mode": "fit"},
 "fonts": {"overlay": ")" + std::string(kFontId) + R"("}, "default_font": "overlay",
 "colors": {"none": "#00000000", "box": "#000000A8", "text": "#FFFFFFFF", "muted": "#C8D2DCFF"},
 "actions": [],
 "bindings": [
  {"id": ")" + std::string(kSummaryBinding) + R"(", "type": "string", "preview": "60.0 FPS  16.7 ms  max 33.4 ms"},
  {"id": ")" + std::string(kLinesBinding) + R"(", "type": "list<object>", "item_fields": {")" + std::string(kLineField) +
           R"(": "string"}, "preview": []}
 ],
 "canvases": [
  {"id": ")" + std::string(kCanvas) + R"(", "backdrop_color": "none", "focus_order": [], "children": [
   {"type": "panel", "id": "box", "rect": )" + box + R"(, "color": {"color": "box"}, "children": [
    {"type": "text", "id": "summary", "rect": )" + InBox(kPadding, kSummaryY, kInnerWidth, kSummaryHeight) +
           R"(, "text": {"binding": ")" + std::string(kSummaryBinding) + R"("}, "point_size": )" + N(kSummaryPoints) +
           R"(, "text_color": {"color": "text"}, "vertical_align": "center", "text_overflow": "ellipsis"},
    {"type": "fixed_step_list", "id": "lines", "rect": )" + InBox(kPadding, kLinesY, kInnerWidth, kLinesHeight) +
           R"(, "binding": ")" + std::string(kLinesBinding) + R"(", "max_items": )" + N(static_cast<int>(kMaxLines)) +
           R"(, "item_step": [0, )" + N(kLineStep) + R"(], "template": [
     {"type": "text", "id": "line", "rect": )" + line + R"(, "text": {"item_field": ")" + std::string(kLineField) +
           R"("}, "point_size": )" + N(kLinePoints) + R"(, "text_color": {"color": "muted"}, "vertical_align": "center",
      "text_overflow": "ellipsis"}
    ]}
   ]}
  ]}
 ]})";
}

} // namespace

Math::Vec2 DesignSize() noexcept { return {static_cast<float>(kDesignWidth), static_cast<float>(kDesignHeight)}; }

Math::Rect GraphArea() noexcept {
    constexpr int kBoxX = kDesignWidth - kMargin - kBoxWidth;
    return {static_cast<float>(kBoxX + kPadding), static_cast<float>(kMargin + kGraphY), static_cast<float>(kInnerWidth),
            static_cast<float>(kGraphHeight)};
}

Ui::UiResult<std::shared_ptr<const Ui::UiDocument>> MakeOverlayDocument() {
    auto parsed = Ui::UiDocumentCodec::Parse(Json(), "performance_overlay");
    if (!parsed) return Base::Err(std::move(parsed.error()));
    return std::make_shared<const Ui::UiDocument>(std::move(*parsed));
}

} // namespace GYO::Engine::WorldPerformanceOverlay::Detail
