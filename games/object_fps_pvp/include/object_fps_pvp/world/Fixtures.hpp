#pragma once

// What stands in a safehouse (safehouse research #414 6.1; safehouse-phase1 declaration S1-J4): the merchants, the
// stash chests and the deploy gates, three scene kinds (world/SceneKinds.hpp) of one shape, a box standing on the
// floor that a player's view meets (Interactable, a collider among the walls). Both ends put them before the first
// frame from the same scene. What a merchant or a chest opens is the Client's page (S3, S4: not the Match's, as
// opening a page changes no decision data); a gate is the leg's way out (S1-J5):
//
//   FixedUpdate/PostUpdate CountDepartures  the authority, after JudgeInteractions: each player who used a gate has
//                                           set off (by user: while the leg lasts; each, only while his player is
//                                           there, so coming again he sets off anew); when every player there (a
//                                           connected one: one in a vacant seat does not hold the others) has, the
//                                           leg ends (LegEnd, world/PvpWorld.hpp). Each gate's DeployState says how
//                                           many of how many. Who gets a DepartureRecord (world/Components.hpp), and
//                                           when, is the team rule's departure rule: each, the player that used the
//                                           gate, then; together, every player there, when the leg ends. The record
//                                           names the gate and its cutscene's length in steps (the Match ends the
//                                           game after them; a Client plays the gate's cutscene).

#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <set>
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

// A deploy gate: its box, and the cutscene played when a player sets off from it (cutscene product-deploy-shot J3): its
// timeline's asset id and length in seconds (none: an empty id, 0). The leg's way out.
struct DeployGate final {
    FixtureShape shape;
    std::string cutscene{};
    float cutsceneSeconds = 0.0F;
};
void HashValue(K::Hasher&, const DeployGate&);

// How many of the players there have set off (ready) of how many there are (needed). Decision data, replicated (Codec
// 1); the authority writes it on every gate.
struct DeployState final {
    std::uint8_t ready = 0;
    std::uint8_t needed = 0;
    friend bool operator==(const DeployState&, const DeployState&) = default;
};
void HashValue(K::Hasher&, const DeployState&);

// The users who have set off from this leg (the authority's: a Match or a Local World).
struct Departures final {
    std::set<std::uint64_t> users;
};
void HashValue(K::Hasher&, const Departures&);

// A merchant's id is 1 to this many bytes (as a scene's).
inline constexpr std::size_t kMaxMerchantIdBytes = 64;

inline constexpr const char* kMerchantsKind = "merchants";
inline constexpr const char* kStashKind = "stash";
inline constexpr const char* kDeployKind = "deploy";
[[nodiscard]] SceneKind MerchantsKind();
[[nodiscard]] SceneKind StashKind();
[[nodiscard]] SceneKind DeployKind();

} // namespace object_fps_pvp::world
