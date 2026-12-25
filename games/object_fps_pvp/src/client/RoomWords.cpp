#include "client/RoomWords.hpp"

#include "client/ScreenBuilds.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;

bool HasExtraction(const world::GameContent& game, const std::size_t arena) {
    // (an arena without a scene file has no scene here)
    return arena < game.scenes.size() && std::ranges::any_of(game.scenes[arena].objects, [](const world::SceneObject& object) {
        return object.kind == world::kExtractsKind;
    });
}

RoomChoices RoomChoicesOf(const world::GameContent& game) {
    RoomChoices choices;
    for (const world::TeamRulesContent& installed : game.rules.teamRules) choices.teamRules.push_back(TeamRulesChoice{installed.id, installed.name});
    for (const world::ExpeditionContent& expedition : game.expeditions) {
        const world::ExpeditionContent::Leg& first = expedition.legs.front();
        ExpeditionChoice choice{expedition.id, expedition.name, game.arenas[first.arena].id, game.rules.stages[first.stage].id,
                                SoloTakesCarried(game, first.stage)};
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

std::string MinutesText(const std::uint32_t seconds) {
    const std::uint32_t rest = seconds % 60;
    return std::to_string(seconds / 60) + (rest != 0 ? "." + std::to_string(rest / 6) : std::string());
}

std::string MapAimText(const ExpeditionChoice& map) {
    const std::string minutes = map.timeLimitSeconds ? MinutesText(*map.timeLimitSeconds) + " 分" : std::string();
    if (map.hasExtraction) return minutes.empty() ? "物資を集めて撤離する" : "物資を集めて、" + minutes + "以内に撤離する";
    return minutes.empty() ? "制限時間なし" : "制限時間 " + minutes;
}

GearText GearOf(const Base::Result<PlayerSave, SaveFailure>& save, const world::GameContent& game) {
    if (!save) return {"—", "—"};
    GearText gear;
    for (const sim::EquipmentSlot& slot : game.characters.Player().equipmentSlots) {
        const auto held = std::ranges::find(save->carried, slot.name, &world::CarriedItem::slot);
        if (held == save->carried.end()) continue;
        if (slot.wield) gear.weapon += (gear.weapon.empty() ? "" : "・") + present::ItemName(game.items, held->item);
        const auto kind = std::ranges::find(game.items, held->item, &sim::ItemDefinition::id);
        if (slot.wear && kind != game.items.end()) {
            gear.pack = std::to_string(held->contents.size()) + " / " + std::to_string(kind->container.size());
        }
    }
    if (gear.weapon.empty()) gear.weapon = "なし";
    if (gear.pack.empty()) gear.pack = "なし";
    return gear;
}

void ShowMap(const ExpeditionChoice& map, const GearText& gear, GYO::Engine::Ui::UiBindings& bindings) {
    const std::string notTaken = "持ち込めません";
    bindings.Set("map", map.name);
    bindings.Set("aim", MapAimText(map));
    bindings.Set("weapon", map.bringsCarried ? gear.weapon : notTaken);
    bindings.Set("pack", map.bringsCarried ? gear.pack : notTaken);
}

void ShowGameAhead(const ExpeditionChoice& map, const bool solo, GYO::Engine::Ui::UiBindings& bindings) {
    bindings.Set("map", map.name);
    bindings.Set("mode", std::string(solo ? "シングルプレイ" : "マルチプレイ") +
                             (map.timeLimitSeconds ? "・制限時間 " + MinutesText(*map.timeLimitSeconds) + " 分" : std::string()));
    bindings.Set("has_extraction", map.hasExtraction);
}

} // namespace object_fps_pvp::client
