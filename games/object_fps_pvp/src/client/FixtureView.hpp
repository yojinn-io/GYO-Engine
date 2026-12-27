#pragma once

// What the Client shows of a scene's fixtures (safehouse-phase1 declaration S1-J4): the Sim World's picture carries each
// one's box (FixtureSnapshot); the Frame World puts it on the entity of the same id, in its colour where the scene stands it,
// whatever it is. What the interaction key does at one is the faces' to say (FaceOf): a loot chest's is its Container's.

#include "client/ClientExchange.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <optional>
#include <vector>

namespace object_fps_pvp::client {

// Frame World: a fixture as shown (what its picture says of it).
struct ShownFixture final {
    // Not in the World summary: the Frame World's copy of the picture, not simulation state.
    static constexpr bool kInSummary = false;

    PW::FixtureShape shape;
};

// Of the Sim (or Solo) World, for its picture: every entity with a FixtureShape, by ascending id.
[[nodiscard]] std::vector<FixtureSnapshot> FixturesOf(K::World& world);

// Solo World: its player came from a multiplayer game (ScreenChange::afterMulti), so a gate says it goes without the others.
struct LeftTheOthers final {
    static constexpr bool kInSummary = false;
    bool value = false;
};

// The fixtures' answers to FaceOf: a merchant opens its talk, a stash chest the stash page; a deploy gate sets off
// (DeployAction), an extraction point ends the round, taking out what the player carries.
[[nodiscard]] std::optional<ActionFace> MerchantFace(K::World& world, K::EntityId id);
[[nodiscard]] std::optional<ActionFace> StashFace(K::World& world, K::EntityId id);
[[nodiscard]] std::optional<ActionFace> DeployFace(K::World& world, K::EntityId id);
[[nodiscard]] std::optional<ActionFace> ExtractFace(K::World& world, K::EntityId id);

// Frame World, the exchange in: each fixture of the picture on the entity of its id; one no longer in it goes.
void ApplyFixtures(K::World& world, const WorldSnapshot& snapshot);

// Frame World: the types (in every screen, with the other Frame types).
void RegisterFixtureViewTypes(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
