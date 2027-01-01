#include "object_fps_pvp/sim/MeleeAttack.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace object_fps_pvp::sim {

namespace Math = GYO::Engine::Math;

namespace {
// The step a bolt's way is chosen in. At the earliest the one after it begins, if it does not strike in that: in the first
// nobody has moved yet, so nobody would be led. (Two times not a step apart may be the same number of steps, and how long a
// step is no file knows: so here, not as it is read.)
std::uint64_t LockOf(const BoltThrow& bolt, const std::uint64_t strike, const std::uint64_t stepNanoseconds) noexcept {
    return std::max(strike - TicksFor(bolt.lockSeconds, stepNanoseconds), std::min<std::uint64_t>(strike - 1, 1));
}
} // namespace

AttackSteps StepsOf(const MeleeAttack& attack, const std::uint64_t stepNanoseconds) noexcept {
    const std::uint64_t strike = TicksFor(attack.windupSeconds, stepNanoseconds);
    return {.strike = strike,
            .over = strike + TicksFor(attack.recoverySeconds, stepNanoseconds),
            .ready = TicksFor(attack.cooldownSeconds, stepNanoseconds),
            .covers = strike + (attack.exposes ? TicksFor(attack.exposes->seconds, stepNanoseconds) : 0),
            .locks = attack.bolt ? LockOf(*attack.bolt, strike, stepNanoseconds) : strike};
}

float GapBetween(const UprightBody& a, const UprightBody& b) noexcept {
    return std::max(OverGround(a.feet, b.feet) - a.radius - b.radius, 0.0F);
}

namespace {
// Whether a body is anywhere between a height and so far above it.
bool HeightsMeet(const float bottom, const float height, const UprightBody& body) noexcept {
    return bottom < body.feet.y + body.height && body.feet.y < bottom + height;
}

// Whether a body is within a whole angle to the striker's front, over the ground. One standing right under or over it is at
// any side.
bool ToItsFront(const float degrees, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    const std::optional<float> to = YawTo(striker.feet, struck.feet);
    return !to || std::abs(Math::WrapRadians(*to - yaw)) <= Math::DegreesToRadians(0.5F * degrees);
}
} // namespace

bool GoesOutFromBody(const AttackShape shape) noexcept {
    switch (shape) {
        case AttackShape::Arc:
        case AttackShape::Box: return true;
        case AttackShape::Circle:
        case AttackShape::Bolt: return false;
    }
    GYO_ASSERT(false && "every shape is above");
    return false;
}

bool Aimed(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    if (attack.shape == AttackShape::Arc) return ToItsFront(attack.arcDegrees, striker, yaw, struck) && HeightsMeet(striker.feet.y, striker.height, struck);
    if (attack.shape == AttackShape::Bolt) return GapBetween(striker, struck) <= attack.reachMetres;
    const bool landingReaches = OverGround(striker.feet, struck.feet) <= striker.radius + attack.reachMetres;
    const bool faced = !attack.facingDegrees || ToItsFront(*attack.facingDegrees, striker, yaw, struck);
    // A circle's landing is on the ground he stands on, whatever its height.
    return landingReaches && faced && (attack.shape == AttackShape::Circle || HeightsMeet(striker.feet.y, attack.heightMetres, struck));
}

bool Reaches(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const UprightBody& struck) noexcept {
    return GapBetween(striker, struck) <= attack.reachMetres && Aimed(attack, striker, yaw, struck);
}

Math::Vec3 LandingFor(const MeleeAttack& attack, const UprightBody& striker, const float yaw, const Math::Vec3& ground) noexcept {
    if (attack.shape != AttackShape::Box) return ground;
    const float way = YawTo(striker.feet, ground).value_or(yaw);
    return striker.feet + Math::Vec3{std::sin(way), 0.0F, std::cos(way)} * (striker.radius + attack.reachMetres);
}

bool CoveredGround::Holds(const Math::Vec3& place) const noexcept {
    if (radius > 0.0F) return OverGround(from, place) <= radius;
    const float x = place.x - from.x, z = place.z - from.z;
    const float along = x * way.x + z * way.z, across = x * way.z - z * way.x;
    return along >= 0.0F && along <= length && std::abs(across) <= 0.5F * width;
}

std::optional<CoveredGround> GroundCovered(const MeleeAttack& attack, const Math::Vec3& strikerFeet, const Math::Vec3& landing) noexcept {
    switch (attack.shape) {
        case AttackShape::Arc:
        case AttackShape::Bolt: return std::nullopt;
        case AttackShape::Circle: return CoveredGround{.from = landing, .radius = attack.radiusMetres};
        case AttackShape::Box: {
            const float length = OverGround(strikerFeet, landing);
            if (!(length > 0.0F)) return std::nullopt;
            const Math::Vec3 way{(landing.x - strikerFeet.x) / length, 0.0F, (landing.z - strikerFeet.z) / length};
            return CoveredGround{.from = strikerFeet, .way = way, .length = length, .width = attack.widthMetres};
        }
    }
    GYO_ASSERT(false && "every shape is above");
    return std::nullopt;
}

bool Covers(const MeleeAttack& attack, const UprightBody& striker, const Math::Vec3& landing, const UprightBody& struck) noexcept {
    const std::optional<CoveredGround> ground = GroundCovered(attack, striker.feet, landing);
    return ground && ground->Holds(struck.feet) && HeightsMeet(ground->from.y, attack.heightMetres, struck);
}

std::uint32_t AttackDamage(const MeleeAttack& attack, const BodyPart& part) noexcept {
    return ScaledDamage(attack.damage, part, std::numeric_limits<std::uint32_t>::max());
}

} // namespace object_fps_pvp::sim
