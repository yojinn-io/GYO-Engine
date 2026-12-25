#pragma once

// What stands in a safehouse (safehouse research #414 6.1; safehouse-phase1 declaration S1-J4) -- the merchants, the
// stash chests and the deploy gates -- and a map's extraction points (pvp-extraction-loop declaration 2.1: what using one
// does is world/RoundEnd.hpp) and loot chests (loot-tables declaration 2.4: what fills one is world/LootChests.hpp),
// five scene kinds (world/SceneKinds.hpp) of one shape, a box standing on the
// floor that a player's view meets (Interactable, a collider among the walls). Both ends put them before the first
// frame from the same scene. What a merchant or a chest opens is the Client's page (S3, S4: not the Match's, as
// opening a page changes no decision data); a gate is the leg's way out (S1-J5):
//
//   FixedUpdate/PostUpdate CountDepartures  the authority, after JudgeInteractions: who has set off is the team
//                                           rule's departure rule. Each: a player that uses a gate is given a
//                                           DepartureRecord (world/Components.hpp) then, the one fact of it (its player
//                                           gone, so is the fact: coming again he sets off anew). Together: a user that
//                                           uses a gate is kept in Departures while the leg lasts, and every player
//                                           there is given a record when the leg ends. When every player there (a
//                                           connected one: one in a vacant seat does not hold the others) has set off,
//                                           the leg ends (LegEnd, world/PvpWorld.hpp). Each gate's DeployState says how
//                                           many of how many. The record names the gate (a Client plays its
//                                           cutscene, DeployCutscene; the Match waits for the Client, never for the
//                                           cutscene: EndLeg).

#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <set>
#include <span>
#include <string>

namespace object_fps_pvp::world {

// What the scene says of a fixture (a value of each kind's component): a box of `size` (width, height, depth) standing
// on its bottom's centre `at`, turned `yaw` (PlayerBody's yaw), and its picture's color. Not decision data: both ends
// read it from the same scene (the scene digest: its box; the color is the picture's, as a door's).
struct FixtureShape final {
    GYO::Engine::Math::Vec3 at{};
    float yaw = 0.0F;
    GYO::Engine::Math::Vec3 size{1.0F, 1.0F, 1.0F};
    GYO::Engine::Math::Vec3 color{};
};
void HashValue(K::Hasher&, const FixtureShape&);

// The box and where it stands: its centre half its height above `at`, turned about +Y by the yaw (as a target's).
[[nodiscard]] GYO::Engine::Physics3d::Cuboid FixtureBox(const FixtureShape& shape);
[[nodiscard]] GYO::Engine::Transform::Transform FixturePose(const FixtureShape& shape);

// A merchant standing here: its box, and which one (its id in the merchants' data, which only a Client reads: the scene
// does not check it).
struct MerchantStand final {
    FixtureShape shape;
    std::string merchant;
};
void HashValue(K::Hasher&, const MerchantStand&);

// A stash chest: its box. It opens the player's stash (the save's, a Client's page).
struct StashChest final {
    FixtureShape shape;
};
void HashValue(K::Hasher&, const StashChest&);

// A deploy gate: its box. The leg's way out.
struct DeployGate final {
    FixtureShape shape;
};
void HashValue(K::Hasher&, const DeployGate&);

// An extraction point: its box. A player that uses it is out with what it carries (world/RoundEnd.hpp JudgeRounds).
struct ExtractPoint final {
    FixtureShape shape;
};
void HashValue(K::Hasher&, const ExtractPoint&);

// A loot chest: its box, how many slots it has (from the first of ChestSlots) and the table that fills it (an index into
// GameRules::loot, one that never gives more items than the slots). It stands where it is and is searched there, as a
// corpse is (world/ItemTree.hpp StandingSlots).
struct LootChest final {
    FixtureShape shape;
    std::uint32_t slots = 0;
    std::uint32_t table = 0;
};
void HashValue(K::Hasher&, const LootChest&);

// The most slots a scene may give a chest (the page shows any number, turning pages: client/InventoryView.hpp).
inline constexpr std::uint32_t kMaxChestSlots = 24;
// A chest's slot list: any item goes in each. The lists of all chests are the first slots of one that is never gone.
[[nodiscard]] std::span<const sim::EquipmentSlot> ChestSlots(const LootChest& chest);

// The cutscene a Client plays when its player sets off from a gate (cutscene product-deploy-shot revision 3, section
// 8.2): its timeline's asset id. Only on a gate whose data names one (none: no cutscene). The picture's, as a fixture's
// color: not in the scene digest (the authority never uses it), not replicated (both ends put it from the scene).
struct DeployCutscene final {
    std::string timeline;
};
void HashValue(K::Hasher&, const DeployCutscene&);

// How many of the players there have set off (ready) of how many there are (needed). Decision data, replicated (Codec
// 1); the authority writes it on every gate.
struct DeployState final {
    std::uint8_t ready = 0;
    std::uint8_t needed = 0;
    friend bool operator==(const DeployState&, const DeployState&) = default;
};
void HashValue(K::Hasher&, const DeployState&);

// Together: the users who have used a gate in this leg (the authority's: a Match or a Local World). Each keeps none
// (DepartureRecord is the fact).
struct Departures final {
    std::set<std::uint64_t> users;
};
void HashValue(K::Hasher&, const Departures&);

// A merchant's id is 1 to this many bytes (as a scene's).
inline constexpr std::size_t kMaxMerchantIdBytes = 64;

inline constexpr const char* kMerchantsKind = "merchants";
inline constexpr const char* kStashKind = "stash";
inline constexpr const char* kDeployKind = "deploy";
inline constexpr const char* kExtractsKind = "extracts";
inline constexpr const char* kChestsKind = "chests";
[[nodiscard]] SceneKind MerchantsKind();
[[nodiscard]] SceneKind StashKind();
[[nodiscard]] SceneKind DeployKind();
[[nodiscard]] SceneKind ExtractsKind();
[[nodiscard]] SceneKind ChestsKind();

} // namespace object_fps_pvp::world
