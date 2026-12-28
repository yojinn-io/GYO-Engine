#pragma once

// The optional "respawn" of a point's data, one for every kind of point that brings out something again (Pickups.cpp,
// Monsters.cpp). From when the time runs is the kind's to say.

#include "world/SceneFields.hpp"

namespace object_fps_pvp::world {

struct RespawnFields final {
    float seconds = 0.0F;
};

[[nodiscard]] inline FieldTable<RespawnFields> RespawnTable() {
    return FieldTable<RespawnFields>().Number("seconds", &RespawnFields::seconds, {"再出現までの時間", "Delay"},
                                              {.range = {.above = 0.0}, .initial = 30.0, .unit = "s"});
}

} // namespace object_fps_pvp::world
