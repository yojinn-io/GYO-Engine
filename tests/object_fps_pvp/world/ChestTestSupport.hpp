#pragma once

// A loot chest as the tests use it (LootChestTests, and the Client's): the shipped content with the first arena furnished
// by a scene of the tests' own, one chest standing where a player before it reaches it. Its table is the tests' own, so
// what lies in it is known; the shipped tables may be named too.

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace object_fps_pvp::test {

// The test scene's chest.
inline constexpr K::EntityId kChest = PW::SceneEntity(501);

// The tests' own table: always a nailer with 7 rounds, 25 nails, 35 nails and a pack, in this order.
inline constexpr const char* kKnownTable = R"({"version": 1, "id": "known_crate", "pools": [
    {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nailer_v2", "rounds": [7, 7]}]},
    {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nail_ammo", "count": [25, 25]}]},
    {"rolls": [1, 1], "entries": [{"weight": 1, "item": "nail_ammo", "count": [35, 35]}]},
    {"rolls": [1, 1], "entries": [{"weight": 1, "item": "pack_basic"}]}]})";

// One chest of a scene file: 1 m wide, 0.6 m high and deep, at the place, facing yaw 0; name: its name (empty: not
// written).
inline std::string ChestObject(const std::uint32_t id, const Math::Vec3 at, const std::string& table, const std::uint32_t slots,
                               const std::string& name = {}) {
    return R"({"id": )" + std::to_string(id) + R"(, "set": "chests", "data": {"at": [)" + std::to_string(at.x) + ", " + std::to_string(at.y) + ", " +
           std::to_string(at.z) + R"(], "yaw": 0.0, "size": [1.0, 0.6, 0.6], "color": [0.4, 0.3, 0.2], "slots": )" + std::to_string(slots) +
           R"(, "table": ")" + table + R"(")" + (name.empty() ? std::string() : R"(, "name": ")" + name + R"(")") + "}}";
}

// The shipped content with the tests' table after the shipped ones and the first arena's scene the objects.
inline std::shared_ptr<const PW::GameContent> ChestContent(const std::string& objects) {
    auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
    const PW::ItemTables items{copy->weapons, copy->items};
    std::string error;
    auto known = PW::ParseLootTable(kKnownTable, items, copy->loot, error);
    REQUIRE_MESSAGE(known.has_value(), error);
    copy->loot.push_back(std::move(*known));
    auto scene = PW::ParseScene(R"({"version": 1, "id": "room", "objects": [)" + objects + "]}", copy->kinds,
                                PW::SceneTables{.items = items, .loot = copy->loot, .monsterSpawns = copy->monsterSpawns, .characters = copy->characters.kinds, .brains = copy->brains}, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    copy->scenes[0] = std::move(*scene);
    return copy;
}

// ... one chest (kChest) of the tests' table at the place, of the name.
inline std::shared_ptr<const PW::GameContent> KnownChest(const Math::Vec3 at, const std::string& name = {}) {
    return ChestContent(ChestObject(501, at, "known_crate", 12, name));
}

} // namespace object_fps_pvp::test
