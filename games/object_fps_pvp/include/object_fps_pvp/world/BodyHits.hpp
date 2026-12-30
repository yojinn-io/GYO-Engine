#pragma once

// What a shot meets on a body, whatever kind of character it is (limb-damage-data declaration 3.2, 4.1): the part a ray
// strikes. Nothing here knows a part by name, or needs a skeleton.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/MonsterParts.hpp"

#include "engine/math/geometry/Ray.hpp"
#include "engine/physics_3d/Queries.hpp"

#include <optional>
#include <span>

namespace object_fps_pvp::world {

// The nearest hit of a ray on one placed hit shape, within maxT.
[[nodiscard]] std::optional<GYO::Engine::Physics3d::RayHit> CastAt(const character::HitShape& shape, const Math::Ray& ray, float maxT);

// Where a ray strikes one body: the part it strikes, and how far the body is (its first shape met, the struck part's or
// not: bodies, and a body and the world, are compared by it).
struct BodyHit final {
    sim::HitPart part = sim::HitPart::None;
    float distance = 0.0F;
};

// The part of a body a ray strikes within range: the nearest of the shapes whose part blocks; without one, the nearest of
// the others. At one distance the higher rank counts, then the shape written first. wall: how far the world's nearest
// hit is (nullopt: none); a shape there or behind it is not met, so a part that does not block, in front of a wall, is
// struck though the part behind it is behind the wall too. nullopt: no shape is met.
[[nodiscard]] std::optional<BodyHit> StrikeBody(std::span<const character::HitShape> shapes, const sim::BodyParts& parts, const Math::Ray& ray,
                                                float range, std::optional<float> wall);
// ... of a character of a kind without a skeleton, standing at feet and facing yaw, its parts where what it does has them:
// a covered one is met by nothing. A ray that misses the capsule around its shapes (CharacterDefinition::enclosing) meets
// none of them, and they are not placed, unless one may be out of it (PartsAway).
[[nodiscard]] std::optional<BodyHit> StrikeStanding(const character::CharacterDefinition& kind, const Math::Vec3& feet, float yaw,
                                                    const ActMoment& moment, const Math::Ray& ray, float range, std::optional<float> wall);

} // namespace object_fps_pvp::world
