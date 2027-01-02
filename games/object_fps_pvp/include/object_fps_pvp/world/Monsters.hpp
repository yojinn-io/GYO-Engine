#pragma once

// The monsters (monster-body declaration): characters no player plays, brought out by the points a scene places. A
// monster is an entity of its own, made and removed only by the authority and sent to every Client; what it is comes
// from its kind (CharacterKindId), so another monster is another folder of data. It stands where its point put it, unless its
// spawn names a brain (world/MonsterMind.hpp).
//
//   FixedUpdate/Update      RemoveMonsters   the authority: a dead one is gone once its kind's remains_seconds are over
//                           SpawnMonsters    the authority: a point whose monster is gone brings out the next when due
//   FixedUpdate/PostUpdate  JudgeShots       (the core's) a shot hurts it, by its own kind's parts, and kills it

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/MonsterSpawns.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace object_fps_pvp::world {

// How the legs of a monster on a model go: where in a round of its walk it is, in 65536ths of it, and how much it walks, from 0
// (it stands) to 255, and how much of that is running, from 0 to 255 (MonsterPose.hpp). The Match counts it and sends it: one who comes in the middle has no steps to count it
// from. 0 of any other.
struct MonsterGait final {
    std::uint16_t round = 0;
    std::uint8_t walking = 0;
    std::uint8_t running = 0;
    friend bool operator==(const MonsterGait&, const MonsterGait&) = default;
};

// Where a monster stands: its feet and the way it faces (as PlayerBody's). Not a PlayerBody: a Client predicts its own
// player's and rolls it back, a monster's is only the authority's to write. Decision data, never rolled back, replicated.
struct MonsterBody final {
    Math::Vec3 feet{};
    float yaw = 0.0F;
    MonsterGait gait{};
    friend bool operator==(const MonsterBody& a, const MonsterBody& b) noexcept {
        return a.feet.x == b.feet.x && a.feet.y == b.feet.y && a.feet.z == b.feet.z && a.yaw == b.yaw && a.gait == b.gait;
    }
};
void HashValue(K::Hasher& h, const MonsterBody& v);

// What a monster has left, in milli-points, and its death: the tick its HP was gone (0: it lives) and whose shot took
// the last of it. hurtTick: when its model was last seen to be hurt (0: not yet; Flinches). Its body stays a while after (its kind's remains_seconds), struck by nothing. Decision data, never
// rolled back, replicated.
struct MonsterHealth final {
    std::uint32_t hp = 0;
    std::uint64_t hurtTick = 0;
    std::uint64_t deathTick = 0;
    K::EntityId killer = 0;
    [[nodiscard]] bool Alive() const { return deathTick == 0; }
    friend bool operator==(const MonsterHealth&, const MonsterHealth&) = default;
};
void HashValue(K::Hasher& h, const MonsterHealth& v);

// A monster point as the scene says (on its scene entity at every end): where its monster stands, which way it faces,
// what comes (an index into GameRules::monsterSpawns) and, when it comes again, how long after a death (nullopt: one a
// match). Not decision data: both ends read it from the same scene (the scene digest).
struct MonsterPoint final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    std::uint32_t spawn = 0;
    std::optional<double> respawnSeconds;
};
void HashValue(K::Hasher& h, const MonsterPoint& v);

// The last monster a point brought out (0: none yet; it may be gone since) and the first tick it may bring out the next
// (none yet: 0, so the first step does); turns, how many it brought out so far. Only the authority's.
struct MonsterSlot final {
    K::EntityId monster = 0;
    std::uint64_t readyTick = 0;
    std::uint64_t turns = 0;
    friend bool operator==(const MonsterSlot&, const MonsterSlot&) = default;
};
void HashValue(K::Hasher& h, const MonsterSlot& v);

struct SpawnMonstersSystem final {
    static constexpr std::string_view kName = "SpawnMonsters";
};
struct RemoveMonstersSystem final {
    static constexpr std::string_view kName = "RemoveMonsters";
};

// The points' scene kind. It registers nothing itself: RegisterMonsters does, after everything that was there before the
// monsters (a scene kind's own registration comes too early for that).
inline constexpr const char* kMonstersKind = "monsters";
[[nodiscard]] SceneKind MonstersKind();

// The components, what is replicated and the Systems, in every World. Called after every other registration, so the
// authority numbers and the wire ids before it stay.
void RegisterMonsters(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
