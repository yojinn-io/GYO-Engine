#include "client/RoomWords.hpp"

#include "object_fps_pvp/present/UiLines.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;

using present::Tell;
using present::UiLine;

std::string MinutesText(const std::uint32_t seconds) {
    const std::uint32_t tenths = seconds % 60 / 6;
    return std::to_string(seconds / 60) + (tenths != 0 ? "." + std::to_string(tenths) : std::string());
}

std::string MapAimText(const present::UiLines& lines, const ExpeditionChoice& map) {
    if (!map.timeLimitSeconds) return Tell(lines, map.hasExtraction ? UiLine::MapAimExtract : UiLine::MapAimUntimed);
    return Tell(lines, map.hasExtraction ? UiLine::MapAimExtractIn : UiLine::MapAimTimed, {{"minutes", MinutesText(*map.timeLimitSeconds)}});
}

GearText GearOf(const present::UiLines& lines, const Base::Result<PlayerSave, SaveFailure>& save, const world::GameContent& game) {
    if (!save) return {Tell(lines, UiLine::ValueUnknown), Tell(lines, UiLine::ValueUnknown)};
    GearText gear;
    for (const sim::EquipmentSlot& slot : game.characters.Player().equipmentSlots) {
        const auto held = std::ranges::find(save->body.items, slot.name, &world::CarriedItem::slot);
        if (held == save->body.items.end()) continue;
        if (slot.wield) {
            std::string item = present::ItemName(game.items, held->item);
            gear.weapon = gear.weapon.empty() ? std::move(item) : Tell(lines, UiLine::GearAnd, {{"before", gear.weapon}, {"item", std::move(item)}});
        }
        const auto kind = std::ranges::find(game.items, held->item, &sim::ItemDefinition::id);
        if (slot.wear && kind != game.items.end()) {
            gear.pack = Tell(lines, UiLine::GearPack,
                             {{"held", std::to_string(held->contents.size())}, {"room", std::to_string(kind->container.size())}});
        }
    }
    if (gear.weapon.empty()) gear.weapon = Tell(lines, UiLine::GearNone);
    if (gear.pack.empty()) gear.pack = Tell(lines, UiLine::GearNone);
    return gear;
}

std::string RecordText(const present::UiLines& lines, const Base::Result<PlayerSave, SaveFailure>& save) {
    if (!save) return SaveText(lines, save.error());
    if (save->record.games == 0) return Tell(lines, UiLine::RecordNone);
    return Tell(lines, UiLine::RecordGames, {{"games", std::to_string(save->record.games)}, {"deaths", std::to_string(save->record.deaths)}});
}

void ShowMap(const present::UiLines& lines, const ExpeditionChoice& map, const GearText& gear, GYO::Engine::Ui::UiBindings& bindings) {
    const std::string notTaken = Tell(lines, UiLine::GearNotTaken);
    bindings.Set("map", map.name);
    bindings.Set("has_map", !map.name.empty());
    bindings.Set("no_map", map.name.empty());
    if (map.arena.empty()) {
        // This Client does not have the map (ChoiceOf): what it is played for, and with, is not known.
        for (const char* unknown : {"aim", "weapon", "pack"}) bindings.Set(unknown, Tell(lines, UiLine::ValueUnknown));
        return;
    }
    bindings.Set("aim", MapAimText(lines, map));
    bindings.Set("weapon", map.bringsCarried ? gear.weapon : notTaken);
    bindings.Set("pack", map.bringsCarried ? gear.pack : notTaken);
}

void ShowGameAhead(const present::UiLines& lines, const ExpeditionChoice& map, const bool solo, GYO::Engine::Ui::UiBindings& bindings) {
    bindings.Set("has_map", !map.name.empty());
    bindings.Set("no_map", map.name.empty() && !map.id.empty());
    bindings.Set("map", map.name);
    std::string mode = Tell(lines, solo ? UiLine::MapModeSolo : UiLine::MapModeMulti);
    if (map.timeLimitSeconds) mode = Tell(lines, UiLine::MapModeTimed, {{"mode", mode}, {"minutes", MinutesText(*map.timeLimitSeconds)}});
    bindings.Set("mode", std::move(mode));
    bindings.Set("has_extraction", map.hasExtraction);
}

} // namespace object_fps_pvp::client
