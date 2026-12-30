#pragma once

// Where the blows of the monsters land, marked on the ground (pvp-boss declaration 6.1): the ground an attack covers
// (sim::GroundCovered, what the Match judges by) from its begin to its strike, and over it what fills it by then: a disc
// from its middle, a rectangle from the monster's feet. Colours: ui/block_bodies.json's marks.

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/MonsterParts.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/transform/Transform.hpp"

#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;

// The ground a monster's attack covers, and how much of it is filled (0 as it begins, 1 at the step it strikes).
struct GroundMark final {
    sim::CoveredGround ground;
    float share = 0.0F;
};
// Those of a monster now, one a landing. None: before its attack and after the strike, once it is dead, and of an attack
// that covers no ground.
[[nodiscard]] std::vector<GroundMark> GroundMarksOf(const character::CharacterDefinition& kind, const PW::MonsterBody& body, const PW::ActMoment& moment);

// Where a mark's mesh (a disc of radius 1 about the origin, a rectangle 1 wide from the origin 1 along +Z) covers this
// share of the ground, so far over it.
[[nodiscard]] GYO::Engine::Transform::Transform MarkPose(const sim::CoveredGround& ground, float share, float liftMetres);

void RegisterMonsterMarkTypes(O::WorldSetup& setup);
//   Main/Update     MarkGround            two meshes a mark: the whole, and what fills it
void BuildMonsterMarks(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
