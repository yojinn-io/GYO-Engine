#pragma once

// The sounds' and the controls' settings as the level editor is told of them (tools-data-characters declaration 3.1): each a
// kind of one file, where its fields are (SoundSettings.cpp, Controls.cpp).

#include "data/FieldTable.hpp"

namespace object_fps_pvp::present {

[[nodiscard]] data::RecordNote SoundRecord();
[[nodiscard]] data::RecordNote ControlsRecord();

// The member of the sounds' file that has how loud each group is, by the group's name: what a field that says how a sound
// is played (FieldNote::Listen) is read with.
inline constexpr const char* kSoundGroupsField = "groups";
// The sounds a field names one of: those that are heard once, not the ambience or the music.
[[nodiscard]] inline data::ContentList SoundList() { return {"sounds", {"音", "Sounds"}, data::CatalogAssets{"sound", {"sound"}}}; }

} // namespace object_fps_pvp::present
