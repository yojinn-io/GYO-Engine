#include "client/RoomWords.hpp"

#include "object_fps_pvp/present/UiLines.hpp"

#include <algorithm>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;

std::string MinutesText(const std::uint32_t seconds) {
    const std::uint32_t tenths = seconds % 60 / 6;
    return std::to_string(seconds / 60) + (tenths != 0 ? "." + std::to_string(tenths) : std::string());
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
        const auto held = std::ranges::find(save->body.items, slot.name, &world::CarriedItem::slot);
        if (held == save->body.items.end()) continue;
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

std::string RecordText(const Base::Result<PlayerSave, SaveFailure>& save) {
    if (!save) return SaveText(save.error());
    if (save->record.games == 0) return "戦績：まだありません";
    return "戦績：出撃 " + std::to_string(save->record.games) + " 回・死亡 " + std::to_string(save->record.deaths) + " 回";
}

void ShowMap(const ExpeditionChoice& map, const GearText& gear, GYO::Engine::Ui::UiBindings& bindings) {
    const std::string notTaken = "持ち込めません";
    bindings.Set("map", map.name);
    bindings.Set("has_map", !map.name.empty());
    bindings.Set("no_map", map.name.empty());
    if (map.arena.empty()) {
        // This Client does not have the map (ChoiceOf): what it is played for, and with, is not known.
        for (const char* unknown : {"aim", "weapon", "pack"}) bindings.Set(unknown, std::string("—"));
        return;
    }
    bindings.Set("aim", MapAimText(map));
    bindings.Set("weapon", map.bringsCarried ? gear.weapon : notTaken);
    bindings.Set("pack", map.bringsCarried ? gear.pack : notTaken);
}

void ShowGameAhead(const ExpeditionChoice& map, const bool solo, GYO::Engine::Ui::UiBindings& bindings) {
    bindings.Set("has_map", !map.name.empty());
    bindings.Set("no_map", map.name.empty() && !map.id.empty());
    bindings.Set("map", map.name);
    bindings.Set("mode", std::string(solo ? "シングルプレイ" : "マルチプレイ") +
                             (map.timeLimitSeconds ? "・制限時間 " + MinutesText(*map.timeLimitSeconds) + " 分" : std::string()));
    bindings.Set("has_extraction", map.hasExtraction);
}

} // namespace object_fps_pvp::client
