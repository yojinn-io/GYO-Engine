#include "object_fps_pvp/sim/Flight.hpp"

#include <cmath>

namespace object_fps_pvp::sim {

namespace Math = GYO::Engine::Math;

Math::Vec3 FlownTo(const Math::Vec3& from, const Math::Vec3& velocity, const std::uint64_t steps, const std::uint64_t stepNanoseconds) noexcept {
    // (From the whole steps, not step by step: an end that comes to it late adds up no other roundings.)
    return from + velocity * static_cast<float>(static_cast<double>(steps * stepNanoseconds) / 1e9);
}

Math::Vec3 MeetingPlace(const Math::Vec3& from, const float metresPerSecond, const double waitSeconds, const Math::Vec3& at,
                        const Math::Vec3& velocity) noexcept {
    // He is at met(t) = at + velocity * (wait + t), and it has come so far as he is from it then: |met(t) - from| = speed * t.
    const Math::Vec3 apart = at + velocity * static_cast<float>(waitSeconds) - from;
    const double a = static_cast<double>(metresPerSecond) * metresPerSecond - Math::LengthSquared(velocity);
    const double b = Math::Dot(apart, velocity), c = Math::LengthSquared(apart);
    // One as fast or faster is met only by chance, as he comes to it: thrown at where he is, it does as well.
    if (!(a > 0.0)) return at;
    return at + velocity * static_cast<float>(waitSeconds + (b + std::sqrt(b * b + a * c)) / a);
}

Math::Vec3 AtLeastAhead(const Math::Vec3& place, const Math::Vec3& from, const float yaw, const float metres) noexcept {
    const Math::Vec3 way{std::sin(yaw), 0.0F, std::cos(yaw)};
    const float ahead = Math::Dot(place - from, way);
    return ahead < metres ? place + way * (metres - ahead) : place;
}

} // namespace object_fps_pvp::sim
