#pragma once

#include "editor/level/Placing.hpp"
#include "editor/level/Scene.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace editor::level {

// Whether a thing is shown when the map is cut at a height: one that stands higher is not.
[[nodiscard]] bool Shown(const ObjectBox& box, float cut);

// How far along a ray a box is, in the ray's own lengths; none when it does not meet it.
[[nodiscard]] std::optional<float> DistanceTo(const ObjectBox& box, const GYO::Engine::Math::Ray& ray);

// The things a ray meets before a wall or the ground, the nearest first; not one the ray begins in, such as a large zone around the
// eye, and not one without a box.
using BoxOfThing = std::function<std::optional<ObjectBox>(const SceneObject& thing)>;
[[nodiscard]] std::vector<std::uint64_t> ThingsAt(std::span<const std::shared_ptr<const SceneObject>> things, const BoxOfThing& boxOf, const Solid& walls,
                                                  const GYO::Engine::Math::Ray& ray, float cut);

} // namespace editor::level
