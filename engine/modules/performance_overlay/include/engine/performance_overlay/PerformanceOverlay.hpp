#pragma once

// performance_overlay (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the performance overlay's data, a
// library as ui is to world_ui and ui_render. world_performance_overlay (the World the UI lives in) measures the frame
// intervals and shows them through a gyo.ui document, its own or the author's, with the lines the author gives;
// performance_overlay_render (the World that draws) draws their graph from PerformanceOverlayGraph. As Bevy's
// FpsOverlayPlugin with its FpsOverlayConfig (bevy_dev_tools fps_overlay.rs): the options give the start, the author
// changes the Resource at any time.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/asset/AssetLoadFailure.hpp"
#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/os/OSError.hpp"
#include "engine/performance_overlay/FrameIntervals.hpp"

namespace GYO::Engine::PerformanceOverlay {

// ProductDescription::options (world_performance_overlay reads them in Configure); none given: these defaults.
struct PerformanceOverlayOptions final {
    // PerformanceOverlayConfig::visible of a World it joins that is not given one by the World it replaces.
    bool visible = true;
    // The font of the engine's own document: a font asset's id in world_asset's catalog (the engine has no font of its
    // own), loaded as any asset is (Bevy's FpsOverlayConfig::text_config, a Handle<Font>). Not read with a document.
    std::string font;
    // The author's gyo.ui document in place of the engine's: a "ui" asset's id in world_asset's catalog (its fonts
    // are its own). Empty: the engine's document (world_performance_overlay's data/performance_overlay.ui.json).
    std::string document;
};

// The author's, at any time (read each frame); carried to the World that replaces this one. Bevy's FpsOverlayConfig
// (enabled, refresh_interval, frame_time_graph_config).
struct PerformanceOverlayConfig final {
    static constexpr bool kInSummary = false;
    bool visible = true;
    // How often the numbers are written, in nanoseconds of real time (Bevy's default 100 ms).
    std::int64_t refreshNanoseconds = 100'000'000;
    // What a frame is measured against (FrameLevelOf) and the graph's scale (Bevy's FrameTimeGraphConfig): a frame at
    // targetFps * kFastestOverTarget or faster has the least bar, one at minFps or slower the whole height; between, a
    // log2 scale.
    double targetFps = 60.0;
    double minFps = 30.0;
};

// How a frame interval stands against the config: good at the target (with kTargetSlack for a display's jitter), bad
// slower than minFps, warn between. The document colours each as it chooses.
enum class FrameLevel : std::uint8_t { Good, Warn, Bad };

// A frame up to this share slower than 1 / targetFps is still good: a VSync'd interval wanders around the target, and
// a 59.94 Hz display never quite reaches 60.
inline constexpr double kTargetSlack = 1.05;
// The graph's fastest frame rate against the target (Bevy's frame_time_graph: target_fps * 1.2).
inline constexpr double kFastestOverTarget = 1.2;

[[nodiscard]] FrameLevel FrameLevelOf(double seconds, double targetSeconds, double slowestSeconds) noexcept;
// "good", "warn", "bad": the values of the document's level enum bindings (kFrameLevelBinding, kMaxLevelBinding).
[[nodiscard]] const char* FrameLevelName(FrameLevel level) noexcept;

// One line the author adds (the GPU's, the window's): a label and its value; an empty value leaves the line to the
// label.
struct PerformanceOverlayLine final {
    std::string label;
    std::string value;

