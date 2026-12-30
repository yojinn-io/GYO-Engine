#include "object_fps_pvp/world/PlayerActions.hpp"

#include "object_fps_pvp/world/Components.hpp"

#include "engine/base/Assert.hpp"

#include <span>

namespace object_fps_pvp::world {

namespace {

std::optional<ItemRefusal> RefuseIf(const bool refused, const ItemRefusal why) { return refused ? std::optional(why) : std::nullopt; }

// The items are a copy of the save's (sim::CarriedEntry::Worn).
std::optional<ItemRefusal> RefuseWorn(const ActionAsked& asked) { return RefuseIf(asked.rules.tables.entry.Wears(), ItemRefusal::WornFromSave); }

// What holds in every game. Not a stage's to choose: without the last, the World and the save would disagree about where a
// worn item is, what is in its magazine and how many a stack holds.
constexpr ActionRule kAlways[] = {
    {kEveryAction, [](const ActionAsked& asked) { return RefuseIf(!asked.playing, ItemRefusal::NotPlaying); }},
    {kEveryAction, [](const ActionAsked& asked) { return RefuseIf(!asked.alive, ItemRefusal::NotAlive); }},
    {ActionSet({PlayerAction::Move, PlayerAction::Reload, PlayerAction::Use}), RefuseWorn},
};

std::optional<ItemRefusal> FirstRefusal(const std::span<const ActionRule> rules, const ActionAsked& asked) {
    for (const ActionRule& rule : rules) {
        if ((rule.actions & ActionSet({asked.action})) == 0) continue;
        if (const std::optional<ItemRefusal> refused = rule.refuses(asked)) return refused;
    }
    return std::nullopt;
}

} // namespace

std::vector<ActionRule> StageActionRules() {
    return {
        {ActionSet({PlayerAction::Drop, PlayerAction::PickUp, PlayerAction::Search}),
         [](const ActionAsked& asked) { return RefuseIf(!asked.rules.tables.playerActions.dropAndTakeItems, ItemRefusal::NotAllowedHere); }},
        {ActionSet({PlayerAction::Fire}),
         [](const ActionAsked& asked) { return RefuseIf(asked.weapon->magazine && !asked.rules.tables.playerActions.fireGuns, ItemRefusal::NotAllowedHere); }},
        {ActionSet({PlayerAction::Use}), [](const ActionAsked& asked) { return RefuseIf(!asked.rules.tables.playerActions.useItems, ItemRefusal::NotAllowedHere); }},
    };
}

std::optional<ItemRefusal> JudgeAction(const ActionAsked& asked) {
    GYO_ASSERT((asked.weapon != nullptr || (asked.action != PlayerAction::Fire && asked.action != PlayerAction::Reload)) && "whoever asks to fire or reload tells the weapon");
    if (const std::optional<ItemRefusal> refused = FirstRefusal(kAlways, asked)) return refused;
    return FirstRefusal(asked.rules.actionRules, asked);
}

} // namespace object_fps_pvp::world
