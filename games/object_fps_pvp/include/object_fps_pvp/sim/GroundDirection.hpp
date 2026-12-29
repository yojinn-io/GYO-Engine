#pragma once

#include "engine/math/linear/Vec3.hpp"

#include <cmath>
#include <optional>

namespace object_fps_pvp::sim {

// How far one place is from another over the ground (their heights do not count).
[[nodiscard]] inline float OverGround(const GYO::Engine::Math::Vec3& from, const GYO::Engine::Math::Vec3& to) noexcept {
    return std::hypot(to.x - from.x, to.z - from.z);
}

// The yaw from one place to another (0 looks at +Z and turns toward +X); none for one right over the other.
[[nodiscard]] inline std::optional<float> YawTo(const GYO::Engine::Math::Vec3& from, const GYO::Engine::Math::Vec3& to) noexcept {
    const float x = to.x - from.x, z = to.z - from.z;
    if (x == 0.0F && z == 0.0F) return std::nullopt;
    return std::atan2(x, z);
}

} // namespace object_fps_pvp::sim