    friend bool operator==(const PerformanceOverlayLine&, const PerformanceOverlayLine&) = default;
};

// The lines the author adds under the numbers, every one handed to the document (how many it shows is its own).
struct PerformanceOverlayLines final {
    static constexpr bool kInSummary = false;
    std::vector<PerformanceOverlayLine> lines;
};

// The frame intervals measured, shown or not; carried to the World that replaces this one.
struct PerformanceOverlayHistory final {
    static constexpr bool kInSummary = false;
    FrameIntervals intervals;
};

// Why it shows less than it was asked to. Its font or its document asset was refused or did not load (the Handle's
// failure, as AssetView::Failure gives it; world_performance_overlay holds the Handle, so no one else sees a refused
// request): nothing is shown. Or the document has a "graph" element but not every colour the graph is drawn in
// (kGraphColours): the rest is shown, the graph is not. Or the OS could not tell the process's memory
// (OS::Process::ResidentMemoryBytes): the memory reads "n/a", the rest is shown. None: it shows all, or is still
// loading. The author reads it and chooses what to do; the overlay goes on.
struct PerformanceOverlayFailure final {
    static constexpr bool kInSummary = false;
    std::optional<Asset::AssetLoadFailure> asset;
    // The colours the document lacks, by name.
    std::vector<std::string> missingColours;
    // The OS's error of the last read of the memory; none once a read succeeds.
    std::optional<OS::OSError> memory;
};

// On the overlay's root entity (its UiRoot): what tells it from the author's roots.
struct PerformanceOverlayRoot final {
    static constexpr bool kInSummary = false;
};

// The graph's colours, from the document's "colors" (kGraphColours), as gyo.ui keeps them: linear red, green, blue
// and alpha, in 0 to 1.
struct GraphColours final {
    Math::Vec4 good{};
    Math::Vec4 warn{};
    Math::Vec4 bad{};
    Math::Vec4 target{};
};

// What performance_overlay_render draws (world_performance_overlay writes it in the Last stage; not shown: shown
// false): over which camera, where (the document's "graph" element as laid out, in pixels of the camera's viewport),
// its scale and target in seconds, its colours and the intervals.
struct PerformanceOverlayGraph final {
    static constexpr bool kInSummary = false;
    bool shown = false;
    std::uint64_t camera = 0;
    Math::Rect area{};
    double fastestSeconds = 0.0;
    double targetSeconds = 0.0;
    double slowestSeconds = 0.0;
    GraphColours colours;
    FrameIntervals intervals;
};

// The contract between world_performance_overlay and a document (docs/architecture/target/v2/performance-overlay.zh-Hant.md,
// section 2): the canvas shown, the bindings written (every one; a document reads those it declares), the element the
// graph is drawn over and the colours it is drawn in.
inline constexpr const char* kCanvas = "overlay";
inline constexpr const char* kFpsBinding = "fps";
inline constexpr const char* kFrameBinding = "frame";
inline constexpr const char* kMaxBinding = "max";
inline constexpr const char* kMemoryBinding = "memory";
// Enums of FrameLevelName's values: the mean frame's (the frame rate's too) and the slowest frame's.
inline constexpr const char* kFrameLevelBinding = "frame_level";
inline constexpr const char* kMaxLevelBinding = "max_level";
// A list whose items have the fields of these the document declares for it.
inline constexpr const char* kLinesBinding = "lines";
inline constexpr const char* kLabelField = "label";
inline constexpr const char* kValueField = "value";
inline constexpr const char* kGraphElement = "graph";
inline constexpr const char* kGraphGoodColour = "graph_good";
inline constexpr const char* kGraphWarnColour = "graph_warn";
inline constexpr const char* kGraphBadColour = "graph_bad";
inline constexpr const char* kGraphTargetColour = "graph_target";
inline constexpr const char* kGraphColours[] = {kGraphGoodColour, kGraphWarnColour, kGraphBadColour, kGraphTargetColour};

// Over every root of the author's on its camera, with room left above it (Bevy's FPS_OVERLAY_ZINDEX = i32::MAX - 32).
inline constexpr std::int32_t kOverlayOrder = INT32_MAX - 32;
// The least height of a bar, in pixels: a frame faster than the scale's fastest is still seen.
inline constexpr float kLeastBarHeight = 1.0F;
// The target line's thickness, in pixels.
inline constexpr float kTargetLineThickness = 1.0F;

} // namespace GYO::Engine::PerformanceOverlay
