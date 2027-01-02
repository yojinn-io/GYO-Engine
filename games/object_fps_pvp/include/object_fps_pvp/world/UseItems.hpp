#pragma once

// Using an item (pvp-effects-round1 declaration 4.5): a player takes one of a stack it carries (sim::ItemTake) over the
// item's seconds, its hands on it alone: the weapon in hand is put away and kept down, nothing is fired or reloaded, it
// walks slower. One of the stack is used up as it ends, and only then; a use that ends before uses up nothing.
//
//   begins      MoveItems, where a request asks for it (ItemOpKind::Use); UseItems, as Q is pressed (kPressQuickUse), for
//               the item in the quick slot: JudgeUse says whether it may
//   ends whole  UseItems, at the tick it is over
//   ends early  SwitchWeapons, as another weapon is taken out; UseItems, as Q is pressed again, or once the item is carried no more or its player dead

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemOps.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"

#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>

namespace object_fps_pvp::world {

// The player's own slot (from 1) whose item Q uses: the first of the kind "quick" (0: the character has none, and Q does
// nothing). One stack used up there is followed by the next the player carries (PlanRefill).
[[nodiscard]] std::uint32_t QuickSlot(const GameRules& rules);

// How an item of a definition is taken (nullptr: it is not used, or this end does not know it).
[[nodiscard]] const sim::ItemTake* TakeOf(const GameRules& rules, std::uint32_t definition);

// What taking an item would do to a body now. Any: something at all (else a use is refused, UseDoesNothing).
struct TakeDoes final {
    bool heals = false;  // it gives HP back, and the body lacks some
    bool cures = false;  // the body has an effect it cures
    bool gives = false;  // it gives an effect
    [[nodiscard]] bool Any() const { return heals || cures || gives; }
    friend bool operator==(const TakeDoes&, const TakeDoes&) = default;
};
[[nodiscard]] TakeDoes WhatTakeDoes(const sim::ItemTake& take, std::uint32_t hp, std::uint32_t maximumHp, const BodyEffects& effects);

// What a player asks to use, and what it does and has at that tick.
struct UseAsked final {
    const GameRules& rules;
    bool playing = false;  // the game has begun (IsPlaying)
    const PlayerCombat& combat;
    std::uint32_t maximumHp = 0;
    const BodyEffects& effects;
    const ActiveItem& hand;
    const ItemUse& use;
    // The item among what it carries (nullptr: it is not there), and how many its stack holds.
    const Item* item = nullptr;
    std::uint32_t count = 0;
    std::uint64_t now = 0;
};

// None: it begins to use it. Else why not, in this order: what JudgeAction says; the item is not carried (OutOfReach);
// none of it is left (Gone); it is not one that is used (UseDoesNothing); the hands are not free (HandsBusy: another use,
// or a weapon put away or taken out); it would do nothing now (UseDoesNothing: HP is full or it gives none back, it gives
// no effect and the body has none it cures).
[[nodiscard]] std::optional<ItemRefusal> JudgeUse(const UseAsked& asked);

// The UseItems System, and the ItemUse it writes.
void RegisterUseItems(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
