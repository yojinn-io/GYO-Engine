#pragma once

// The doors (interact-door declaration section 3): the first kind of interaction target. A door is a scene object
// (world/Scene.hpp; its data in the scene file, not the map): both ends put it before the first frame with its shape and
// its first state. Only its state is decision data (DoorState: the Match changes it, a Client is sent it and predicts
// with it); its pose (Transform) follows from the state every step (PoseDoors), so the walls a body moves against and a
// shot meets are the door as it stands at that step, and the core's Systems need no change.
//
//   FixedUpdate/First      PoseDoors      both ends: each door's Transform from its DoorState (none: as it was)
//   FixedUpdate/PostUpdate OperateDoors   the authority, after RunBindings (world/Bindings.hpp): a door asked to turns,
//                                         unless its new pose would meet a living player's body; one asked to be open or
//                                         shut (not one turned by hand) then waits and turns once nobody is in the way

#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <map>

namespace object_fps_pvp::world {

// Open (1) or shut (0). Decision data, replicated (Codec 1).
struct DoorState final {
    std::uint8_t open = 0;
    friend bool operator==(const DoorState&, const DoorState&) = default;
};
void HashValue(K::Hasher&, const DoorState&);

// Its kind's actions, by their places (Doors.cpp DoorsKind).
enum class DoorAction : std::uint32_t { Toggle, Open, Close };
// How a door asked to do it is to stand (open: it stands open). The rule of both ends: a Client says by it what will change.
[[nodiscard]] constexpr bool OpenAfter(const DoorAction action, const bool open) { return action == DoorAction::Toggle ? !open : action == DoorAction::Open; }

// The doors that wait to stand open (true) or shut, each asked so while a player was in the way. The authority's: a
// Client sees the door when it turns.
struct DoorsAsked final {
    std::map<K::EntityId, bool> open;
};
void HashValue(K::Hasher&, const DoorsAsked&);

// What the scene says of a door: its leaf, standing on the floor at the hinge when shut, runs `width` from the hinge to
// the right of a body facing `yaw` (PlayerBody's yaw), `height` up and `thickness` across (centred on that line);
// open, it is turned `swing` radians about the hinge's vertical (the sign says which way). Not decision data: both ends
// read it from the same scene (the scene digest: its geometry; the color is the picture's, so two ends with other
// colors play together).
struct DoorShape final {
    GYO::Engine::Math::Vec3 hinge{};
    float yaw = 0.0F;
    float width = 1.0F;
    float height = 2.0F;
    float thickness = 0.1F;
    float swing = 0.0F;
    GYO::Engine::Math::Vec3 color{};
};
void HashValue(K::Hasher&, const DoorShape&);

// The leaf: a box of the shape's width, height and thickness, its centre at DoorPose's translation.
[[nodiscard]] GYO::Engine::Physics3d::Cuboid DoorLeaf(const DoorShape& shape);

// The leaf's turn about the hinge's vertical when it is `turned` of the way open (0: shut, 1: open; a picture swinging
// between them is in between).
[[nodiscard]] GYO::Engine::Math::Quaternion DoorTurn(const DoorShape& shape, float turned);

// The leaf's pose when it is `turned` of the way open: its centre and its turn about +Y (DoorTurn).
[[nodiscard]] GYO::Engine::Transform::Transform DoorLeafPose(const DoorShape& shape, float turned);

// The leaf's pose for a state: DoorLeafPose of 0 or 1.
[[nodiscard]] GYO::Engine::Transform::Transform DoorPose(const DoorShape& shape, bool open);

inline constexpr const char* kDoorsKind = "doors";
[[nodiscard]] SceneKind DoorsKind();

} // namespace object_fps_pvp::world
