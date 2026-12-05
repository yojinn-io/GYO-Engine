#pragma once

// performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the performance overlay's data, a
// library as ui is to world_ui and ui_render. world_performance_overlay (the World the UI lives in) measures the frame
// intervals and shows them in a box in the top-right corner of the screen, with the lines the author gives;
// performance_overlay_render (the World that draws) draws their graph from PerformanceOverlayGraph. As Bevy's
// FpsOverlayPlugin with its FpsOverlayConfig (bevy_dev_tools fps_overlay.rs): the options give the start, the author
// changes the Resource at any time.

#include <climits>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/performance_overlay/FrameIntervals.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::PerformanceOverlay {

// ProductDescription::options (world_performance_overlay reads them); none given: these defaults (and no font: PO-E1).
struct PerformanceOverlayOptions final {
    // PerformanceOverlayConfig::visible in each World it joins, from its first frame.
    bool visible = true;
    // The font of its text: a relative content path under world_asset's AssetOptions::contentRoot.
    std::string font;
};

// Shown or not (the author's, at any time; read each frame).
struct PerformanceOverlayConfig final {
    static constexpr bool kInSummary = false;
    bool visible = true;
};

// Lines the author adds under the numbers (the GPU's, the window's); the first kLines are shown.
struct PerformanceOverlayLines final {
    static constexpr bool kInSummary = false;
    std::vector<std::string> lines;
};

// What performance_overlay_render draws (world_performance_overlay writes it in the Last stage; not shown: shown false). The root's viewport on the
// target and the design canvas fitted in it as ui fits it (Ui::FitDesignCanvas), the graph's area in design units.
struct PerformanceOverlayGraph final {
    static constexpr bool kInSummary = false;
    bool shown = false;
    Math::Vec2 viewportPosition{};
    Ui::UiViewport viewport{};
    Math::Vec2 designSize{};
    Math::Rect area{};
    FrameIntervals intervals;
};

inline constexpr std::size_t kLines = 8;
// Over every root of the author's on its camera, with room left above it (Bevy's FPS_OVERLAY_ZINDEX = i32::MAX - 32).
inline constexpr std::int32_t kOverlayOrder = INT32_MAX - 32;
// How often the numbers are written (Bevy's FpsOverlayConfig::refresh_interval default, 100 ms).
inline constexpr std::int64_t kRefreshNanoseconds = 100'000'000;

} // namespace GYO::Engine::PerformanceOverlay
