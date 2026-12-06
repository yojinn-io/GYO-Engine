#include "object_fps_pvp/client/OverlayLines.hpp"

#include <string>

namespace object_fps_pvp::client {

std::vector<GYO::Engine::PerformanceOverlay::PerformanceOverlayLine> GpuLines(const std::string_view device,
                                                                          const std::string_view driver) {
    return {{device.empty() ? std::string("?") : std::string(device), std::string()}, {"Driver", std::string(driver)}};
}

} // namespace object_fps_pvp::client
