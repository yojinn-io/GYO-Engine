#pragma once

// Reading a set's roles from JSON, shared by the character's base set (ParseAnimationSet) and a weapon's third-person
// table (ParseWeapon).

#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "engine/json/Document.hpp"

#include <vector>

namespace object_fps_pvp::sim {

// The roles of a clips object ({ "<role>": <clip> or [<clip>, ...] }), in its order. Throws std::runtime_error: a role
// neither a clip nor a non-empty array of clips, a clip's model_asset_id or clip missing or not a string.
[[nodiscard]] std::vector<RoleClips> ReadRoleClips(const GYO::Engine::Json::ObjectView& clips);

} // namespace object_fps_pvp::sim
