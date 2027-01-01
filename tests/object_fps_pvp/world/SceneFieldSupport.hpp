#pragma once

// Scene files written by a test, and the tables their objects name something of: the test's own, so the shipped content
// may change without what the test keeps.

#include "object_fps_pvp/world/Props.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace object_fps_pvp::test {

// A gun with a magazine of 12, nails that stack to 60, tables that give at most one item, two spawns, and a box for whichever
// prop is named.
struct OwnTables final {
    std::vector<object_fps_pvp::sim::WeaponDefinition> weapons;
    std::vector<object_fps_pvp::sim::ItemDefinition> items;
    std::vector<object_fps_pvp::world::LootTable> loot;
    std::vector<object_fps_pvp::world::MonsterSpawn> monsterSpawns{{.id = "first", .character = 1}, {.id = "second", .character = 3}};
    // Plain kinds, as many as the spawns name.
    std::vector<object_fps_pvp::character::CharacterDefinition> characters{4};
    std::vector<object_fps_pvp::sim::Brain> brains;

    OwnTables() {
        weapons.resize(1);
        weapons[0].rules.magazine = object_fps_pvp::sim::MagazineRules{.capacity = 12, .reloadSeconds = 1.0, .caliber = "nail"};
        items.resize(2);
        items[0].id = "nails";
        items[0].stack = 60;
        items[1].id = "gun";
        items[1].weapon = 0;
        loot.resize(2);
        loot[0].id = "other";
        loot[0].maxItems = 1;
        loot[1].id = "supply";
        loot[1].maxItems = 1;
    }
    [[nodiscard]] object_fps_pvp::world::SceneTables Named() const { return {.items = {weapons, items}, .loot = loot, .monsterSpawns = monsterSpawns, .characters = characters, .brains = brains, .propModel = [](const std::string&, const std::string&) {
        return std::make_shared<const object_fps_pvp::world::PropModel>(object_fps_pvp::world::PropModel{{{{-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F}}}});
    }}; }
};

inline std::string SceneOf(const std::string& objects) { return R"({"version": 1, "id": "kept", "objects": [)" + objects + "]}"; }
inline std::string ObjectOf(const std::uint32_t id, const std::string& set, const std::string& data) {
    return R"({"id": )" + std::to_string(id) + R"(, "set": ")" + set + R"(", "data": )" + data + "}";
}

} // namespace object_fps_pvp::test
