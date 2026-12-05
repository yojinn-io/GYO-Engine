#include "engine/performance_overlay/FrameIntervals.hpp"

#include <algorithm>

namespace GYO::Engine::PerformanceOverlay {

namespace {
constexpr double kNanosecondsPerMillisecond = 1'000'000.0;
} // namespace

void FrameIntervals::Push(const std::int64_t nanoseconds) noexcept {
    if (nanoseconds <= 0) return;
    if (size_ < kHistoryFrames) {
        values_[(first_ + size_) % kHistoryFrames] = nanoseconds;
        ++size_;
        return;
    }
    values_[first_] = nanoseconds;
    first_ = (first_ + 1) % kHistoryFrames;
}

std::int64_t FrameIntervals::At(const std::size_t index) const noexcept { return values_[(first_ + index) % kHistoryFrames]; }

double FrameIntervals::MeanMilliseconds() const noexcept {
    if (size_ == 0) return 0.0;
    std::int64_t sum = 0;
    for (std::size_t i = 0; i < size_; ++i) sum += At(i);
    return static_cast<double>(sum) / static_cast<double>(size_) / kNanosecondsPerMillisecond;
}

double FrameIntervals::MaxMilliseconds() const noexcept {
    std::int64_t most = 0;
    for (std::size_t i = 0; i < size_; ++i) most = std::max(most, At(i));
    return static_cast<double>(most) / kNanosecondsPerMillisecond;
}

double FrameIntervals::FramesPerSecond() const noexcept {
    const double mean = MeanMilliseconds();
    return mean > 0.0 ? 1000.0 / mean : 0.0;
}

bool operator==(const FrameIntervals& a, const FrameIntervals& b) noexcept {
    if (a.size_ != b.size_) return false;
    for (std::size_t i = 0; i < a.size_; ++i) {
        if (a.At(i) != b.At(i)) return false;
    }
    return true;
}

} // namespace GYO::Engine::PerformanceOverlay
