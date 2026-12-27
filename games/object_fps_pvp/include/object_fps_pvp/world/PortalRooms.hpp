#pragma once

// The rooms behind portals (portal declaration section 5): a box on the map with a doorway (a shell), and a room larger
// than the box, away from the map, that the doorway leads into. What a match asks of them -- a step, a shot, a drop, the
// place a hit came from -- is asked here, of an arena's PortalRooms (GameRules): both ends read the same scene, so the
// answers are the same, and an arena without any has an empty one, which changes nothing.
//
// The arithmetic of going through is the portal Module's (engine/portal/Portal.hpp); the kinds of scene object they are
// read from are world/PortalScene.hpp's.

#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Ray.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/portal/Portal.hpp"

#include <optional>
#include <vector>

namespace object_fps_pvp::world {

// A room where it stands.
struct RoomSpace final {
    // Its doorway, the front into the room.
    GYO::Engine::Portal::Opening door{};
    // Inside: width, height, and depth from the doorway.
    GYO::Engine::Math::Vec3 size{};
    // How far its floor goes on behind the doorway: half of a body is still there when its middle has come through.
    float behind = 0.0F;

    // By the ground alone, whatever the height: a room is never above or below the map (LinkPortals).
    [[nodiscard]] bool Holds(GYO::Engine::Math::Vec3 point) const noexcept;
    // The feet of a body of radius kept inside the room's walls, the doorway's space behind included; the same bits when
    // they are.
    [[nodiscard]] GYO::Engine::Math::Vec3 Kept(GYO::Engine::Math::Vec3 feet, float radius) const noexcept;
};

// A shell's outside, as one box.
struct ShellBox final {
    GYO::Kernel::EntityId entity = 0;
    GYO::Engine::Physics3d::Cuboid box{};
    GYO::Engine::Physics3d::Pose pose{};
};

// A doorway met along a ray: the way through it and how far it is.
struct DoorwayAhead final {
    const GYO::Engine::Portal::Passage* way = nullptr;
    float distance = 0.0F;
};

struct PortalRooms final {
    // Every doorway, the shells' and the rooms', and the way each leads (ways[i] from doorways[i]).
    std::vector<GYO::Engine::Portal::Opening> doorways;
    std::vector<GYO::Engine::Portal::Passage> ways;
    std::vector<RoomSpace> rooms;
    std::vector<ShellBox> shells;

    // The room a point is in (nullptr: none, it is on the map).
    [[nodiscard]] const RoomSpace* At(GYO::Engine::Math::Vec3 point) const noexcept;
    // The way a body took whose middle went from a to b (nullptr: it went through no doorway).
    [[nodiscard]] const GYO::Engine::Portal::Passage* WalkedThrough(GYO::Engine::Math::Vec3 a, GYO::Engine::Math::Vec3 b) const noexcept;
    // The first doorway a ray goes into within range.
    [[nodiscard]] std::optional<DoorwayAhead> Ahead(const GYO::Engine::Math::Ray& ray, float range) const noexcept;
    // Where a point is as seen from another: behind the doorway between the two when they are on its two sides, else the
    // point itself.
    [[nodiscard]] GYO::Engine::Math::Vec3 SeenFrom(GYO::Engine::Math::Vec3 here, GYO::Engine::Math::Vec3 point) const noexcept;
};

} // namespace object_fps_pvp::world
