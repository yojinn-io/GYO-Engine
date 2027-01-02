#pragma once

// The monsters' models as the level editor is told of them (tools-data declaration 4.2), from the table that reads them.

#include "data/ContentList.hpp"
#include "data/FieldTable.hpp"

namespace object_fps_pvp::character {

[[nodiscard]] data::ContentList MonsterModelList();
[[nodiscard]] data::RecordNote MonsterModelRecord();

} // namespace object_fps_pvp::character
