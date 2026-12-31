#pragma once

// What stands in a safehouse (safehouse research #414 6.1; safehouse-phase1 declaration S1-J4) -- the merchants, the
// stash chests and the deploy gates -- and a map's extraction points (pvp-extraction-loop declaration 2.1: what using one
// does is world/RoundEnd.hpp), loot chests (loot-tables declaration 2.4: what fills one is world/LootChests.hpp) and
// switches (scene-binding declaration 4.3: what turns one is world/OnOff.hpp), and quest boards (quest-board declaration 4.4),
// seven scene kinds (world/SceneKinds.hpp) of one shape, a box standing on its place
// that a player's view meets (Interactable, a collider among the walls). Both ends put them before the first
// frame from the same scene. What a merchant, a chest or a board opens is the Client's page (S3, S4: not the Match's, as
// opening a page changes no decision data); a gate is the leg's way out (S1-J5):
//
//   FixedUpdate/PostUpdate CountDepartures  the authority, after RunBindings: who has set off is the team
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

#include "object_fps_pvp/world/FixtureShape.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <set>
#include <string>

namespace object_fps_pvp::world {

// A merchant standing here: which one (its id in the merchants' data, which only a Client reads: the scene does not check
// it). Its box, as every fixture's, is its entity's FixtureShape.
struct MerchantStand final {
    std::string merchant;
};
void HashValue(K::Hasher&, const MerchantStand&);

// A stash chest. It opens the player's stash (the save's, a Client's page). This and the next three have no field: which
// entities hold them is all they say (as Interactable).
struct StashChest final {
    friend void HashValue(K::Hasher&, const StashChest&) {}
};

// A quest board. It opens the player's quests (the save's, a Client's page), all of the content's: which ones is not the scene's
// to say.
struct QuestBoard final {
    friend void HashValue(K::Hasher&, const QuestBoard&) {}
};

// A deploy gate: the leg's way out.
struct DeployGate final {
    friend void HashValue(K::Hasher&, const DeployGate&) {}
};

// An extraction point: a player that uses it is out with what it carries (world/RoundEnd.hpp JudgeRounds).
struct ExtractPoint final {
    friend void HashValue(K::Hasher&, const ExtractPoint&) {}
};

// A loot chest: the table that fills it (an index into GameRules::loot, one that never gives more items than
// the slots). Its slots and its name are its entity's Container and DisplayName (world/Containers.hpp).
struct LootChest final {
    std::uint32_t table = 0;
};
void HashValue(K::Hasher&, const LootChest&);
// What a chest whose data names nothing is called.
inline constexpr const char* kChestNameId = "chest";

// A switch's color while it is on (off: its FixtureShape's). The picture's: not in the scene digest.
struct SwitchLight final {
    GYO::Engine::Math::Vec3 on{};
};
void HashValue(K::Hasher&, const SwitchLight&);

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
inline constexpr const char* kQuestBoardsKind = "quest_boards";
inline constexpr const char* kDeployKind = "deploy";
inline constexpr const char* kExtractsKind = "extracts";
inline constexpr const char* kChestsKind = "chests";
inline constexpr const char* kSwitchesKind = "switches";
[[nodiscard]] SceneKind MerchantsKind();
[[nodiscard]] SceneKind StashKind();
[[nodiscard]] SceneKind QuestBoardsKind();
[[nodiscard]] SceneKind DeployKind();
[[nodiscard]] SceneKind ExtractsKind();
[[nodiscard]] SceneKind ChestsKind();
[[nodiscard]] SceneKind SwitchesKind();

} // namespace object_fps_pvp::world
