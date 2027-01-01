#pragma once

// A place's ambience, as the files that have one write it: a map's (maps/*.json) and the title screen's (audio/sfx.json).

#include "data/ContentList.hpp"
#include "data/FieldTable.hpp"
#include "object_fps_pvp/data/Ambience.hpp"

namespace object_fps_pvp::data {

// As kinds of the raw material are named (world/AssetKinds.cpp).
inline constexpr const char* kAmbienceKind = "ambience";

[[nodiscard]] FieldTable<Ambience, NoTables> AmbienceTable();

} // namespace object_fps_pvp::data
