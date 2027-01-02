#pragma once

// The areas of a map (pvp-boss declaration 6.1): boxes a scene places, a room each say. A monster whose point is in one is of
// it: it knows of nobody outside, and whoever is in it sees its health on the screen if its kind shows it there
// (character::HealthBar::Screen). Areas do not overlap, so a place is in one at most.

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <vector>

namespace object_fps_pvp::world {

struct Area final {
    // The middle of its bottom, and how it is turned about it.
    Math::Vec3 at{};
    float yaw = 0.0F;
    // Width, height and depth.
    Math::Vec3 size{};
    // Whether a place is in it, its sides counted, or no further than so many metres past one.
    [[nodiscard]] bool Holds(const Math::Vec3& place, float past = 0.0F) const noexcept;
};
void HashValue(K::Hasher& h, const Area& v);

// Whether some of one is in the other. Two rooms side by side only touch.
[[nodiscard]] bool Overlap(const Area& a, const Area& b) noexcept;

using Areas = K::Query<K::Read<Area>>;
// The one a place is in (nullptr: none; where two touch, the lower id's). Good until the World changes.
[[nodiscard]] const Area* AreaAt(const Areas& areas, const Math::Vec3& place);
[[nodiscard]] const Area* AreaAt(const K::World& world, const Math::Vec3& place);

inline constexpr const char* kAreasKind = "areas";
// Its component is registered with the monsters' (RegisterMonsters), whose Systems read it in every World.
[[nodiscard]] SceneKind AreasKind();
// Those of a scene as read, for the link of another kind.
[[nodiscard]] std::vector<Area> AreasOf(const SceneContent& scene);

} // namespace object_fps_pvp::world
