#pragma once

// What a shot meets on a body, whatever kind of character it is (limb-damage-data declaration 3.2, 4.1): the part a ray
// strikes. Nothing here knows a part by name, or needs a skeleton.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/MonsterPose.hpp"

#include "engine/math/geometry/Ray.hpp"
#include "engine/physics_3d/Queries.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <vector>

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
// How far along a ray a monster may first be met, by the capsule around its shapes: they are met no nearer. 0: anywhere on it
// (it has none, or a part may be out of it: PartsAway). nullopt: nowhere, and its shapes need not be placed.
[[nodiscard]] std::optional<float> MetFrom(const character::CharacterDefinition& kind, const SeenMonster& seen, const Math::Ray& ray, float range);

// A body a shot may meet, and how far along it at the nearest.
template <typename Body>
struct BodyAhead final {
    Body body;
    float from = 0.0F;
};
// What a shot meets of the bodies ahead of it, for sim::ChooseShotOutcome, which has the same of these as of all of them:
// strike(body) gives a std::optional<sim::BodyHitCandidate>, and is not asked of a body all of which is behind the nearest met
// before it, or behind the wall.
template <typename Body, typename Strike>
[[nodiscard]] std::vector<sim::BodyHitCandidate> StrikeNearest(std::vector<BodyAhead<Body>> ahead, const std::optional<float> wall, const Strike& strike) {
    std::ranges::stable_sort(ahead, {}, &BodyAhead<Body>::from);
    std::vector<sim::BodyHitCandidate> met;
    std::optional<float> nearest = wall;
    for (const BodyAhead<Body>& next : ahead) {
        // (One just as far is asked: of two at one distance the lower id is struck.)
        if (nearest && next.from > *nearest) break;
        const std::optional<sim::BodyHitCandidate> hit = strike(next.body);
        if (!hit) continue;
        met.push_back(*hit);
        nearest = std::min(nearest.value_or(hit->distance), hit->distance);
    }
    return met;
}

} // namespace object_fps_pvp::world
