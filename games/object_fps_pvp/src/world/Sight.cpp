#include "object_fps_pvp/world/Sight.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"

#include "engine/math/scalar/Angle.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"

namespace object_fps_pvp::world {

namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;

float FacingOf(const PlayerBody& body, const float inputYaw) { return Math::WrapRadians(inputYaw + body.viewBasis); }
float InputYawOf(const PlayerBody& body) { return Math::WrapRadians(body.yaw - body.viewBasis); }

Math::Vec3 EyeOf(const sim::BodySize& size, const PlayerBody& body) {
    return body.feet + Math::Vec3{0.0F, sim::EyeHeight(size, body.crouched != 0, body.walking), 0.0F};
}

Math::Ray ViewRay(const sim::BodySize& size, const PlayerBody& body) {
    return Math::Ray{EyeOf(size, body), sim::ViewDirection(body.yaw, body.pitch)};
}

std::optional<float> FloorAlong(const GameRules& rules, const Math::Ray& ray) {
    const auto floor = rules.arena.floor;
    if (!floor) return std::nullopt;
    if (ray.origin.y <= *floor) return 0.0F;
    if (ray.direction.y < 0.0F) return (ray.origin.y - *floor) / -ray.direction.y;
    return std::nullopt;
}

template <WallsOrSightlines Query>
Base::Result<Math::Vec3, P::Physics3dError> GroundUnder(const Query& walls, const GameRules& rules, const Math::Vec3 at, const float lift) {
    const float top = at.y + lift;
    const Math::Ray down{Math::Vec3{at.x, top, at.z}, Math::Vec3{0.0F, -1.0F, 0.0F}};
    std::optional<float> below = FloorAlong(rules, down);
    if (const float range = top - rules.arena.killHeight; range > 0.0F) {
        auto face = P::CastRay(walls, down, range);
        if (!face) return Base::Err(std::move(face).error());
        if (*face && (!below || (*face)->hit.t < *below)) below = (*face)->hit.t;
    }
    return Math::Vec3{at.x, below ? top - *below : at.y, at.z};
}

template Base::Result<Math::Vec3, P::Physics3dError> GroundUnder(const Walls&, const GameRules&, Math::Vec3, float);
template Base::Result<Math::Vec3, P::Physics3dError> GroundUnder(const Sightlines&, const GameRules&, Math::Vec3, float);

Base::Result<bool, P::Physics3dError> ClearBetween(const Sightlines& walls, const Math::Vec3& from, const Math::Vec3& to) {
    const float distance = Math::Distance(from, to);
    if (!(distance > 0.0F)) return true;
    auto wall = P::CastRay(walls, Math::Ray{from, (to - from) * (1.0F / distance)}, distance);
    if (!wall) return Base::Err(std::move(wall).error());
    return !wall->has_value();
}

K::SystemResult PhysicsFailed(const P::Physics3dError& error) {
    return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a physics query failed", Base::Describe(error)));
}

P::Capsule BodyCapsule(const sim::UprightBody& body) {
    return P::Capsule{body.feet + Math::Vec3{0.0F, body.radius, 0.0F}, body.feet + Math::Vec3{0.0F, body.height - body.radius, 0.0F}, body.radius};
}

P::Capsule BodyCapsule(const sim::BodySize& size, const PlayerBody& body) {
    return BodyCapsule(sim::UprightBody{body.feet, sim::BodyHeight(size, body.crouched != 0), size.radius});
}

bool IsPlaying(const MatchInfo& info, const std::uint64_t tick) { return info.phase == MatchPhase::Playing && tick >= info.startTick; }

const PlayerInput& Playable(const PlayerInput& input, const MatchInfo& info, const std::uint64_t tick) {
    static const PlayerInput none{};
    return IsPlaying(info, tick) ? input : none;
}

} // namespace object_fps_pvp::world
