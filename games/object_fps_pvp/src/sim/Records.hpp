#pragma once

// The weapon and item files as the level editor is told of them (tools-data declaration 4.2), each where its fields are
// (WeaponRules.cpp, ItemDefinition.cpp).

#include "data/FieldTable.hpp"

namespace object_fps_pvp::sim {

[[nodiscard]] data::RecordNote WeaponRecord();
[[nodiscard]] data::RecordNote ItemRecord();

// Where the weapons and the items are listed: what a field that names one says.
[[nodiscard]] data::ContentList WeaponFiles();
[[nodiscard]] data::ContentList ItemFiles();

} // namespace object_fps_pvp::sim
