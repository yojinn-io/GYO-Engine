#pragma once

// The loot tables and the merchants as the level editor is told of them (tools-data declaration 4.2), each where its
// fields are (Loot.cpp, Merchants.cpp); and every kind of file it is told of.

#include "data/FieldTable.hpp"
#include "sim/Records.hpp"

#include <array>

namespace object_fps_pvp::world {

[[nodiscard]] data::RecordNote LootTableRecord();
[[nodiscard]] data::RecordNote MerchantRecord();

[[nodiscard]] inline std::array<data::RecordNote, 4> ContentRecords() { return {sim::WeaponRecord(), sim::ItemRecord(), LootTableRecord(), MerchantRecord()}; }

} // namespace object_fps_pvp::world
