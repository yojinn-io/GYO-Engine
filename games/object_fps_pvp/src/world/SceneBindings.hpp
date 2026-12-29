#pragma once

// The "on" of a scene's objects (scene-format 3.1): read with its object, and joined to the objects it names once every
// object is read.

#include "object_fps_pvp/world/Scene.hpp"

#include "engine/json/Document.hpp"

#include <optional>
#include <vector>

namespace object_fps_pvp::world {

// An object's "on", of its kind. Throws data::FieldRefused, the member from "on".
[[nodiscard]] WrittenBindings ReadBindings(const GYO::Engine::Json::Value& on, const SceneKind& kind);

// Every object's Bindings from what it wrote; the first that names no object, or an action its target does not have or
// that needs a player where there may be none.
[[nodiscard]] std::optional<SceneFault> LinkBindings(SceneContent& scene, const std::vector<SceneKind>& kinds);

} // namespace object_fps_pvp::world
