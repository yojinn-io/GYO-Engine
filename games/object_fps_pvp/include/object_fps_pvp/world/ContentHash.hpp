#pragma once

// What the content comparisons hash (MatchInfo's rules, arena and character digests; mode-config declaration 3.3,
// 11.7; arena-rules-split declaration 3.6): each type's values through the Kernel's Hasher, never a file's bytes. The
// sim and character libraries have no Kernel, so their types' HashValue is here, found by argument-dependent lookup
// wherever this header is included.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/sim/AfterExtractRules.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/sim/CharacterStats.hpp"
#include "object_fps_pvp/sim/DamageRules.hpp"
#include "object_fps_pvp/sim/DeathRules.hpp"
#include "object_fps_pvp/sim/EffectDefinition.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/MovementAbility.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"
#include "object_fps_pvp/sim/ReachRules.hpp"
#include "object_fps_pvp/sim/SearchRules.hpp"
#include "object_fps_pvp/sim/EntryRules.hpp"
#include "object_fps_pvp/sim/DepartureRules.hpp"
#include "object_fps_pvp/sim/HarmRules.hpp"
#include "object_fps_pvp/sim/LagCompensationRules.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/sim/PlayerActionRules.hpp"
#include "object_fps_pvp/sim/RecordRules.hpp"
#include "object_fps_pvp/sim/SeatRules.hpp"
#include "object_fps_pvp/sim/TeammateRules.hpp"
#include "object_fps_pvp/sim/TimeLimitRules.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "engine/kernel/Hash.hpp"

#include <cstdint>

namespace object_fps_pvp::sim {
void HashValue(GYO::Kernel::Hasher& h, const MovementRules& v);
void HashValue(GYO::Kernel::Hasher& h, const MovementAbility& v);
void HashValue(GYO::Kernel::Hasher& h, const FallDamage& v);
void HashValue(GYO::Kernel::Hasher& h, const DamageRules& v);
void HashValue(GYO::Kernel::Hasher& h, const BodySize& v);
void HashValue(GYO::Kernel::Hasher& h, const SpawnPoint& v);
// An arena's own values (MatchInfo::arenaDigest): its map, bounds, floor, kill height and spawns. Not its id (compared
// on its own) nor its scene (the scene's content is compared on its own) nor its sky (the picture, not the play) nor its
// nav (the authority alone walks its monsters).
void HashValue(GYO::Kernel::Hasher& h, const ArenaContent& v);
// A weapon's rules (the rules digest): what every weapon has, then whether it has a magazine and, if so, the
// magazine's. Not its files (the picture, not the play).
void HashValue(GYO::Kernel::Hasher& h, const WeaponRules& v);
// An item's definition, whole (each optional part with a byte saying whether it is there): its id, name and description,
// slot kinds, weapon's index in the table, stack, ammunition, container, how it is taken and box on the ground. Its look
// is another type (ItemLook), the picture's: not hashed.
void HashValue(GYO::Kernel::Hasher& h, const ItemLine& v);
void HashValue(GYO::Kernel::Hasher& h, const ItemTake& v);
void HashValue(GYO::Kernel::Hasher& h, const ItemDefinition& v);
// An effect's definition, whole (each optional part with a byte saying whether it is there).
void HashValue(GYO::Kernel::Hasher& h, const EffectDefinition& v);
void HashValue(GYO::Kernel::Hasher& h, const DeathRules& v);
void HashValue(GYO::Kernel::Hasher& h, const InteractionRules& v);
void HashValue(GYO::Kernel::Hasher& h, const GroundItemRules& v);
void HashValue(GYO::Kernel::Hasher& h, const SearchRules& v);
void HashValue(GYO::Kernel::Hasher& h, const EntryRules& v);
void HashValue(GYO::Kernel::Hasher& h, const SeatRules& v);
void HashValue(GYO::Kernel::Hasher& h, const HarmRules& v);
void HashValue(GYO::Kernel::Hasher& h, const PlayerActionRules& v);
// (Left out and said true are the same rules.)
void HashValue(GYO::Kernel::Hasher& h, const RecordRules& v);
void HashValue(GYO::Kernel::Hasher& h, const TeammateRules& v);
void HashValue(GYO::Kernel::Hasher& h, const DepartureRules& v);
void HashValue(GYO::Kernel::Hasher& h, const TimeLimitRules& v);
void HashValue(GYO::Kernel::Hasher& h, const AfterExtractRules& v);
void HashValue(GYO::Kernel::Hasher& h, const LagCompensationRules& v);
void HashValue(GYO::Kernel::Hasher& h, const CharacterStats& v);
void HashValue(GYO::Kernel::Hasher& h, const EquipmentSlot& v);
void HashValue(GYO::Kernel::Hasher& h, const MeleeAttack& v);
void HashValue(GYO::Kernel::Hasher& h, const AnimationRules& v);
} // namespace object_fps_pvp::sim

namespace object_fps_pvp::character {
void HashValue(GYO::Kernel::Hasher& h, const HitShapeDefinition& v);
} // namespace object_fps_pvp::character

namespace object_fps_pvp::world {

// A Hasher's bytes as the 64-bit digest the comparisons carry.
[[nodiscard]] std::uint64_t Digest64(const GYO::Kernel::Hasher& hasher);

// The characters' digest (the user's decision U1, mode-config declaration 11.7; monster-body declaration 3.2): what the
// Match judges the shots on and a Client predicts and draws with -- which kind the players play and, of every kind in the
// table's order, its name, its body (its size), its movement, its base values (health), its parts (each one's row, in
// order), its equipment slots (each one's name and kind, in order), its default weapon, how long its body stays, its hit
// shapes and the one the name hangs from (hitbox.json), and of a model its catalog id, its skeleton (each node's name,
// parent and rest pose), the clips as retargeted onto it (every key), the masks and the animation rules. Left
// out, the picture, not the play: the meshes' vertices and the materials, the third-person
// weapon's mount, and the colors of a kind drawn as blocks.
[[nodiscard]] std::uint64_t CharacterDigest(const character::CharacterTable& characters);

// The arena's digest (MatchInfo::arenaDigest): its own values (HashValue(ArenaContent)). The rules a match plays with are its rules
// digest, kept apart, so another arena is known as another arena (built again on it), not as other rules (mode-config
// design review 2, S1).
[[nodiscard]] std::uint64_t ArenaDigest(const sim::ArenaContent& arena);

// One item's digest (focus-card declaration 3.2): its format's tag and its definition (HashValue(ItemDefinition)). The
// rules digest takes the items' digests in the table's order.
[[nodiscard]] std::uint64_t ItemDigest(const sim::ItemDefinition& item);

} // namespace object_fps_pvp::world
