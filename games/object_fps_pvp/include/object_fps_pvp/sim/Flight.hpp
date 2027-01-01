#pragma once

// What flies on its own once it is thrown (pvp-monster-bolt declaration 4): straight and at one speed, so where it is at a
// step is told by where and when it set out, at every end the same. And where to throw it to meet one who goes on as he
// does.

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>

namespace object_fps_pvp::sim {

// How a kind of thing flies: a ball.
struct Flies final {
    // How far at most.
    float metres = 0.0F;
    float metresPerSecond = 0.0F;
    float radiusMetres = 0.0F;
    // How high over the feet of who throws it its middle sets out.
    float fromHeightMetres = 0.0F;
    friend bool operator==(const Flies&, const Flies&) = default;
};

// Where it is so many steps after it set out.
[[nodiscard]] GYO::Engine::Math::Vec3 FlownTo(const GYO::Engine::Math::Vec3& from, const GYO::Engine::Math::Vec3& velocity, std::uint64_t steps,
                                              std::uint64_t stepNanoseconds) noexcept;

// Where one who is at a place and goes on at a velocity is as what sets out from a place waitSeconds from now gets to him,
// at so many metres a second; the place he is at if it never does (he is the faster).
[[nodiscard]] GYO::Engine::Math::Vec3 MeetingPlace(const GYO::Engine::Math::Vec3& from, float metresPerSecond, double waitSeconds,
                                                   const GYO::Engine::Math::Vec3& at, const GYO::Engine::Math::Vec3& velocity) noexcept;

// A place put along a way over the ground (a yaw) until it is at least so far that way from another; one that is already, as
// it is.
[[nodiscard]] GYO::Engine::Math::Vec3 AtLeastAhead(const GYO::Engine::Math::Vec3& place, const GYO::Engine::Math::Vec3& from, float yaw, float metres) noexcept;

} // namespace object_fps_pvp::sim
