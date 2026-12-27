#pragma once

// The scene kinds of the rooms behind portals (docs/scene-format.zh-Hant.md 6.3): a shell, the box on the map, and a
// room. A shell names its room, and once the whole file is read the two are put together (LinkPortals): both get their
// walls, with a hole in front, and the scene its PortalRooms. Nothing moves or changes in a match, so neither end sends
// anything of them.
//
// Both kinds are placed the same way: at is the middle of the doorway's threshold, yaw the way the doorway faces, out
// of the box; the box and the room go back from there. With the same yaw, whoever walks in keeps the direction.

#include "object_fps_pvp/world/SceneKinds.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>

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

} // namespace object_fps_pvp::world
