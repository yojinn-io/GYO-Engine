#pragma once

// The sounds a scene places (data/PlacedSound.hpp). Only a Client has a use for one, from the scene as read
// (SceneData::sound): it puts nothing into a World. Its digest is the same whatever it writes, so that an author tries
// another sound, or a louder one, without the Match's file being changed too.

#include "object_fps_pvp/world/SceneKinds.hpp"

namespace object_fps_pvp::world {

inline constexpr const char* kSoundsKind = "sounds";
[[nodiscard]] SceneKind SoundsKind();

} // namespace object_fps_pvp::world
