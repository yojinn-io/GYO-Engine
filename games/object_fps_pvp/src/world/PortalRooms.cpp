#include "object_fps_pvp/world/PortalRooms.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace object_fps_pvp::world {

namespace Math = GYO::Engine::Math;
namespace PT = GYO::Engine::Portal;

namespace {

// In the doorway's own axes: +Z into the room.
Math::Vec3 FromDoor(const PT::Opening& door, const Math::Vec3 point) noexcept {
    return Math::Rotate(Math::Conjugate(door.rotation), point - door.position);
}

} // namespace

bool RoomSpace::Holds(const Math::Vec3 point) const noexcept {
    const Math::Vec3 at = FromDoor(door, point);
    return std::abs(at.x) <= 0.5F * size.x && at.z >= -behind && at.z <= size.z;
}

Math::Vec3 RoomSpace::Kept(const Math::Vec3 feet, const float radius) const noexcept {
    const Math::Vec3 at = FromDoor(door, feet);
    const float side = 0.5F * size.x - radius;
    const Math::Vec3 kept{std::clamp(at.x, -side, side), at.y, std::clamp(at.z, radius - behind, size.z - radius)};
    // Turned there and back only when it moves: a turn costs the last bits.
    if (kept.x == at.x && kept.z == at.z) return feet;
    const Math::Vec3 moved = door.position + Math::Rotate(door.rotation, kept);
    return Math::Vec3{moved.x, feet.y, moved.z};
}

const RoomSpace* PortalRooms::At(const Math::Vec3 point) const noexcept {
    const auto found = std::find_if(rooms.begin(), rooms.end(), [&](const RoomSpace& room) { return room.Holds(point); });
    return found != rooms.end() ? &*found : nullptr;
}

const PT::Passage* PortalRooms::WalkedThrough(const Math::Vec3 a, const Math::Vec3 b) const noexcept {
    const PT::Passage* first = nullptr;
    float at = 0.0F;
    for (std::size_t i = 0; i < doorways.size(); ++i) {
        const std::optional<float> along = PT::Crosses(doorways[i], a, b);
        if (!along || (first != nullptr && *along >= at)) continue;
        first = &ways[i];
        at = *along;
    }
    return first;
}

std::optional<DoorwayAhead> PortalRooms::Ahead(const Math::Ray& ray, const float range) const noexcept {
    const std::optional<PT::PortalHit> met = PT::NearestPortal(doorways, ray, range);
    if (!met) return std::nullopt;
    return DoorwayAhead{&ways[met->index], met->distance};
}

Math::Vec3 PortalRooms::SeenFrom(const Math::Vec3 here, const Math::Vec3 point) const noexcept {
    const RoomSpace* mine = At(here);
    const RoomSpace* theirs = At(point);
    if (mine == theirs) return point;
    for (const PT::Passage& way : ways) {
        if (At(way.from.position) == theirs && At(way.to.position) == mine) return way.Point(point);
    }
    return point;
}

} // namespace object_fps_pvp::world
