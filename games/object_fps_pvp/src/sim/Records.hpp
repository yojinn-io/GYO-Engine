#pragma once

// The weapon and item files as the level editor is told of them (tools-data declaration 4.2), each where its fields are
// (WeaponRules.cpp, ItemDefinition.cpp).

#include "data/FieldTable.hpp"

namespace object_fps_pvp::sim {

[[nodiscard]] data::RecordNote WeaponRecord();
[[nodiscard]] data::RecordNote ItemRecord();

// The weapon table's file, which an item's weapon is named in.
[[nodiscard]] data::ContentList WeaponFiles();

} // namespace object_fps_pvp::sim
