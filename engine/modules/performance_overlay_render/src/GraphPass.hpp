#pragma once

// The pass performance_overlay_render draws: a pure function, no World.

#include <optional>

#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::PerformanceOverlayRender::Detail {

// The graph's pass on the main target: in the root's viewport, view units the design units; the band under the bars
// (half-transparent black), then one bar per interval, all one draw of the white texture. nullopt when the graph is not
// shown or the viewport has no size.
[[nodiscard]] std::optional<Render::Pass2D> GraphPass(const PerformanceOverlay::PerformanceOverlayGraph& graph);

} // namespace GYO::Engine::PerformanceOverlayRender::Detail
