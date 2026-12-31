#pragma once

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/present/Overhead.hpp"
#include "object_fps_pvp/world/PropGroup.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Ray.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>

namespace object_fps_pvp::client {

// Frame World: "this thing has a label over it this frame", written by the source System of its kind (the other
// players: TagPlayerOverheads; later a target's or a monster's) in the thing's own units, so the one System that shows
// the labels (ShowOverheads) knows no kind. Presentation only: not decision data, not replicated; it goes with its
// entity.
struct Overhead final {
    static constexpr bool kInSummary = false;
    // Where the label stands this frame (world, with the clearance above the thing).
    GYO::Engine::Math::Vec3 anchor{};
    // Empty: no name.
    std::string label;
    // The bar's fraction in [0, 1]; none: no bar.
    std::optional<float> health;
    present::OverheadPolicy bar = present::OverheadPolicy::Engaged;
};

// Frame World: one piece of the label of target on the names' layer: its name (a Sprite), its bar or the plate under both
// (a Shape2d each).
enum class OverheadPiece : std::uint8_t { Name, Bar, Plate };
struct OverheadPart final {
    static constexpr bool kInSummary = false;
    GYO::Kernel::EntityId target = 0;
    OverheadPiece piece = OverheadPiece::Name;
};

// What the Frame World draws that stands between the eye and a thing: the map's walls, the scene's props and the boxes of
// its other objects as they are drawn (a door swung part of the way stands part of the way; a target as it stands). The
// labels over the heads and the sounds of the other things ask the same (overhead-ui declaration 4.3, O9 (a)): what hides a
// thing from the eye also muffles it. Bodies do not stand between.
struct OccluderBox final {
    GYO::Engine::Physics3d::Cuboid box;
    GYO::Engine::Physics3d::Pose pose;
    GYO::Kernel::EntityId owner = 0;  // the thing it is the box of
};
struct Occluders final {
    const GYO::Engine::Physics3d::BoxSet* walls = nullptr;  // none: not built yet
    std::span<const OccluderBox> boxes;
    std::span<const world::PropGroup> props{};  // no one's
};

// Whether something drawn stands between `from` and `to`. The box of `except` does not (a thing does not hide its own
// label), nor a box `from` or `to` is inside (a sound from a door's leaf is not behind the leaf; an eye in a leaf swinging
// past does not see through it; of the props, that one box alone), nor one the segment only touches at `to` (a thing against
// a wall).
[[nodiscard]] bool Occluded(const Occluders& occluders, GYO::Engine::Math::Vec3 from, GYO::Engine::Math::Vec3 to,
                            GYO::Kernel::EntityId except = 0);

// One shape of a drawn body the crosshair can rest on (a hit shape of another player in the pose the Frame World draws
// it in), and whose body it is.
struct AimShape final {
    character::HitShape shape;
    GYO::Kernel::EntityId owner = 0;
};

// The ray the crosshair looks along: from the world camera through the middle of its picture (the HUD draws the
// crosshair at the middle). None while the camera has no picture.
[[nodiscard]] std::optional<GYO::Engine::Math::Ray> CrosshairRay(const GYO::Engine::Camera::ComputedCamera& world,
                                                                 const GYO::Engine::Transform::GlobalTransform& worldView);

// What the crosshair rests on: the nearest of the map's walls and the props (no one: 0), the boxes of the scene's objects (their
// owner) and the bodies (their owner) along the ray within range; at one distance a wall, then a prop, then a box, then a body
// (what stands in front hides). 0 when nothing is met. The ray's direction is a unit vector.
[[nodiscard]] GYO::Kernel::EntityId AimedAt(const GYO::Engine::Math::Ray& ray, float range, const Occluders& occluders,
                                            std::span<const AimShape> bodies);

// Where an overhead label goes on the HUD's 2D layer this frame, or why it does not show.
enum class OverheadHidden : std::uint8_t {
    NoView,     // the world camera has no picture to place it in (its target's size is not known yet)
    Behind,     // behind the camera, or nearer than its near plane (camera's PastFarPlane, PastNearPlane)
    OffScreen,  // outside the world camera's viewport
    Occluded,   // something drawn stands between the camera and the anchor (Occluded)
};
using OverheadPlacement = std::variant<GYO::Engine::Math::Vec2, OverheadHidden>;

// The world camera (its derived values and where it is) and the HUD camera: the anchor's point on the world camera's
// picture (camera's WorldToViewport, Bevy's world_to_viewport), then that point on the HUD camera's 2D plane
// (ViewportToWorld2d, Bevy's viewport_to_world_2d). The cheap reasons first; what stands between last (not the
// labelled thing's own box).
[[nodiscard]] OverheadPlacement PlaceOverhead(const GYO::Engine::Camera::ComputedCamera& world,
                                              const GYO::Engine::Transform::GlobalTransform& worldView,
                                              const GYO::Engine::Camera::ComputedCamera& hud,
                                              const GYO::Engine::Transform::GlobalTransform& hudView, GYO::Engine::Math::Vec3 anchor,
                                              const Occluders& occluders, GYO::Kernel::EntityId labelled = 0);

} // namespace object_fps_pvp::client
