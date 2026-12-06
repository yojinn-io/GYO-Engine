#include "engine/performance_overlay/PerformanceOverlay.hpp"

namespace GYO::Engine::PerformanceOverlay {

FrameLevel FrameLevelOf(const double seconds, const double targetSeconds, const double slowestSeconds) noexcept {
    if (seconds > slowestSeconds) return FrameLevel::Bad;
    if (seconds <= targetSeconds * kTargetSlack) return FrameLevel::Good;
    return FrameLevel::Warn;
}

const char* FrameLevelName(const FrameLevel level) noexcept {
    switch (level) {
    case FrameLevel::Good: return "good";
    case FrameLevel::Warn: return "warn";
    case FrameLevel::Bad: return "bad";
    }
    return "bad";
}

} // namespace GYO::Engine::PerformanceOverlay
