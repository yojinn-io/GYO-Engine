#pragma once

// The pass performance_overlay_render draws: a pure function, no World.

#include <optional>

#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::PerformanceOverlayRender::Detail {

// The graph's pass in the camera's Overlay phase: on the camera's viewport, in its pixels; one bar per interval in the
// colour of its FrameLevel, then the target line, all in the document's colours and one draw of the white texture (the
// band under them is the document's own "graph" element). nullopt when the graph is not shown, has no area or the
// camera's viewport has no size.
[[nodiscard]] std::optional<Render::Pass2D> GraphPass(const PerformanceOverlay::PerformanceOverlayGraph& graph,
                                                      const Render::ExtractedCamera& camera);

} // namespace GYO::Engine::PerformanceOverlayRender::Detail
