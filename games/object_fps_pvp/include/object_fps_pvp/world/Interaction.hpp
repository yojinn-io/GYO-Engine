#pragma once

// The interaction (interact-door declaration section 2): a player presses E (PlayerInput's kPressInteract; held at a
// container on the ground, kPressPickUp: PickUpAsked), the
// Match casts that step's view (the shot's ray) and, when the first collider it meets within reach is Interactable,
// writes Interacted. What that does is the target's: what its "used" is bound to (world/Bindings.hpp), each done by the
// System of the kind asked, which looks at its own component there (the doors: DoorState). The skeleton knows no kind and no prompt (Bevy's picking: the
// hit in one place, each author's System looks at the target's components). How far a player reaches a target is the
// target's own when it carries one (InteractionReach), else the rules' (GameRules::interaction): an optional component that
// overrides a default (inventory-i2 declaration 4.4).
//
// A player's ability, not a part of a map: registered in every World and run with no condition (an arena without an
// Interactable has nothing it meets; map-is-map declaration 3.1).

#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/physics_3d/Physics3dError.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::world {

// A target of the interaction: what kind it is is the other components on the entity.
struct Interactable final {
    // In the World summary by being there: it has no field, so its hash writes nothing and the summary has which
    // entities hold it.
    friend void HashValue(K::Hasher&, const Interactable&) {}
};

// How far a player reaches this target (metres from the eye), when it is not the rules' (GameRules::interaction). Put at
// both ends by what places the target (a door's scene data, the items on the ground); not decision data.
struct InteractionReach final {
    float metres = 0.0F;
};
void HashValue(K::Hasher&, const InteractionReach&);

// A player used a target at this step (a decision message: written by the Match and a Local World, in ascending
// actor order).
struct Interacted final {
    K::EntityId actor = 0;
    K::EntityId target = 0;
    std::uint64_t tick = 0;
};

// A player asked to pick a target up at this step (kPressPickUp; written as Interacted is). A message of its own, so that
// what E does at a kind of target (a door, a gate) is not asked of it. MoveItems alone reads it.
struct PickUpAsked final {
    K::EntityId actor = 0;
    K::EntityId target = 0;
    std::uint64_t tick = 0;
};

// What a body's view (kind: its character's) would use: the first collider its view (ViewRay) meets (the items on the ground too), when that
// one is Interactable and no farther than its reach (its InteractionReach, else the rules' interaction reach); the floor plane in
// between stops the view (as it stops a shot). The view is cast as far as the farthest reach; whatever it meets first
// decides (a wall, a door or a target beyond its own reach in front of another stops the view there). JudgeInteractions'
// rule, and a Client's Sim World asks it of its own player for the prompt (the one rule, both ends).
using Reaches = K::Query<K::Read<InteractionReach>>;
[[nodiscard]] GYO::Engine::Base::Result<std::optional<K::EntityId>, GYO::Engine::Physics3d::Physics3dError> FindInteraction(
    const Colliders& colliders, const K::Query<K::Read<Interactable>>& targets, const Reaches& reaches, const GameRules& rules,
    CharacterKindId kind, const PlayerBody& body);

// The judging System as an order target (a target kind's System runs after it), and its registration: Interactable,
// InteractionReach, the Interacted message and JudgeInteractions.
struct JudgeInteractionsSystem final {
    static constexpr std::string_view kName = "JudgeInteractions";
};
void RegisterInteraction(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
