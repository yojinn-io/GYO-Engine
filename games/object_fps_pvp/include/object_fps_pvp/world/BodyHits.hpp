#pragma once

// What a shot meets on a body, whatever kind of character it is (limb-damage-data declaration 3.2, 4.1): the kind's parts
// and hit shapes, and the part a ray strikes. Nothing here knows a part by name, or needs a skeleton.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/math/geometry/Ray.hpp"
#include "engine/physics_3d/Queries.hpp"

#include <memory>
#include <optional>
#include <span>

namespace object_fps_pvp::world {

// The kind of character an entity is, as far as its hits go. rig: what its shapes are posed on (none: a kind without a
// skeleton, its shapes hang on the entity).
struct CharacterKind final {
    const sim::BodyParts& parts;
    std::span<const character::HitShapeDefinition> shapes;
    // Which of the shapes the name hangs from (nullopt: none is shown).
    std::optional<std::size_t> label;
    std::shared_ptr<const character::CharacterRig> rig;
};

// The kind of an entity: the one place that finds it. Every character is the rules' (GameRules::character) until a table
// of kinds is read. Rules without a character: a kind of no parts and no shapes.
[[nodiscard]] CharacterKind KindOf(const GameRules& rules, K::EntityId character);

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

} // namespace object_fps_pvp::world
