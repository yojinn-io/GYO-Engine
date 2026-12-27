#include "object_fps_pvp/world/PlayerActions.hpp"

#include "object_fps_pvp/world/Components.hpp"

#include <span>

namespace object_fps_pvp::world {

namespace {

std::optional<ItemRefusal> RefuseIf(const bool refused, const ItemRefusal why) { return refused ? std::optional(why) : std::nullopt; }

// What holds in every game. Not a stage's to choose: without the last, the World and the save would disagree about what
// is worn (sim::CarriedEntry::Worn: a copy of the save's, and only a change of the save changes it).
constexpr ActionRule kAlways[] = {
    {"playing", kEveryAction, [](const ActionAsked& asked) { return RefuseIf(!asked.playing, ItemRefusal::NotPlaying); }},
    {"alive", kEveryAction, [](const ActionAsked& asked) { return RefuseIf(!asked.alive, ItemRefusal::NotAlive); }},
    {"worn_from_save", ActionSet({PlayerAction::Move, PlayerAction::Reload}),
     [](const ActionAsked& asked) { return RefuseIf(asked.rules.tables.entry.Wears(), ItemRefusal::WornFromSave); }},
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
        {"worn_items_stay", ActionSet({PlayerAction::Drop, PlayerAction::PickUp, PlayerAction::Search}),
         [](const ActionAsked& asked) { return RefuseIf(asked.rules.tables.entry.Wears(), ItemRefusal::WornFromSave); }},
        // The fists, and any weapon without a magazine, spend nothing of the save's.
        {"worn_guns_silent", ActionSet({PlayerAction::Fire}),
         [](const ActionAsked& asked) {
             return RefuseIf(asked.rules.tables.entry.Wears() && asked.weapon != nullptr && asked.weapon->magazine.has_value(), ItemRefusal::WornFromSave);
         }},
    };
}

std::optional<ItemRefusal> JudgeAction(const ActionAsked& asked) {
    if (const std::optional<ItemRefusal> refused = FirstRefusal(kAlways, asked)) return refused;
    return FirstRefusal(asked.rules.actionRules, asked);
}

} // namespace object_fps_pvp::world
