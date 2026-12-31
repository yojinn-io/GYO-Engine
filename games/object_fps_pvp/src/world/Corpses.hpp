#pragma once

// What the dead leave: a corpse (SpawnCorpse; a monster's: world/MonsterLoot.hpp), and a dead or departing player's items on it (inventory-i4-death declaration 4.2 to 4.4; integration S13).
// The death rules say where the items go (sim::DeathRules: items.on_death); a corpse is a new entity
// holding what the dead held itself, each item in the slot it had, what is inside a container staying in it. One with
// nothing of its own leaves no corpse.
//
//   FixedUpdate/PostUpdate LeaveCorpses  the authority (Match, Local), in ItemMoveSet (after JudgeShots), before
//                                        MoveItems: each player that died in this step, by ascending id, where the
//                                        rules say corpse
//   FixedUpdate/First PoseCorpses        both ends: a corpse, the first time a World has it, lies as a Sensor box a
//                                        player reaches (inventory-i4-corpse-search declaration 4.3)
// A player that leaves the match by itself dies by the same rule at Main/Update (LeaveAsDead, world/PvpWorld.cpp).

#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/Wielding.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <string>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;

using CorpseSpawn = K::Spawn<K::Bundle<Corpse>>;
using CorpseCommands = K::CommandsFor<K::Inserts<ItemIn>, K::Removes<>>;

// Spawns a corpse at the first floor under corpse.at, where the feet of the one that died are (GroundUnder; walls: as
// DropPlace's).
template <WallsOrSightlines Query>
[[nodiscard]] GYO::Engine::Base::Result<K::EntityId, K::KernelError> SpawnCorpse(Corpse corpse, const Query& walls, const GameRules& rules, CorpseSpawn& spawn);

// Leaves what dead (a player of kind at body, of user) holds itself on a new corpse at tick: on the floor under its feet
// (SpawnCorpse), facing as it did, of its kind and its user. The corpse is spawned, then each such item's
// ItemIn names it with the item's own slot, in one batch, so no step sees an item that is nowhere; what is inside a
// container goes with the container. Whether a corpse was left: dead holding nothing leaves none.
[[nodiscard]] GYO::Engine::Base::Result<bool, K::KernelError> LeaveOnCorpse(K::EntityId dead, CharacterKindId kind, const PlayerBody& body,
                                                                            std::uint64_t user, std::uint64_t tick, const Walls& walls, const GameRules& rules,
                                                                            const HeldQuery& held, const ItemQuery& items, CorpseSpawn& spawn,
                                                                            CorpseCommands& commands);

// The box a corpse lies in, in its body's space (its feet at the origin, facing +Z): its centre and half extents. Both
// ends make it alike (inventory-i4-corpse-search declaration 4.3): around the hit shapes of its character's last pose
// dead (character::FinalDeathPose; a monster's model: character::PlaceFallen), the body a shot meets and the Client draws
// lying there. A kind without a model, or with none that says how it lies: its standing body laid down backwards from its feet, 2 x radius wide and thick.
struct CorpseShape final {
    Math::Vec3 centre{};
    Math::Vec3 half{};
};
[[nodiscard]] CorpseShape CorpseShapeOf(const character::CharacterDefinition& kind);
// The corpse's box (a Cuboid of the shape's half extents) where it lies: at, turned by yaw.
[[nodiscard]] GYO::Engine::Physics3d::Cuboid CorpseBox(const CorpseShape& shape);
[[nodiscard]] GYO::Engine::Transform::Transform CorpsePose(const CorpseShape& shape, const Corpse& corpse);

// Registers Corpse (decision data, never rolled back; replicated at a net's ends), LeaveCorpses and PoseCorpses. After every
// registration of the core and the scene kinds: their authority numbers and wire ids stay.
void RegisterCorpses(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
