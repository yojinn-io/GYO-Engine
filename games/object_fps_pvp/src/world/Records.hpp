#pragma once

// The loot tables, the merchants, the quests and the monsters' spawns as the level editor is told of them (tools-data
// declaration 4.2), each where its fields are (Loot.cpp, Merchants.cpp, Quests.cpp, MonsterSpawns.cpp); and every kind of
// file it is told of.

#include "character/Records.hpp"
#include "data/FieldTable.hpp"
#include "present/Records.hpp"
#include "sim/Records.hpp"

#include <array>

namespace object_fps_pvp::world {

[[nodiscard]] data::RecordNote LootTableRecord();
[[nodiscard]] data::RecordNote MerchantRecord();
[[nodiscard]] data::RecordNote QuestRecord();
[[nodiscard]] data::RecordNote MonsterSpawnRecord();

// In the order they are read: of two files with one line id, the later one here is wrong (the editor's data contract 4).
// The kinds of one file have no lines, and are read on their own (ReadClientSettings).
[[nodiscard]] inline std::array<data::RecordNote, 12> ContentRecords() {
    return {sim::ArenaRecord(), sim::WeaponRecord(), character::MonsterModelRecord(), sim::EffectRecord(),  sim::ItemRecord(),      LootTableRecord(),
            MerchantRecord(),   QuestRecord(),       sim::BrainRecord(),              MonsterSpawnRecord(), present::SoundRecord(), present::ControlsRecord()};
}

} // namespace object_fps_pvp::world
