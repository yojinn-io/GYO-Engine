#include "object_fps_pvp/world/BodyHits.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <tuple>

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

std::optional<float> MetFrom(const character::CharacterDefinition& kind, const SeenMonster& seen, const Math::Ray& ray, const float range) {
    // (No attack of a kind with a model moves a part: character::ParseCharacter.)
    const std::optional<character::UprightCapsule> around = kind.monster ? std::optional(kind.monster->enclosing) : kind.enclosing;
    if (!around || PartsAway(kind, seen.now)) return 0.0F;
    const Math::Vec3& feet = seen.body.feet;
    const P::Capsule capsule{feet + Math::Vec3{0.0F, around->bottom, 0.0F}, feet + Math::Vec3{0.0F, around->top, 0.0F}, around->radius};
    const auto met = P::CastRay(P::Shape{capsule}, P::Pose{}, ray, range);
    return met ? std::optional(met->t) : std::nullopt;
}

} // namespace object_fps_pvp::world
