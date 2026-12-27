#pragma once

// The loot tables and the merchants as the level editor is told of them (tools-data declaration 4.2), each where its
// fields are (Loot.cpp, Merchants.cpp).

#include "data/FieldTable.hpp"

namespace object_fps_pvp::world {

[[nodiscard]] data::RecordNote LootTableRecord();
[[nodiscard]] data::RecordNote MerchantRecord();

} // namespace object_fps_pvp::world
