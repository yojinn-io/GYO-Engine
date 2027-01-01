#pragma once

// The arena, weapon, item, effect and brain files as the level editor is told of them (tools-data declaration 4.2), each where its
// fields are (Arena.cpp, WeaponRules.cpp, ItemDefinition.cpp, EffectDefinition.cpp, Brain.cpp).

#include "data/FieldTable.hpp"

namespace object_fps_pvp::sim {

[[nodiscard]] data::RecordNote ArenaRecord();
[[nodiscard]] data::RecordNote WeaponRecord();
[[nodiscard]] data::RecordNote ItemRecord();
[[nodiscard]] data::RecordNote EffectRecord();
[[nodiscard]] data::RecordNote BrainRecord();

// Where the arenas, the weapons, the items, the effects and the brains are listed: what a field that names one says.
[[nodiscard]] data::ContentList ArenaFiles();
[[nodiscard]] data::ContentList WeaponFiles();
[[nodiscard]] data::ContentList ItemFiles();
[[nodiscard]] data::ContentList EffectFiles();
[[nodiscard]] data::ContentList BrainFiles();

} // namespace object_fps_pvp::sim
