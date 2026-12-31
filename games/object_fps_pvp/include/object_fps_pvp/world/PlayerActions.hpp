#pragma once

// Whether a player may do what it asks to do (pvp-stage-item-rules declaration 2): one chain of rules, asked in order.
// A rule can only refuse; the first that does ends the asking and says why, and what none refuses may be done. So whether
// an action is done does not hang on the order, only the reason the player is told does. Two tables: what holds in every
// game, always asked first (PlayerActions.cpp; no stage and no test can take it away), then the stage's (GameRules::actionRules).
//
// What is judged here is what the actor, the action, the item and the stage's rules tell. What only the doing finds out
// (where the item is and what its new place would hold: ItemPlans.hpp; a cooldown, an empty magazine: UseWeapons;
// free hands, HP to give: JudgeUse) is asked where it is done. The authority and a Client's prediction ask the same
// function, so a rule reads only what both have.

#include "object_fps_pvp/world/ItemOps.hpp"

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <vector>

namespace object_fps_pvp::sim {
struct WeaponRules;
} // namespace object_fps_pvp::sim

namespace object_fps_pvp::world {

struct GameRules;
struct Item;

enum class PlayerAction : std::uint8_t {
    Drop,    // an item it carries onto the ground
    PickUp,  // an item off the ground
    Search,  // begin or go on searching a holder: a container on the ground, a corpse, a chest
    Move,    // an item, or part of a stack, to another slot it reaches
    Fire,    // the weapon in hand, the fists too; an empty magazine's click
    Reload,  // begin to
    Use,     // begin to use an item it carries
    Stash,   // an item between what it carries and what is kept outside the World
};

// One asking. The same facts whoever asks.
struct ActionAsked final {
    PlayerAction action = PlayerAction::Drop;
    const GameRules& rules;
    bool playing = false;  // the game has begun (IsPlaying)
    bool alive = false;
    // The item dropped, picked up, moved, searched or used, or the weapon in hand. None: no item (the fists; a
    // corpse, a chest; a door E is pressed at), or one the actor does not reach or know, which the doing refuses.
    const Item* item = nullptr;
    // The final rules of the weapon in hand: always there for Fire and Reload, none for the others.
    const sim::WeaponRules* weapon = nullptr;
};

// Actions as a set, a bit each.
using PlayerActionSet = std::uint32_t;
[[nodiscard]] constexpr PlayerActionSet ActionSet(const std::initializer_list<PlayerAction> actions) {
    PlayerActionSet set = 0;
    for (const PlayerAction action : actions) set |= PlayerActionSet{1} << static_cast<std::uint32_t>(action);
    return set;
}
inline constexpr PlayerActionSet kEveryAction = ~PlayerActionSet{0};

// One rule, a row of a table: asked of its actions only. refuses reads what it is given and nothing else (a step
// simulated again asks again and must be told the same): none, or why not.
struct ActionRule final {
    PlayerActionSet actions = 0;
    std::optional<ItemRefusal> (*refuses)(const ActionAsked&) = nullptr;
};

// The rules of the stage, in the order they are asked: what GameRules::actionRules is unless a test sets it.
[[nodiscard]] std::vector<ActionRule> StageActionRules();

// None: it may be done. Else the first refusal.
[[nodiscard]] std::optional<ItemRefusal> JudgeAction(const ActionAsked& asked);

} // namespace object_fps_pvp::world
