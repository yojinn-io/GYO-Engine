#pragma once

// performance_overlay_render (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the graph of
// world_performance_overlay's frame intervals, in the World that draws (render_world; default=no: a product lists it).
// Each frame it reads PerformanceOverlayGraph (performance_overlay's) -- from the source World in the extract schedule
// when the World extracts, else from the World itself, which then carries world_performance_overlay too -- and, while it is shown, queues one 2D pass over
// everything the frame drew, in its stage kPerformanceOverlayStage right before render_world's Submit.
//
// The pass draws in the overlay root's viewport, in the design units of its document (the design canvas fitted as ui
// fits it, Ui::FitDesignCanvas), so the graph lies in the band its box leaves for it. One bar per frame interval,
// newest on the right, as Bevy's frame time graph (bevy_dev_tools frame_time_graph): its height on a log2 scale from
// kGraphFastest to kGraphSlowest, its colour from green to red as the interval nears kGraphSlowest.

#include <string_view>

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::PerformanceOverlayRender {

// The graph's scale, in seconds: Bevy's FrameTimeGraphConfig::target_fps(60) (dt_min = 1 / (60 * 1.2)) and min_fps 30.
inline constexpr double kGraphFastest = 1.0 / (60.0 * 1.2);
inline constexpr double kGraphSlowest = 1.0 / 30.0;
// The least height of a bar, in design units: a frame faster than kGraphFastest is still seen.
inline constexpr float kLeastBarHeight = 1.0F;
// The stage it inserts before render_world's kSubmitStage, in render_world's schedule.
inline constexpr std::string_view kPerformanceOverlayStage = "PerformanceOverlay";

class PerformanceOverlayRenderModule final : public Orchestration::Module {
public:
    PerformanceOverlayRenderModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::PerformanceOverlayRender
