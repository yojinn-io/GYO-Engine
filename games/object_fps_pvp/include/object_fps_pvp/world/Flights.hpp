#pragma once

// What is thrown and flies on its own (pvp-monster-bolt declaration 4): an entity that says once which kind of thing it is,
// who threw it, when and from where it sets out and how fast. Where it is then is told by the tick (FlightAt), at every end
// the same. It is there from the step its way is chosen in, before it leaves the hand, so that a Client has it in time.
//
//   FixedUpdate/Update      AimBolts   after ThinkMonsters, before the legs: a monster that throws a bolt turns to whom it
//                                      aims at; in the step its attack says (sim::AttackSteps::locks) it chooses the way
//   FixedUpdate/PostUpdate  FlyThings  after StrikePlayers: what each met on its way through this step; one that has ended
//                                      stays a while, so that whoever draws it learns where it stopped and why
//
// Both the authority's alone. A Client is told Flight and FlightEnd.

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::world {

// Written once, never rolled back, replicated.
struct Flight final {
    // What it is: an index into GameRules::flights.
    std::uint16_t kind = 0;
    K::EntityId by = 0;
    // The step it leaves in: it is at from then, and under way from the next on.
    std::uint64_t leaves = 0;
    Math::Vec3 from{};
    // Metres a second.
    Math::Vec3 velocity{};
};
void HashValue(K::Hasher& h, const Flight& v);

enum class FlightStop : std::uint8_t {
    // A wall, the floor or a doorway.
    Wall,
    Player,
    // As far as its kind flies; or there is no arena or match left to fly in.
    Spent,
    // Who was to throw it died first.
    NotLeft,
};
// A flight that is over: in which step, where and why. Written once, never rolled back, replicated.
struct FlightEnd final {
    std::uint64_t tick = 0;
    Math::Vec3 at{};
    FlightStop why = FlightStop::Spent;
};
void HashValue(K::Hasher& h, const FlightEnd& v);

// Whom a monster aims its bolt at, of the attack it is in (only a kind with a bolt has one). Its own, not what its brain
// knows: that changes its mind, and this does not. Decision data, never rolled back, not replicated.
struct BoltAim final {
    // (0: nobody is left that it sees.)
    K::EntityId target = 0;
    // Where the target was the step before, in view or not (none: no step before).
    std::optional<Math::Vec3> feet{};
    // What it last saw of the target and aims at, how wide that one is, and how fast over the ground (none out of view).
    Math::Vec3 place{};
    float radius = 0.0F;
    Math::Vec3 velocity{};
};
void HashValue(K::Hasher& h, const BoltAim& v);

// Every kind of thing that flies: the bolts of the characters, in their order.
[[nodiscard]] std::vector<FlightKind> FlightKindsOf(const character::CharacterTable& characters);

// Where it is at a tick, if nothing has stopped it (before it leaves: where it sets out).
[[nodiscard]] Math::Vec3 FlightAt(const Flight& flight, std::uint64_t tick, std::uint64_t stepNanoseconds);

// The components, what is replicated of them and the Systems, in every World. Called after every other registration, so the
// authority numbers before them stay.
void RegisterFlights(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
