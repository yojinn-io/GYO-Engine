#include "client/RoomChoices.hpp"

#include "object_fps_pvp/world/Fixtures.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace object_fps_pvp::client {

namespace {

// Whether an arena (an index into the installed ones) has a place to evacuate from.
bool HasExtraction(const world::GameContent& game, const std::size_t arena) {
    // (an arena without a scene file has no scene here)
    return arena < game.scenes.size() && std::ranges::any_of(game.scenes[arena].objects, [](const world::SceneObject& object) {
        return object.kind == world::kExtractsKind;
    });
}

} // namespace

RoomChoices RoomChoicesOf(const world::GameContent& game) {
    RoomChoices choices;
    for (const world::TeamRulesContent& installed : game.rules.teamRules) choices.teamRules.push_back(TeamRulesChoice{installed.id, installed.name});
    for (const world::ExpeditionContent& expedition : game.expeditions) {
        const world::ExpeditionContent::Leg& first = expedition.legs.front();
        ExpeditionChoice choice{expedition.id, expedition.name, game.arenas[first.arena].id, game.rules.stages[first.stage].id,
                                SoloEntryRules(game, first.stage)};
        // An id is not for the player.
        if (choice.name == choice.id) choice.name.clear();
        for (const world::ExpeditionContent::Leg& leg : expedition.legs) {
            // The time limit and the entry are the stage's, whichever team rule plays it.
            const world::RuleTables tables = game.RulesOf(world::WorldEnd::Local, game.rules.solo, leg.stage).tables;
            const std::optional<double> seconds = tables.timeLimit.seconds;
            if (seconds && !choice.timeLimitSeconds) choice.timeLimitSeconds = static_cast<std::uint32_t>(*seconds);
            choice.hasExtraction = choice.hasExtraction || HasExtraction(game, leg.arena);
            choice.bringsCarried = choice.bringsCarried || tables.entry.Takes() || tables.entry.Wears();
        }
        choices.expeditions.push_back(std::move(choice));
    }
    choices.soloTeamRules = game.rules.solo;
    return choices;
}

sim::EntryRules SoloEntryRules(const world::GameContent& game, const std::size_t stage) {
    return game.RulesOf(world::WorldEnd::Local, game.rules.solo, stage).tables.entry;
}

std::string PickedMapText(const present::UiLines& lines, const std::vector<ExpeditionChoice>& maps, const std::size_t at) {
    if (!maps[at].name.empty()) return maps[at].name;
    return present::Tell(lines, present::UiLine::MapUnnamed, {{"at", std::to_string(at + 1)}, {"count", std::to_string(maps.size())}});
}

std::string ArenaName(const std::vector<ExpeditionChoice>& maps, const std::string_view played, const std::string_view arena) {
    std::string name;
    for (const ExpeditionChoice& map : maps) {
        if (map.arena != arena || map.name.empty()) continue;
        if (map.id == played) return map.name;
        if (name.empty()) name = map.name;
    }
    return name;
}

} // namespace object_fps_pvp::client
