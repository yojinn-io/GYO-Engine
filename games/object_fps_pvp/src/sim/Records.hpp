#pragma once

// The weapon, item and effect files as the level editor is told of them (tools-data declaration 4.2), each where its
// fields are (WeaponRules.cpp, ItemDefinition.cpp, EffectDefinition.cpp).

#include "data/FieldTable.hpp"

namespace object_fps_pvp::sim {

[[nodiscard]] data::RecordNote WeaponRecord();
[[nodiscard]] data::RecordNote ItemRecord();
[[nodiscard]] data::RecordNote EffectRecord();

// Where the weapons, the items and the effects are listed: what a field that names one says.
[[nodiscard]] data::ContentList WeaponFiles();
[[nodiscard]] data::ContentList ItemFiles();
[[nodiscard]] data::ContentList EffectFiles();

} // namespace object_fps_pvp::sim
