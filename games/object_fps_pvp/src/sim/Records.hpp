#pragma once

// The weapon, character, item and effect files as the level editor is told of them (tools-data declaration 4.2), each where
// its fields are (WeaponRules.cpp, CharacterFile.cpp, ItemDefinition.cpp, EffectDefinition.cpp).

#include "data/FieldTable.hpp"

namespace object_fps_pvp::sim {

[[nodiscard]] data::RecordNote WeaponRecord();
[[nodiscard]] data::RecordNote CharacterRecord();
[[nodiscard]] data::RecordNote ItemRecord();
[[nodiscard]] data::RecordNote EffectRecord();

// Where the weapons, the characters, the items and the effects are listed: what a field that names one says.
[[nodiscard]] data::ContentList WeaponFiles();
[[nodiscard]] data::ContentList CharacterFiles();
[[nodiscard]] data::ContentList ItemFiles();
[[nodiscard]] data::ContentList EffectFiles();
// Every sound of the content.
[[nodiscard]] inline data::ContentList SoundList() { return {"sounds", {"音", "Sounds"}, data::CatalogAssets{"sound"}}; }

} // namespace object_fps_pvp::sim
