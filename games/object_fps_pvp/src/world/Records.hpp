#pragma once

// The loot tables, the merchants and the quests as the level editor is told of them (tools-data declaration 4.2), each where its
// fields are (Loot.cpp, Merchants.cpp, Quests.cpp); and every kind of file it is told of.

#include "data/FieldTable.hpp"
#include "sim/Records.hpp"

#include <array>

namespace object_fps_pvp::world {

[[nodiscard]] data::RecordNote LootTableRecord();
[[nodiscard]] data::RecordNote MerchantRecord();
[[nodiscard]] data::RecordNote QuestRecord();

// In the order they are read: of two files with one line id, the later one here is wrong (the editor's data contract 4).
[[nodiscard]] inline std::array<data::RecordNote, 6> ContentRecords() {
    return {sim::WeaponRecord(), sim::EffectRecord(), sim::ItemRecord(), LootTableRecord(), MerchantRecord(), QuestRecord()};
}

} // namespace object_fps_pvp::world
