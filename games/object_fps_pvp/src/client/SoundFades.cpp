#include "client/SoundFades.hpp"

#include <algorithm>
#include <chrono>

namespace object_fps_pvp::client {

namespace TM = GYO::Engine::Time;

float SoundFade::At(const TM::TimePoint now) const noexcept {
    if (now >= Ends()) return to;
    if (now <= begins) return from;
    return from + (to - from) * (std::chrono::duration<float>(now - begins) / std::chrono::duration<float>(lasts));
}

SoundLeg NextLeg(const SoundFade& one, const SoundFade& other, const TM::TimePoint now) noexcept {
    const auto moves = [&](const SoundFade& fade) { return fade.from != fade.to && now < fade.Ends(); };
    const bool both = moves(one) && moves(other) && one.Ends() != other.Ends();
    const TM::TimePoint ends = both ? std::min(one.Ends(), other.Ends()) : moves(one) ? one.Ends() : moves(other) ? other.Ends() : now;
    return {.to = one.At(ends) * other.At(ends), .lasts = ends - now, .next = both ? std::optional(ends) : std::nullopt};
}

} // namespace object_fps_pvp::client
