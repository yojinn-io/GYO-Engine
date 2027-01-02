#pragma once

// What the shots, the interactions and the doors share in the Match's step (interact-door declaration 2.3): both cast
// the eye's view at the colliders, stopped by the floor plane, from the input a player has by the step; a spawn and a
// door's turn ask whether they meet a body where it stands.

#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Ray.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Physics3dError.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <concepts>
#include <cstdint>
#include <optional>

namespace object_fps_pvp::world {

// A collider that is reached and seen but stops no body and no shot (an item on the ground): avian's Sensor, which its
// queries see and its move_and_slide filters out. Put and taken off with the collider it marks.
struct Sensor final {
    // In the World summary by being there: it has no field, so its hash writes nothing and the summary has which
    // entities hold it.
    friend void HashValue(K::Hasher&, const Sensor&) {}
};

// The collider of a monster that stands in the way (its kind's solid part: PlaceSolids). Its shape is met as any wall is by a
// body and by a hand that reaches; a shot and a look meet the monster's own hit shapes instead (Sightlines). Put with the
// collider it marks, and gone with the monster.
struct MonsterSolid final {
    // As Sensor's.
    friend void HashValue(K::Hasher&, const MonsterSolid&) {}
};

// The colliders a body meets: every collider not under a parent (the map's walls, a scene's doors and targets, a monster
// in the way), save a Sensor.
using Walls = K::Query<K::Read<GYO::Engine::Physics3d::Collider>, K::Read<GYO::Engine::Transform::Transform>, K::Without<K::ChildOf>,
                       K::Without<Sensor>>;
// The Walls a shot, a monster's look and its blows meet, and what looks for the ground from where a monster stands: all but
// the monsters. (A monster's own would stop them all as they begin, and the shot at it.)
using Sightlines = K::Query<K::Read<GYO::Engine::Physics3d::Collider>, K::Read<GYO::Engine::Transform::Transform>, K::Without<K::ChildOf>,
                            K::Without<Sensor>, K::Without<MonsterSolid>>;
template <typename Query>
concept WallsOrSightlines = std::same_as<Query, Walls> || std::same_as<Query, Sightlines>;
// Every collider not under a parent, the Sensors too: what a view reaching for something meets first (FindInteraction).
using Colliders = K::Query<K::Read<GYO::Engine::Physics3d::Collider>, K::Read<GYO::Engine::Transform::Transform>, K::Without<K::ChildOf>>;

// The way a body faces for its input's yaw, and back (PlayerBody::viewBasis).
[[nodiscard]] float FacingOf(const PlayerBody& body, float inputYaw);
[[nodiscard]] float InputYawOf(const PlayerBody& body);

// Where a body's eye is: its camera, its shots, its hands and its ears go from here, and a monster looks for it here. size:
// its kind's.
[[nodiscard]] Math::Vec3 EyeOf(const sim::BodySize& size, const PlayerBody& body);

// The ray from a body's eye along its view. size: its kind's.
[[nodiscard]] Math::Ray ViewRay(const sim::BodySize& size, const PlayerBody& body);

// Where the ray meets the arena's floor plane (a solid half-space below it): 0 from inside it, nothing when the arena
// has none or the ray does not go down to it.
[[nodiscard]] std::optional<float> FloorAlong(const GameRules& rules, const Math::Ray& ray);

// The floor under a point (an item a player drops, a corpse): the first face down from lift above it -- a wall's (any
// collider not under a parent, save a Sensor) or the arena's floor plane -- no lower than the arena's kill height; none
// (it is over the outside): the point itself.
template <WallsOrSightlines Query>
[[nodiscard]] GYO::Engine::Base::Result<Math::Vec3, GYO::Engine::Physics3d::Physics3dError> GroundUnder(const Query& walls, const GameRules& rules,
                                                                                                       Math::Vec3 at, float lift);

// Whether no wall is between two places of the arena. (The floor plane never is: everything stands on it, on one side.)
[[nodiscard]] GYO::Engine::Base::Result<bool, GYO::Engine::Physics3d::Physics3dError> ClearBetween(const Sightlines& walls, const Math::Vec3& from,
                                                                                                  const Math::Vec3& to);

// A physics query's error as a System's.
[[nodiscard]] K::SystemResult PhysicsFailed(const GYO::Engine::Physics3d::Physics3dError& error);

// The body's stance capsule: where a body stands, for placing a spawn and turning a door (shots meet its hit shapes).
// size: its kind's.
[[nodiscard]] GYO::Engine::Physics3d::Capsule BodyCapsule(const sim::BodySize& size, const PlayerBody& body);
[[nodiscard]] GYO::Engine::Physics3d::Capsule BodyCapsule(const sim::UprightBody& body);

// Whether the game has begun at the step. By the step, so a Client simulating the steps around the start again gives each
// the Match's answer.
[[nodiscard]] bool IsPlaying(const MatchInfo& info, std::uint64_t tick);
// Before the start the players wait: their input is none (they neither move, turn nor interact).
[[nodiscard]] const PlayerInput& Playable(const PlayerInput& input, const MatchInfo& info, std::uint64_t tick);

} // namespace object_fps_pvp::world
