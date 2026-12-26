#pragma once

// The targets (overhead-ui declaration 3.5): boxes standing in an arena to be shot at, the first thing a shot
// answers for besides the players. A target is a scene object (world/Scene.hpp): both ends put it before the first
// frame with its shape, full health and a collider among the walls (it stops shots and bodies as a door does). Only
// its state is decision data (TargetState: the authority changes it, a Client is sent it).
//
// The core names what a shot met (JudgeShots: a Shootable collider in ShotRecord::target, kind World); what the hit
// does is the targets':
//
//   FixedUpdate/PostUpdate DamageTargets  the authority, after JudgeShots: each shot of this step that met a target
//                                         takes a body hit's damage from what it has left (a broken one: none)
//                          ResetTargets   the authority, after DamageTargets: a target at 0 is broken; after its reset
//                                         time it is whole again. Broken, it is not Shootable (it still stops a
//                                         shot, which names nothing); whole, it is

#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace object_fps_pvp::world {

// What is left of a target (milli-points, as a player's hp) and the tick it broke (0: whole). Decision data,
// replicated (Codec 1).
struct TargetState final {
    std::uint32_t hp = 0;
    std::uint64_t brokenTick = 0;
    friend bool operator==(const TargetState&, const TargetState&) = default;
};
void HashValue(K::Hasher&, const TargetState&);

// When a target's bar shows over it: once the own shots hit it (and a while after), or always.
enum class TargetBar : std::uint8_t { Engaged = 0, Always = 1 };

// What the scene says of a target: a box of `size` (width, height, thickness) standing on its bottom's centre `at`,
// turned `yaw` (PlayerBody's yaw); its whole health (milli-points), how long it stays broken, and its picture: when its
// bar shows, the name over it (empty: none) and its color. Not decision data: both ends read it from the same scene
// (the scene digest: its box, health and reset time; the picture's fields are the picture's, so two ends with other
// pictures play together, as a door's color).
struct TargetShape final {
    GYO::Engine::Math::Vec3 at{};
    float yaw = 0.0F;
    GYO::Engine::Math::Vec3 size{1.0F, 1.0F, 1.0F};
    std::uint32_t health = 0;
    double resetSeconds = 0.0;
    TargetBar bar = TargetBar::Engaged;
    std::string name;
    GYO::Engine::Math::Vec3 color{};
};
void HashValue(K::Hasher&, const TargetShape&);

// The box and where it stands: its centre half its height above `at`, turned about +Y by the yaw.
[[nodiscard]] GYO::Engine::Physics3d::Cuboid TargetBox(const TargetShape& shape);
[[nodiscard]] GYO::Engine::Transform::Transform TargetPose(const TargetShape& shape);

// A target's name is at most this many bytes (as a player's name).
inline constexpr std::size_t kMaxTargetNameBytes = 64;
// A target's health is 1 to this many points.
inline constexpr std::uint32_t kMaxTargetHealthPoints = 1'000'000;

inline constexpr const char* kTargetsKind = "targets";
[[nodiscard]] SceneKind TargetsKind();

} // namespace object_fps_pvp::world
