#pragma once

// The loot tables, the merchants, the quests and the monsters' spawns as the level editor is told of them (tools-data
// declaration 4.2), each where its fields are (Loot.cpp, Merchants.cpp, Quests.cpp, MonsterSpawns.cpp); and every kind of
// file it is told of.

#include "character/Records.hpp"
#include "data/FieldTable.hpp"
#include "sim/Records.hpp"

#include <array>

namespace object_fps_pvp::world {

[[nodiscard]] data::RecordNote LootTableRecord();
[[nodiscard]] data::RecordNote MerchantRecord();
[[nodiscard]] data::RecordNote QuestRecord();
[[nodiscard]] data::RecordNote MonsterSpawnRecord();

// Those with lines in the order they are read: of two files with one line id, the later one here is wrong (the editor's data contract 4).
[[nodiscard]] inline std::array<data::RecordNote, 8> ContentRecords() {
    return {sim::WeaponRecord(), character::MonsterModelRecord(), sim::EffectRecord(), sim::ItemRecord(),
            LootTableRecord(),   MerchantRecord(),                QuestRecord(),       MonsterSpawnRecord()};
}

} // namespace object_fps_pvp::world
