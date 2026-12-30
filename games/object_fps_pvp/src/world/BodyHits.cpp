#include "object_fps_pvp/world/BodyHits.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <tuple>
#include <vector>

namespace object_fps_pvp::world {

namespace P = GYO::Engine::Physics3d;

std::optional<P::RayHit> CastAt(const character::HitShape& shape, const Math::Ray& ray, const float maxT) {
    if (shape.box) return P::CastRay(P::Shape{P::Cuboid{shape.box->half}}, P::Pose{shape.a, shape.box->rotation}, ray, maxT);
    return P::CastRay(P::Shape{P::Capsule{shape.a, shape.b, shape.radius}}, P::Pose{}, ray, maxT);
}

std::optional<BodyHit> StrikeBody(const std::span<const character::HitShape> shapes, const sim::BodyParts& parts, const Math::Ray& ray,
                                  const float range, const std::optional<float> wall) {
    std::optional<BodyHit> body;
    // The struck part so far, and how far its shape is.
    const sim::BodyPart* struck = nullptr;
    float at = 0.0F;
    for (const character::HitShape& shape : shapes) {
        const auto hit = CastAt(shape, ray, range);
        if (!hit || (wall && hit->t >= *wall)) continue;
        const sim::BodyPart* part = parts.Find(shape.part);
        GYO_ASSERT(part != nullptr && "a kind's shapes name parts of its own list (character::ParseHitShapes)");
        if (!body) body = BodyHit{sim::HitPart::None, hit->t};
        body->distance = std::min(body->distance, hit->t);
        // In order: one that blocks, the nearer, the higher rank (its side holds the other's, so more is less); all
        // equal, the one written first.
        if (struck != nullptr && std::tuple(!part->blocks, hit->t, struck->rank) >= std::tuple(!struck->blocks, at, part->rank)) continue;
        body->part = shape.part;
        struck = part;
        at = hit->t;
    }
    return body;
}

std::optional<BodyHit> StrikeStanding(const character::CharacterDefinition& kind, const Math::Vec3& feet, const float yaw,
                                      const ActMoment& moment, const Math::Ray& ray, const float range, const std::optional<float> wall) {
    if (const std::optional<character::UprightCapsule>& around = kind.enclosing; around && !PartsAway(kind, moment)) {
        const P::Capsule capsule{feet + Math::Vec3{0.0F, around->bottom, 0.0F}, feet + Math::Vec3{0.0F, around->top, 0.0F}, around->radius};
        if (!P::CastRay(P::Shape{capsule}, P::Pose{}, ray, range)) return std::nullopt;
    }
    std::vector<character::HitShape> shapes;
    for (const PlacedPart& part : PlaceParts(kind, feet, yaw, moment)) {
        if (!part.covered) shapes.push_back(part.shape);
    }
    return StrikeBody(shapes, kind.parts, ray, range, wall);
}

} // namespace object_fps_pvp::world
