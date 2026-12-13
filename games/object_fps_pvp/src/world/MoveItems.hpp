#pragma once

// The authority's one System that moves items (MoveItems, FixedUpdate/PostUpdate in ItemMoveSet): registered by
// RegisterGroundItems after PoseGroundItems.

#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::world {

// ItemMoveSet and MoveItems in it (RegisterGroundItems calls it in its place: the registration order is the
// authority's).
void RegisterMoveItems(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
