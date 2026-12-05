#pragma once

// The frame intervals performance_overlay keeps (docs/architecture/target/v2/performance-overlay.zh-Hant.md): the last
// kHistoryFrames of them, oldest first, as Bevy's FrameTimeDiagnosticsPlugin keeps the frame time's history
// (bevy_diagnostic lib.rs DEFAULT_MAX_HISTORY_LENGTH = 120). Plain data, no World.

#include <array>
#include <cstddef>
#include <cstdint>

namespace GYO::Engine::PerformanceOverlay {

// How many frame intervals are kept.
inline constexpr std::size_t kHistoryFrames = 120;

class FrameIntervals final {
public:
    // Adds one interval, in nanoseconds, dropping the oldest when kHistoryFrames are kept. 0 or less is not a frame
    // interval (a World's first frame has no previous one) and is not added.
    void Push(std::int64_t nanoseconds) noexcept;

    [[nodiscard]] std::size_t Size() const noexcept { return size_; }
    // The index-th interval kept, oldest first (index < Size()).
    [[nodiscard]] std::int64_t At(std::size_t index) const noexcept;

    // Over the intervals kept; 0 when none is kept.
    [[nodiscard]] double MeanMilliseconds() const noexcept;
    [[nodiscard]] double MaxMilliseconds() const noexcept;
    // Frames per second at the mean interval.
    [[nodiscard]] double FramesPerSecond() const noexcept;

    friend bool operator==(const FrameIntervals& a, const FrameIntervals& b) noexcept;

private:
    std::array<std::int64_t, kHistoryFrames> values_{};
    // Where the oldest is, and how many are kept.
    std::size_t first_ = 0;
    std::size_t size_ = 0;
};

} // namespace GYO::Engine::PerformanceOverlay
