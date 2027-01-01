#pragma once

// The lists of the content that a field of a scene object or of a file may name something of, by its id
// (tools-level-objects declaration 3.3).

#include "data/ContentList.hpp"
#include "world/AssetKinds.hpp"

#include <string>

namespace object_fps_pvp::world {

using data::CatalogAssets;
using data::ContentList;
using data::ListedFiles;

[[nodiscard]] inline ContentList MerchantList() {
    return {"merchants", {"商人", "Merchants"}, ListedFiles{"merchants/merchants.json", "merchants"}};
}
[[nodiscard]] inline ContentList QuestList() { return {"quests", {"依頼", "Quests"}, ListedFiles{"quests/quests.json", "quests"}}; }
[[nodiscard]] inline ContentList LootTableList() { return {"loot_tables", {"ドロップ表", "Loot tables"}, ListedFiles{"loot/loot.json", "tables"}}; }
[[nodiscard]] inline ContentList MonsterSpawnList() { return {"monster_spawns", {"モンスター", "Monsters"}, ListedFiles{"spawns/spawns.json", "spawns"}}; }
[[nodiscard]] inline ContentList ExpeditionList() {
    return {"expeditions", {"遠征", "Expeditions"}, ListedFiles{"expeditions/expeditions.json", "expeditions"}};
}
[[nodiscard]] inline ContentList StageList() { return {"stages", {"ステージのルール", "Stage rules"}, ListedFiles{"stages/stages.json", "stages"}}; }
// Not the shows (shows/), which are timelines too: what they show is the sky and the screen, not things of a map.
[[nodiscard]] inline ContentList TimelineList() {
    return {"timelines", {"カットシーン", "Cutscenes"}, CatalogAssets{.type = "timeline", .folder = "timelines"}};
}
[[nodiscard]] inline ContentList PropModelList() {
    return {"prop_models", {"小道具のモデル", "Prop models"}, CatalogAssets{"model", {std::string(kPropModel)}}};
}

} // namespace object_fps_pvp::world
