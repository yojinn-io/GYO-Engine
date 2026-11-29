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
