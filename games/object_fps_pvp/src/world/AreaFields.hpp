#pragma once

#include "object_fps_pvp/world/Areas.hpp"
#include "world/SceneFields.hpp"

namespace object_fps_pvp::world {

// Where a box is and how large, for every kind that is one.
[[nodiscard]] const FieldTable<Area>& AreaTable();

} // namespace object_fps_pvp::world
