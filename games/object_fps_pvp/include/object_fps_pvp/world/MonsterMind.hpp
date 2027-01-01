#pragma once

// What moves a monster (monster-brain declaration 3.4, 5): it perceives, it decides by its brain (sim/Brain.hpp, data)
// and its legs do it. A monster whose spawn names no brain has none of these components and stands where it was put.
//
//   FixedUpdate/Update      ThinkMonsters   after MovePlayers: every think_seconds, by its entity's number, not all in one
//                                           step: whom it notices, then sim::Decide, then what its legs are to do or which
//                                           attack it begins; in an attack it sees, and decides nothing until it is over
//                           (PickPosts: where a patrol or a search goes next, world/MonsterPatrol.hpp; RouteMonsters: the
//                           way there, world/MonsterRoute.hpp)
//                           WalkMonsters    each step: it turns and walks along its way, out of the others (MonsterCrowd.hpp);
//                                           one that falls out dies
//   FixedUpdate/PostUpdate  SenseMonsters   each step, after StrikePlayers: who shot this step, and whether at it
//
// All the authority's alone, and from the start tick on, as the players' input. Of all this a Client is told one thing, the
// mood (MonsterMood); it sees where a monster is (MonsterBody) and the attack it begins (MonsterAct).

#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/Noticing.hpp"
#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Physics3dError.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// What it has noticed of one player.
struct MonsterNotice final {
    K::EntityId player = 0;
    sim::Notice notice{};
};

// What a monster knows. Decision data, never rolled back, not replicated.
struct MonsterBrain final {
    // Its brain: an index into GameRules::brains.
    std::uint32_t brain = 0;
    // Those its point has on (MonsterHabits): of the point it came from, as it was brought out.
    sim::BehaviourSet behaviours = sim::UnsaidBehaviours();
    // Where it was brought out, and the way it faced.
    Math::Vec3 home{};
    float homeYaw = 0.0F;
    // Where it is in its brain (none: it has not thought yet).
    std::optional<sim::BrainStanding> standing{};
    // Of each player it has noticed something, by ascending id (always none if its sight takes no time).
    std::vector<MonsterNotice> notices{};
    // The player it is after (0: none), whether it saw it when it last thought, and when it last saw it. Only one it is certain
    // of.
    K::EntityId target = 0;
    bool seesTarget = false;
    std::uint64_t seenTick = 0;
    // Where it last knew somebody to be (none: it knows of nobody). Told by its eyes, its ears or a shot that struck it: it does
    // not follow whom it no longer sees.
    std::optional<Math::Vec3> lastKnown{};
    // Since it last thought: it heard a shot; it was struck by one.
    bool heard = false;
    bool hurt = false;
    // The first tick each of its kind's attacks may begin again, in their order.
    std::vector<std::uint64_t> attackReady{};
    // Whom the last landing by turns went to (sim::AttackAim::Turns; 0: nobody yet).
    K::EntityId lastAimed = 0;
};
void HashValue(K::Hasher& h, const MonsterBrain& v);

enum class MonsterAim : std::uint8_t {
    Stand,
    // To place; there, turned to yaw when it has one.
    Go,
    // Turned to place.
    Face,
    // To glances, one after another.
    Glance,
};
// What its legs are to do until it thinks again. Decision data, never rolled back, not replicated.
struct MonsterIntent final {
    MonsterAim aim = MonsterAim::Stand;
    Math::Vec3 place{};
    std::optional<float> yaw{};
    // Go's: how fast, of what its character walks.
    float speedScale = 1.0F;
    // Go's: where nobody can stand near place it stays where it is. Else it walks the way it was on to its end, as after
    // somebody it chases.
    bool orStays = false;
    // Glance's: the yaws it has yet to turn to, how long it holds each, and how long it has held the first.
    std::vector<float> glances{};
    double holdSeconds = 0.0;
    double heldSeconds = 0.0;
};
void HashValue(K::Hasher& h, const MonsterIntent& v);

// How its legs stand: what WalkBody keeps from step to step, and where and when it last came forward or had nowhere to
// walk (at the end of a way that does not get where it is to go it still has). Decision data, never rolled back, not replicated.
struct MonsterFooting final {
    float verticalVelocity = 0.0F;
    bool grounded = false;
    Math::Vec3 progressAt{};
    std::uint64_t progressTick = 0;
};
void HashValue(K::Hasher& h, const MonsterFooting& v);

// The mood its brain says it is in: a number of its kind's (sim::MoodNumber; 0: none). Written only as it changes: the tick
// it began is not told, a Client that sees it change knows it. Not in MonsterAct, which changes at other times: each would
// send the other. Decision data, never rolled back, replicated.
struct MonsterMood final {
    std::uint8_t mood = 0;
    friend bool operator==(const MonsterMood&, const MonsterMood&) = default;
};
void HashValue(K::Hasher& h, const MonsterMood& v);

// The players a monster may see. (A player SeatPlayers has not seated, without a PlayerMotion, is not in the match.)
using SeenPlayers = K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<CharacterKindId>, K::With<PlayerMotion>>;
// The nearest player it has in view at this very step, not as it last thought, of those it was certain of then (of equals the
// lowest id; 0: none). In view as for its brain: one it has turned away from and remembers, too (sim::ViewAt).
[[nodiscard]] GYO::Engine::Base::Result<K::EntityId, GYO::Engine::Physics3d::Physics3dError> NearestSeen(
    const Sightlines& walls, const GameRules& rules, const Areas& areas, const SeenPlayers& players, const MonsterBrain& mind,
    const sim::BodySize& size, const MonsterBody& body, const sim::LookTime& time);

struct ThinkMonstersSystem final {
    static constexpr std::string_view kName = "ThinkMonsters";
};
struct WalkMonstersSystem final {
    static constexpr std::string_view kName = "WalkMonsters";
};

// The components and the Systems, in every World. Called after RegisterMonsterStrikes, so the authority numbers before them
// stay.
void RegisterMonsterMinds(O::WorldSetup& setup);
// The mood and its replication, in every World. Called after every other registration, for the same reason.
void RegisterMonsterMoods(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
