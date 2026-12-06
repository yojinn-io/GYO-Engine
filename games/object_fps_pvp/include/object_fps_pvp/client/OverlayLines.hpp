#pragma once

// The lines the Client adds to the engine's performance overlay (performance_overlay's PerformanceOverlayLines).

#include "engine/performance_overlay/PerformanceOverlay.hpp"

#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// The GPU's lines: its name alone ("?" when the driver does not say it; a line of its own, as Metal HUD's device line)
// and the driver ("vulkan", "direct3d12", "metal") on a line of its own, as Godot's system information keeps the driver
// apart from the adapter's name. A name longer than the overlay's row is cut at its end; the driver is seen whatever
// the name.
[[nodiscard]] std::vector<GYO::Engine::PerformanceOverlay::PerformanceOverlayLine> GpuLines(std::string_view device,
                                                                                         std::string_view driver);

} // namespace object_fps_pvp::client
