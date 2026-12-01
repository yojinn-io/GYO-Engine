#pragma once

// The interaction set (interact-door declaration section 2): a player presses E (PlayerInput's kPressInteract), the
// Match casts that step's view (the shot's ray) and, when the first collider it meets within reach is Interactable,
// writes Interacted. What an interaction does is the kind's own set: it reads Interacted and looks at its own
// component on the target (the doors: DoorState). The skeleton knows no kind and no prompt (Bevy's picking: the hit in
// one place, each author's System looks at the target's components). How far a player reaches a target is the
// target's own when it carries one (InteractionReach), else the mode's (InteractionRules): an optional component that
// overrides a default (inventory-i2 declaration 4.4).

#include "object_fps_pvp/world/GameplaySets.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/physics_3d/Physics3dError.hpp"

#include <cstdint>
#include <optional>

namespace object_fps_pvp::world {

// A target of the interaction: what kind it is is the other components on the entity.
struct Interactable final {};
void HashValue(K::Hasher&, const Interactable&);

// How far a player reaches a target without its own reach (metres from the eye), from the mode configuration's
// sets.interaction.reach.
struct InteractionRules final {
    float reach = 1.5F;
};
void HashValue(K::Hasher&, const InteractionRules&);

// How far a player reaches this target (metres from the eye), when it is not the mode's (InteractionRules). Put by the
// target's own set at both ends (a door's scene data, the items on the ground); not decision data.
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

// What a body's view would use: the first collider its view (ViewRay) meets (the items on the ground too), when that
// one is Interactable and no farther than its reach (its InteractionReach, else the mode's reach); the floor plane in
// between stops the view (as it stops a shot). The view is cast as far as the farthest reach; whatever it meets first
// decides (a wall, a door or a target beyond its own reach in front of another stops the view there). JudgeInteractions'
// rule, and a Client's Sim World asks it of its own player for the prompt (the one rule, both ends).
using Reaches = K::Query<K::Read<InteractionReach>>;
[[nodiscard]] GYO::Engine::Base::Result<std::optional<K::EntityId>, GYO::Engine::Physics3d::Physics3dError> FindInteraction(
    const Colliders& colliders, const K::Query<K::Read<Interactable>>& targets, const Reaches& reaches, const GameRules& rules,
    const PlayerBody& body, float defaultReach);

// The set's name, its table entry and the name of its judging System (a kind's System runs after it).
inline constexpr const char* kInteractionSet = "interaction";
inline constexpr const char* kJudgeInteractions = "JudgeInteractions";
[[nodiscard]] GameplaySet InteractionSet();

} // namespace object_fps_pvp::world
