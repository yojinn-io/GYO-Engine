#include "BootLogoState.hpp"

#include <algorithm>
#include <utility>

#include "engine/boot_logo/BootLogoModule.hpp"

namespace GYO::Engine::BootLogo {

namespace Detail {

namespace {

constexpr std::int64_t kNanosecondsPerSecond = 1'000'000'000;

constexpr std::int64_t ToNanoseconds(const double seconds) {
    return static_cast<std::int64_t>(std::max(seconds, 0.0) * static_cast<double>(kNanosecondsPerSecond));
}

constexpr std::int64_t kFadeNanoseconds = ToNanoseconds(kFadeSeconds);
constexpr std::int64_t kLongestWaitNanoseconds = ToNanoseconds(kLongestWaitSeconds);

} // namespace

BootLogoState::BootLogoState(const bool on, std::shared_ptr<const Image::ImageData> picture, const Render::Color8 background,
                             const double seconds, Orchestration::GenerationGate& gate)
    : on_(on), picture_(std::move(picture)), background_(background), minimum_(ToNanoseconds(seconds)), gate_(&gate) {}

void BootLogoState::Join() noexcept {
    if (phase_ != Phase::Off || !on_) return;
    phase_ = Phase::Waiting;
    gate_->Hold();
}

float BootLogoState::Advance(const std::int64_t realDeltaNanoseconds) noexcept {
    const std::int64_t delta = std::max<std::int64_t>(realDeltaNanoseconds, 0);
    switch (phase_) {
    case Phase::Off:
    case Phase::Done: return 0.0F;
    case Phase::Waiting:
        // The first frame drawn: the minimum time counts from here.
        phase_ = Phase::Shown;
        return 1.0F;
    case Phase::Shown:
        shown_ += delta;
        if (shown_ < minimum_ || (gate_->WorldsHolding() > 0 && shown_ < kLongestWaitNanoseconds)) return 1.0F;
        phase_ = Phase::Fading;
        return 1.0F;
    case Phase::Fading:
        fading_ += delta;
        if (fading_ >= kFadeNanoseconds) {
            phase_ = Phase::Done;
            picture_.reset();
            gate_->Release();
            return 0.0F;
        }
        return 1.0F - static_cast<float>(fading_) / static_cast<float>(kFadeNanoseconds);
    }
    return 0.0F;
}

} // namespace Detail

} // namespace GYO::Engine::BootLogo
