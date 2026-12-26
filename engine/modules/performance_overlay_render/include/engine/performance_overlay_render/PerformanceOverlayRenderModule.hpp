#pragma once

// performance_overlay_render (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the graph of
// world_performance_overlay's frame intervals, in the World that draws (render_world with extractFrom, as ui_render;
// default=no: a product lists it). Each frame its extract System copies the source World's PerformanceOverlayGraph into
// its own ExtractedPerformanceOverlayGraph, and, while it is shown, it queues one 2D pass in the Overlay phase of the
// overlay root's camera (CameraPasses), right after ui_render's QueueUiPasses: the graph lies over the box ui_render
// draws for the root, and camera_render's ComposeCameraPasses puts it where the camera's passes go.
//
// The pass draws on the camera's viewport in the design units of the overlay's document (PerformanceOverlayGraph::view),
// so the graph lies in the band its box leaves for it. One bar per frame interval, newest on the right, as Bevy's frame
// time graph (bevy_dev_tools frame_time_graph): its height on a log2 scale from the fastest to the slowest of the
// graph's scale, its colour from green to red as the interval nears the slowest.

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"

namespace GYO::Engine::PerformanceOverlayRender {

// performance_overlay_render's Resource: this frame's graph, as the extract saw it.
struct ExtractedPerformanceOverlayGraph final {
    static constexpr bool kInSummary = false;
    PerformanceOverlay::PerformanceOverlayGraph graph;
};

class PerformanceOverlayRenderModule final : public Orchestration::Module {
public:
    PerformanceOverlayRenderModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::PerformanceOverlayRender
