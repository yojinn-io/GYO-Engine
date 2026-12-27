#pragma once

// The lists of the content that a scene object's field may name something of, by its id (tools-level-objects declaration
// 3.3): where the level editor reads them. A field that names something says which list (FieldTable::Reference), so the
// description has the lists its fields use and no other.

#include "object_fps_pvp/world/Words.hpp"

#include <string>
#include <variant>

namespace object_fps_pvp::world {

// A file of the content (index) whose member is a list of files next to it, each one's id a thing of the list.
struct ListedFiles final {
    std::string index;
    std::string member;
};
// Every asset of the type in the content's catalog.
struct CatalogAssets final {
    std::string type;
};

struct ContentList final {
    // Its name in the description.
    std::string name;
    Words label;
    std::variant<ListedFiles, CatalogAssets> source;
};

[[nodiscard]] inline ContentList MerchantList() {
    return {"merchants", {"商人", "Merchants"}, ListedFiles{"merchants/merchants.json", "merchants"}};
}
[[nodiscard]] inline ContentList LootTableList() { return {"loot_tables", {"ドロップ表", "Loot tables"}, ListedFiles{"loot/loot.json", "tables"}}; }
[[nodiscard]] inline ContentList MonsterSpawnList() { return {"monster_spawns", {"モンスター", "Monsters"}, ListedFiles{"spawns/spawns.json", "spawns"}}; }
[[nodiscard]] inline ContentList TimelineList() { return {"timelines", {"カットシーン", "Cutscenes"}, CatalogAssets{"timeline"}}; }

} // namespace object_fps_pvp::world
