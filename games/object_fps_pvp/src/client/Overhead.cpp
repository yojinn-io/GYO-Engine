#include "object_fps_pvp/client/Overhead.hpp"

#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/math/geometry/Ray.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Queries.hpp"

#include <cmath>

namespace object_fps_pvp::client {

namespace C = GYO::Engine::Camera;
namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

void HashValue(GYO::Kernel::Hasher&, const Overhead&) {}
void HashValue(GYO::Kernel::Hasher&, const OverheadPart&) {}

bool Occluded(const Occluders& occluders, const Math::Vec3 from, const Math::Vec3 to, const GYO::Kernel::EntityId except) {
    if (occluders.walls != nullptr && world::Blocked(*occluders.walls, from, to)) return true;
    const float length = Math::Distance(from, to);
    // As world::Blocked: two points this close are not apart, and a box touched only at the far end does not stand
    // between.
    constexpr float kApart = 1.0e-3F;
    if (!(length > kApart)) return false;
    const Math::Ray ray{from, (to - from) * (1.0F / length)};
    for (const OccluderBox& box : occluders.boxes) {
        if (except != 0 && box.owner == except) continue;
        const auto inside = [&box](const Math::Vec3 point) {
            const Math::Vec3 local = Math::Rotate(Math::Conjugate(box.pose.rotation), point - box.pose.translation);
            const Math::Vec3& half = box.box.halfExtents;
            return std::abs(local.x) <= half.x && std::abs(local.y) <= half.y && std::abs(local.z) <= half.z;
        };
        if (inside(to) || inside(from)) continue;
        const std::optional<P::RayHit> hit = P::CastRay(P::Shape{box.box}, box.pose, ray, length);
        if (hit && hit->t < length - kApart) return true;
    }
    return false;
}

std::optional<Math::Ray> CrosshairRay(const C::ComputedCamera& world, const T::GlobalTransform& worldView) {
    const float scale = world.scaleFactor;
    const Math::Vec2 middle{(static_cast<float>(world.viewport.position.x) + static_cast<float>(world.viewport.size.x) / 2.0F) / scale,
                            (static_cast<float>(world.viewport.position.y) + static_cast<float>(world.viewport.size.y) / 2.0F) / scale};
    const auto ray = C::ViewportToWorld(world, worldView, middle);
    if (!ray) return std::nullopt;
    const float length = Math::Length(ray->direction);
    if (!(length > 0.0F)) return std::nullopt;
    return Math::Ray{ray->origin, ray->direction * (1.0F / length)};
}

GYO::Kernel::EntityId AimedAt(const Math::Ray& ray, const float range, const Occluders& occluders, const std::span<const AimShape> bodies) {
    float nearest = range;
    GYO::Kernel::EntityId aimed = 0;
    // Strictly nearer replaces: at one distance what was met first (a wall, a box, a body) stays.
    const auto meet = [&](const std::optional<P::RayHit>& hit, const GYO::Kernel::EntityId owner) {
        if (hit && hit->t < nearest) {
            nearest = hit->t;
            aimed = owner;
        }
    };
    if (occluders.walls != nullptr) meet(P::CastRay(P::Shape{*occluders.walls}, P::Pose{}, ray, nearest), 0);
    for (const OccluderBox& box : occluders.boxes) meet(P::CastRay(P::Shape{box.box}, box.pose, ray, nearest), box.owner);
    for (const AimShape& body : bodies) meet(P::CastRay(P::Shape{P::Capsule{body.a, body.b, body.radius}}, P::Pose{}, ray, nearest), body.owner);
    return aimed;
}

OverheadPlacement PlaceOverhead(const C::ComputedCamera& world, const T::GlobalTransform& worldView, const C::ComputedCamera& hud,
                                const T::GlobalTransform& hudView, const Math::Vec3 anchor, const Occluders& occluders,
                                const GYO::Kernel::EntityId labelled) {
    const auto onPicture = C::WorldToViewport(world, worldView, anchor);
    if (!onPicture) {
        const C::ViewportConversionFailureCode code = onPicture.error().code;
        return code == C::ViewportConversionFailureCode::PastNearPlane || code == C::ViewportConversionFailureCode::PastFarPlane
                   ? OverheadHidden::Behind
                   : OverheadHidden::NoView;
    }
    // The viewport in logical pixels, as WorldToViewport gives its point.
    const float scale = world.scaleFactor;
    const Math::Vec2 minimum{static_cast<float>(world.viewport.position.x) / scale, static_cast<float>(world.viewport.position.y) / scale};
    const Math::Vec2 size{static_cast<float>(world.viewport.size.x) / scale, static_cast<float>(world.viewport.size.y) / scale};
    const Math::Vec2 point = *onPicture;
    if (point.x < minimum.x || point.y < minimum.y || point.x > minimum.x + size.x || point.y > minimum.y + size.y) {
        return OverheadHidden::OffScreen;
    }
    const auto onHud = C::ViewportToWorld2d(hud, hudView, point);
    if (!onHud) return OverheadHidden::NoView;
    const Math::Vec3 eye{worldView.matrix.values[12], worldView.matrix.values[13], worldView.matrix.values[14]};
    if (Occluded(occluders, eye, anchor, labelled)) return OverheadHidden::Occluded;
    return *onHud;
}

} // namespace object_fps_pvp::client
