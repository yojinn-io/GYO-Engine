#pragma once

// The pass performance_overlay_render draws: a pure function, no World.

#include <optional>

#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::PerformanceOverlayRender::Detail {

// The graph's pass in the camera's Overlay phase: on the camera's viewport, view units the overlay's design units
// (graph.view); the band under the bars (half-transparent black), then one bar per interval, all one draw of the white
// texture. nullopt when the graph is not shown or the camera's viewport has no size.
[[nodiscard]] std::optional<Render::Pass2D> GraphPass(const PerformanceOverlay::PerformanceOverlayGraph& graph,
                                                      const Render::ExtractedCamera& camera);

} // namespace GYO::Engine::PerformanceOverlayRender::Detail
