#pragma once

// The scene kinds of the rooms behind portals (docs/scene-format.zh-Hant.md 6.3): a shell, the box on the map, and a
// room. A shell names its room, and once the whole file is read the two are put together (LinkPortals): both get their
// walls, with a hole in front, and the scene its PortalRooms. Nothing moves or changes in a match, so neither end sends
// anything of them.
//
// Both kinds are placed the same way: at is the middle of the doorway's threshold, yaw the way the doorway faces, out
// of the box; the box and the room go back from there. With the same yaw, whoever walks in keeps the direction.

#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <vector>

namespace object_fps_pvp::world {

struct DoorwaySize final {
    float width = 0.0F;
    float height = 0.0F;
};

struct PortalShell final {
    GYO::Engine::Math::Vec3 at{};
    float yaw = 0.0F;
    // Outside: its walls are within.
    GYO::Engine::Math::Vec3 size{};
    DoorwaySize opening{};
    GYO::Engine::Math::Vec3 color{};
    // The room it leads into: that object's id in the scene.
    std::int64_t to = 0;
};

struct PortalRoom final {
    GYO::Engine::Math::Vec3 at{};
    float yaw = 0.0F;
    // Inside: its walls are around it.
    GYO::Engine::Math::Vec3 size{};
    GYO::Engine::Math::Vec3 floorColor{};
    GYO::Engine::Math::Vec3 wallColor{};
    GYO::Engine::Math::Vec3 ceilingColor{};
};

inline constexpr const char* kPortalShellsKind = "portal_shells";
inline constexpr const char* kPortalRoomsKind = "portal_rooms";
[[nodiscard]] SceneKind PortalShellsKind();
[[nodiscard]] SceneKind PortalRoomsKind();

// ---- What a Client draws of them: the same walls as those walked into.

// How thick the walls of both are.
inline constexpr float kPortalWall = 0.1F;

// The walls of each, in its doorway's own axes: the opening in the plane z = 0, +Z out of it towards whoever may walk in.
// The shell's: behind its doorway, no floor of its own (the map's goes on in it).
[[nodiscard]] std::vector<GYO::Engine::Math::Aabb> ShellWalls(const PortalShell& shell);
// The room's: in front of its doorway, the hole as large as the shell's, and the floor going on under the space behind.
struct RoomWalls final {
    GYO::Engine::Math::Aabb floor;
    GYO::Engine::Math::Aabb ceiling;
    std::vector<GYO::Engine::Math::Aabb> sides;
};
[[nodiscard]] RoomWalls RoomWallsOf(const PortalRoom& room, const PortalShell& shell);

// A shell and the room it leads into, as the scene has them, each with its entity and where its doorway stands.
struct LinkedPortal final {
    GYO::Kernel::EntityId shellEntity = 0;
    GYO::Kernel::EntityId roomEntity = 0;
    PortalShell shell;
    PortalRoom room;
    GYO::Engine::Transform::Transform shellDoor{};
    GYO::Engine::Transform::Transform roomDoor{};
};
// Those of a scene that is linked (LinkScene), in the file's order of the shells.
[[nodiscard]] std::vector<LinkedPortal> PortalsOf(const SceneContent& scene);

} // namespace object_fps_pvp::world
