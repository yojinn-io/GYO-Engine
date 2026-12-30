#pragma once

// The "on" and the "state" of a scene's objects (scene-format 3.1, 3.2): read with their object, and joined to the objects
// they name once every object is read.

#include "object_fps_pvp/world/Scene.hpp"

#include "engine/json/Document.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::world {

// An object's "on", of its kind. Throws data::FieldRefused, the member from "on".
[[nodiscard]] WrittenBindings ReadBindings(const GYO::Engine::Json::Value& on, const SceneKind& kind);

// The object an object's "state" names, by its id. Throws data::FieldRefused, the member from "state".
[[nodiscard]] std::uint32_t ReadStateOf(const GYO::Engine::Json::Value& state, const SceneKind& kind);

// How every object that is on or off starts, and what it follows; the first whose "state" names no object that is on or
// off, itself, one that has another's, or one that starts otherwise than it says of itself.
[[nodiscard]] std::optional<SceneFault> LinkStates(SceneContent& scene, const std::vector<SceneKind>& kinds);

// Every object's Bindings from what it wrote; the first that names no object, or an action its target does not have, that
// needs a player where there may be none, or that turns what has the same state already.
[[nodiscard]] std::optional<SceneFault> LinkBindings(SceneContent& scene, const std::vector<SceneKind>& kinds);

} // namespace object_fps_pvp::world
