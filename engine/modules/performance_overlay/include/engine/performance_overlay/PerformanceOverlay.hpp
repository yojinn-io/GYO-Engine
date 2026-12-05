#pragma once

// performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the performance overlay's data, a
// library as ui is to world_ui and ui_render. world_performance_overlay (the World the UI lives in) measures the frame
// intervals and shows them in a box in the top-right corner of the screen, with the lines the author gives;
// performance_overlay_render (the World that draws) draws their graph from PerformanceOverlayGraph. As Bevy's
// FpsOverlayPlugin with its FpsOverlayConfig (bevy_dev_tools fps_overlay.rs): the options give the start, the author
// changes the Resource at any time.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/math/geometry/Rect.hpp"
#include "engine/performance_overlay/FrameIntervals.hpp"

namespace GYO::Engine::PerformanceOverlay {

// ProductDescription::options (world_performance_overlay reads them in Build); none given: these defaults.
struct PerformanceOverlayOptions final {
    // PerformanceOverlayConfig::visible of a World it joins that is not given one by the World it replaces.
    bool visible = true;
    // The font of its text: a font asset's id in world_asset's catalog (the engine has no font of its own), loaded
    // as any asset is (Bevy's FpsOverlayConfig::text_config, a Handle<Font>).
    std::string font;
};

// The author's, at any time (read each frame); carried to the World that replaces this one. Bevy's FpsOverlayConfig
// (enabled, refresh_interval, frame_time_graph_config).
struct PerformanceOverlayConfig final {
    static constexpr bool kInSummary = false;
    bool visible = true;
    // How often the numbers are written, in nanoseconds of real time (Bevy's default 100 ms).
    std::int64_t refreshNanoseconds = 100'000'000;
    // The graph's scale (Bevy's FrameTimeGraphConfig): a frame at targetFps * 1.2 or faster has the least bar, one at
    // minFps or slower the whole height; between, a log2 scale. The colour goes from green to red as the interval
    // nears 1 / minFps.
    double targetFps = 60.0;
    double minFps = 30.0;
};

// Lines the author adds under the numbers (the GPU's, the window's); the first kMaxLines are shown.
struct PerformanceOverlayLines final {
    static constexpr bool kInSummary = false;
    std::vector<std::string> lines;
};

// The frame intervals measured, shown or not; carried to the World that replaces this one.
struct PerformanceOverlayHistory final {
    static constexpr bool kInSummary = false;
    FrameIntervals intervals;
};

// Why it shows nothing though it is shown: its font asset was refused or did not load (the Handle's failure, as
// AssetView::Failure gives it; world_performance_overlay holds the Handle, so no one else sees a refused request).
// None: it shows, or the font is still loading. The author reads it.
struct PerformanceOverlayFontFailure final {
    static constexpr bool kInSummary = false;
    std::optional<Asset::AssetLoadFailure> failure;
};

// On the overlay's root entity (its UiRoot): what tells it from the author's roots.
struct PerformanceOverlayRoot final {
    static constexpr bool kInSummary = false;
};

// What performance_overlay_render draws (world_performance_overlay writes it in the Last stage; not shown: shown
// false): over which camera, the design canvas's rectangle stretched over the camera's viewport (as ui fits it), the
// graph's area in those units, its scale in seconds and the intervals.
struct PerformanceOverlayGraph final {
    static constexpr bool kInSummary = false;
    bool shown = false;
    std::uint64_t camera = 0;
    Math::Rect view{};
    Math::Rect area{};
    double fastestSeconds = 0.0;
    double slowestSeconds = 0.0;
    FrameIntervals intervals;
};

inline constexpr std::size_t kMaxLines = 8;
// Over every root of the author's on its camera, with room left above it (Bevy's FPS_OVERLAY_ZINDEX = i32::MAX - 32).
inline constexpr std::int32_t kOverlayOrder = INT32_MAX - 32;
// The least height of a bar, in design units: a frame faster than the scale's fastest is still seen.
inline constexpr float kLeastBarHeight = 1.0F;

} // namespace GYO::Engine::PerformanceOverlay
