#pragma once

// Items lying on the ground, a player picking them up, and the moves of the items a player carries (inventory-i2
// declaration section 4; inventory-i4-move declaration 4.1). They are a player's ability, whatever placed the item (a
// scene's pickup point: world/Pickups.hpp; a drop): RegisterGroundItems registers them in every World, with no
// condition. A player picks an item up through the interaction (E, the view, the item's reach): the authority takes
// OnGround off and inserts its ItemIn in one batch, or adds a stack's rounds to the stacks the player has, leaving what
// does not fit on the ground. A player moves, splits and drops what it carries by requests (world/ItemRequests.hpp).
// The tree a holder carries is world/ItemTree.hpp; the plans over it, world/ItemPlans.hpp.
//
//   FixedUpdate/First      PoseGroundItems  both ends: an item on the ground gets its box, pose, Interactable and the
//                                           rules' ground item reach; one picked up loses them
//   FixedUpdate/PostUpdate MoveItems        the authority, in ItemMoveSet, after JudgeInteractions: each Interacted and
//                                           PickUpAsked at an item on the ground and each request waiting in the
//                                           ItemInbox, by the actor's ascending id (its E first, then its pickup, then
//                                           its requests as put); each move sees where the step's earlier ones left the
//                                           items

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <string_view>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;

// The Systems that move items at the authority (integration S11, inventory-i4-death declaration Q2 D): one set of the
// fixed schedule, after JudgeShots and StrikePlayers, ordered as a whole; one rule of where an item may go. Its members: LeaveCorpses (a
// death's items to a corpse: world/Corpses.hpp) and DropMonsterLoot (a monster's loot: world/MonsterLoot.hpp) before MoveItems (E and the requests). A new way an item moves at the
// authority joins it.
struct ItemMoveSet final : K::SetLabel {
    static constexpr std::string_view kName = "ItemMoveSet";
};

// An item's box on the ground and its pose there (the box's centre half its height above the position, turned about +Y
// by the yaw, as a target's).
[[nodiscard]] GYO::Engine::Physics3d::Cuboid GroundBox(const GameRules& rules, const Item& item);
[[nodiscard]] GYO::Engine::Transform::Transform GroundPose(const GameRules& rules, const Item& item, const OnGround& lying);


// The items on the ground and their moves: PoseGroundItems, the item requests (RegisterItemRequests) and MoveItems.
void RegisterGroundItems(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
