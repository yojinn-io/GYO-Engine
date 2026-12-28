#pragma once

// Using an item (pvp-effects-round1 declaration 4.5): a player takes one of a stack it carries (sim::ItemTake) over the
// item's seconds, its hands on it alone: the weapon in hand is put away and kept down, nothing is fired or reloaded, it
// walks slower. One of the stack is used up as it ends, and only then; a use that ends before uses up nothing.
//
//   begins      MoveItems, where a request asks for it (ItemOpKind::Use): JudgeUse says whether it may
//   ends whole  UseItems, at the tick it is over
//   ends early  SwitchWeapons, as another weapon is taken out; UseItems, once the item is carried no more or its player dead

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemOps.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"

#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>

namespace object_fps_pvp::world {

// How an item of a definition is taken (nullptr: it is not used, or this end does not know it).
[[nodiscard]] const sim::ItemTake* TakeOf(const GameRules& rules, std::uint32_t definition);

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

// None: it begins to use it. Else why not, in this order: what JudgeAction says; the item is not carried (OutOfReach) or
// none of it is left (Gone); it is of no use (UseDoesNothing: it is not used, or HP is full, it gives no effect and the
// body has none it cures); its hands are not free (HandsBusy: another use, or a weapon put away or taken out). Of the last
// two the hands are told first, for an item that is used.
[[nodiscard]] std::optional<ItemRefusal> JudgeUse(const UseAsked& asked);

// The UseItems System, and the ItemUse it writes.
void RegisterUseItems(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
