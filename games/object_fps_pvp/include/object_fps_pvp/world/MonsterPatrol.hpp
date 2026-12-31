#pragma once

// Where a monster's patrol takes it (pvp-monster-patrol declaration 4): its brain goes to its post and rests there
// (sim/Brain.hpp); this says which place the post is. With a route on its point it is the next of the route, else a place
// of its own about its home. And the places its brain has it pick about another (sim::RingPlace; pvp-monster-melee-brains
// declaration 2), as it searches about where somebody was.
//
//   FixedUpdate/Update      ThinkMonsters   (world/MonsterMind.hpp) as a rest begins the next post is known, or looked for
//                           PickPosts       after ThinkMonsters, before RouteMonsters: looks for one post or place, of the
//                                           monster that has waited the longest
//
// The authority's alone, as MonsterMind.hpp's.

#include "object_fps_pvp/sim/Behaviours.hpp"
#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

struct MonsterBrain;

struct PatrolPoint final {
    Math::Vec3 at{};
};
enum class PatrolEnd : std::uint8_t {
    // The way it came.
    Back,
    // Home, and round again.
    Loop,
};
// Begins at home, which is a stop as the others are.
struct PatrolRoute final {
    std::vector<PatrolPoint> points;
    PatrolEnd atEnd = PatrolEnd::Back;
    // How long it rests at each, from the first to the second (none: as its brain says).
    std::optional<double> restSeconds{};
    double restToSeconds = 0.0;
};

// What a monster point says its monsters do of their own, beside it on its entity. Apart from MonsterPoint, for it is not
// in the scene's digest: only the authority reads it, so a Client with another plays no differently.
struct MonsterHabits final {
    sim::BehaviourSet behaviours = sim::UnsaidBehaviours();
    std::optional<PatrolRoute> route{};
};
void HashValue(K::Hasher& h, const MonsterHabits& v);

// How it stands with its post.
enum class PostState : std::uint8_t {
    Known,
    // It draws places of its own, one a step (PickPosts).
    Looking,
    // It is home and found none: it stays until its rest is over, and looks again (KeepResting).
    Nowhere,
};

// The place its brain has it pick (sim::RingPlace), and the rest it picks it in. Apart from its post and the rest there:
// who comes back from a search goes on with the round it was on. One at a time: for another of its brain's it begins anew.
struct RingPick final {
    // Which of its brain's places it is one of; and the state that keeps it (sim::KeeperOf), which it came to then.
    std::uint32_t place = 0;
    std::uint32_t keeper = 0;
    std::uint64_t keptSince = 0;
    // Nothing: it looks for one, since when, and how many places were no good.
    std::optional<Math::Vec3> at{};
    std::uint64_t lookedSince = 0;
    std::uint32_t tries = 0;
    // Whether it went for it. Once it is there after that, it is used up.
    bool setOut = false;
    // Its rest: until when, and the way it looks about from.
    std::uint64_t restUntil = 0;
    float restYaw = 0.0F;
};

// Decision data, never rolled back, not replicated.
struct MonsterPatrol final {
    // The point it came from, whose MonsterHabits it has.
    K::EntityId point = 0;
    Math::Vec3 post{};
    // Which stop of its route the post is (0: home), and whether it is on its way back.
    std::uint32_t stop = 0;
    bool back = false;
    // Whether it went for its post since it last rested. Only then a rest is at it, and the next post is due.
    bool setOut = false;
    // Its rest: until when, and the way it looks about from, with where it stood as it took that (none: it has not rested).
    std::uint64_t restUntil = 0;
    float restYaw = 0.0F;
    std::optional<Math::Vec3> restedAt{};
    PostState postState = PostState::Known;
    // Looking's: since when, and how many places were no good.
    std::uint64_t lookedSince = 0;
    std::uint32_t tries = 0;
    std::optional<RingPick> pick{};
};
void HashValue(K::Hasher& h, const MonsterPatrol& v);

// A monster that rests, as ThinkMonsters tells it.
struct Resting final {
    K::EntityId monster = 0;
    const sim::Rest& rest;
    Math::Vec3 home{};
    float homeYaw = 0.0F;
    bool atHome = false;
    Math::Vec3 feet{};
    float yaw = 0.0F;
    std::uint64_t now = 0;
    std::uint64_t stepNanos = 0;
};
// Its rest begins: for how long, from which way it looks about, and the next post, or the look for one.
void BeginRest(MonsterPatrol& patrol, const std::optional<PatrolRoute>& route, const Resting& resting);
// Its rest goes on. One that is home, and found nowhere to go, rests once more and looks again.
void KeepResting(MonsterPatrol& patrol, const std::optional<PatrolRoute>& route, const Resting& resting);

// A monster whose brain has places to pick, as ThinkMonsters tells it once it has decided.
struct Picking final {
    K::EntityId monster = 0;
    const sim::Brain& brain;
    const sim::BrainDecision& decision;
    const MonsterBrain& mind;
    // Whether it is at the place it picked.
    bool there = false;
    Math::Vec3 feet{};
    float yaw = 0.0F;
    std::uint64_t now = 0;
    std::uint64_t stepNanos = 0;
};
// Forgets a pick that is used up or whose keeper it left, and begins the look for another where what it does now asks for one.
void TendPick(std::optional<RingPick>& pick, const Picking& picking);

struct PickPostsSystem final {
    static constexpr std::string_view kName = "PickPosts";
};

// The components and the System, in every World.
void RegisterMonsterPatrols(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
