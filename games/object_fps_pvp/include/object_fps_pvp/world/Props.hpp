#pragma once

// A scene's props (docs/scene-format.zh-Hant.md, "props"): models that stand in a map and are only there, such as crates and
// tables. Whoever makes the map says which model, where and which way; what stops a body, a shot and a look is worked out
// of the model itself, at both ends (physics_3d BoxesOfMesh), so there is nothing else to make and nothing to forget when
// the model changes. Nothing moves or changes in a match, so neither end sends anything of them.
//
// Every collider is asked of every step and every shot, one after another, and a map may have hundreds of props; one
// BoxSet is asked through its tree. So those that stand square to one another are one collider, on the entity of the first
// of them (the lowest id): who hits it learns that it is a prop, not which. That also takes the seams out of a floor laid
// of many, which a body would catch on (BoxSetFlags::FixInternalEdges).

#include "object_fps_pvp/data/GivenFiles.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <string>
#include <vector>

namespace object_fps_pvp::world {

struct SceneContent;

// What a prop's model takes up, in its own axes.
struct PropModel final {
    std::vector<GYO::Engine::Math::Aabb> boxes;
};
// As it is drawn, at rest. Throws std::runtime_error: it has no surface, or is too large for boxes.
[[nodiscard]] PropModel PropModelOf(const GYO::Engine::Model::ModelData& model);

// The prop models of the content under root (PropModels), each read once, when a scene first names it. given: read in
// place of those on the disk, and outlives them.
[[nodiscard]] PropModels PropModelsUnder(std::string root, data::GivenFiles* given = nullptr);

// A prop as a Client draws it.
struct PlacedProp final {
    GYO::Kernel::EntityId entity = 0;
    std::string model; // its asset id
    GYO::Engine::Transform::Transform pose;
};
[[nodiscard]] std::vector<PlacedProp> PropsOf(const SceneContent& scene);

inline constexpr const char* kPropsKind = "props";
[[nodiscard]] SceneKind PropsKind();

} // namespace object_fps_pvp::world
