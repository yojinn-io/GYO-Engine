#pragma once

// Two volumes of one sound, each on its way to where it goes: the mixer has one change at a time of a sound, so what they
// come to together is sent in legs.

#include "engine/time/MonotonicClock.hpp"

#include <optional>

namespace object_fps_pvp::client {

struct SoundFade final {
    float from = 0.0F;
    float to = 0.0F;
    GYO::Engine::Time::TimePoint begins{};
    GYO::Engine::Time::Duration lasts{};

    [[nodiscard]] float At(GYO::Engine::Time::TimePoint now) const noexcept;
    [[nodiscard]] GYO::Engine::Time::TimePoint Ends() const noexcept { return begins + lasts; }
};

struct SoundLeg final {
    float to = 0.0F;
    GYO::Engine::Time::Duration lasts{};
    std::optional<GYO::Engine::Time::TimePoint> next;  // when the next is to be sent (none: it is the last)
};
// The leg from now to where the first of the two that still move ends; the last one if only one does, or neither.
[[nodiscard]] SoundLeg NextLeg(const SoundFade& one, const SoundFade& other, GYO::Engine::Time::TimePoint now) noexcept;

} // namespace object_fps_pvp::client
