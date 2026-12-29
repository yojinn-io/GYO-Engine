#pragma once

// What a monster leaves when it dies (pvp-monster-loot declaration 4), as its spawn says (MonsterLoot, world/MonsterSpawns.hpp):
// a roll of a loot table, in the slots of a corpse of its kind or on the ground around it, for so long. The corpse is
// searched as a player's is (world/Search.hpp): it is left empty too, since one that is missing would tell what a search
// is for.
//
//   FixedUpdate/Update      ClearRemains     the authority: what a monster left is gone, with what is in it, when its time
//                                            is over; an emptied corpse as soon as nobody searches it
//   FixedUpdate/PostUpdate  DropMonsterLoot  the authority, in ItemMoveSet before MoveItems: each dead monster that has not
//                                            left its loot yet leaves it
//   FixedUpdate/Last        KeepTaken        the authority: what somebody took off the ground is theirs, and goes no more

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <limits>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// On a monster whose spawn has loot, from its spawn until it has left it: which spawn it is of (an index into
// GameRules::monsterSpawns), and the point that brought it out with how many that had brought out before -- what its roll
// is keyed by, so that nothing the players do changes what the n-th of a point leaves. Being there is what lets it leave
// loot: taken off with the loot's making, a monster leaves it once. Decision data of the authority, never rolled back.
struct MonsterDrop final {
    std::uint32_t spawn = 0;
    K::EntityId point = 0;
    std::uint64_t turn = 0;
    friend bool operator==(const MonsterDrop&, const MonsterDrop&) = default;
};
void HashValue(K::Hasher& h, const MonsterDrop& v);

// On what a monster left: its corpse, or its item on the ground until somebody takes it (KeepTaken). goneTick: the first
// step it is gone at (kNever: it stays as long as the match). Decision data of the authority, never rolled back.
struct MonsterRemains final {
    static constexpr std::uint64_t kNever = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t goneTick = kNever;
    friend bool operator==(const MonsterRemains&, const MonsterRemains&) = default;
};
void HashValue(K::Hasher& h, const MonsterRemains& v);

// The components and the Systems, in every World. After every registration that was there before it: their authority numbers stay.
void RegisterMonsterLoot(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
