#include "world/DropPlace.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"

#include "engine/math/geometry/Ray.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"

#include <utility>

namespace object_fps_pvp::world {

namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;

template <WallsOrSightlines Query>
Base::Result<OnGround, P::Physics3dError> DropPlace(const Query& walls, const GameRules& rules, const Math::Vec3& feet, const float radius, const float yaw) {
    const float distance = rules.tables.groundItems.dropDistance;
    const Math::Vec3 ahead = sim::ViewDirection(yaw, 0.0F);
    const Math::Vec3 raised = feet + Math::Vec3{0.0F, radius, 0.0F};
    Math::Vec3 at = feet + ahead * distance;
    const Math::Ray way{raised, ahead};
    const PortalPair* in = rules.portalRooms.At(feet);
    const bool outside = in != nullptr ? !in->room.Holds(at) : at.x < 0.0F || at.x > rules.arena.width || at.z < 0.0F || at.z > rules.arena.depth;
    bool blocked = outside || rules.portalRooms.Ahead(way, distance).has_value();
    if (!blocked) {
        auto wall = P::CastRay(walls, way, distance);
        if (!wall) return Base::Err(std::move(wall).error());
        blocked = wall->has_value();
    }
    if (blocked) at = feet;
    auto floor = GroundUnder(walls, rules, Math::Vec3{at.x, feet.y, at.z}, radius);
    if (!floor) return Base::Err(std::move(floor).error());
    return OnGround{*floor, yaw};
}
template Base::Result<OnGround, P::Physics3dError> DropPlace(const Walls&, const GameRules&, const Math::Vec3&, float, float);
template Base::Result<OnGround, P::Physics3dError> DropPlace(const Sightlines&, const GameRules&, const Math::Vec3&, float, float);

} // namespace object_fps_pvp::world
