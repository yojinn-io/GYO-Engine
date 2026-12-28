#include "object_fps_pvp/world/PortalRooms.hpp"

#include <algorithm>
#include <cmath>

namespace object_fps_pvp::world {

namespace Math = GYO::Engine::Math;
namespace PT = GYO::Engine::Portal;

namespace {

// In the doorway's own axes: +Z into the room.
Math::Vec3 FromDoor(const PT::Opening& door, const Math::Vec3 point) noexcept {
    return Math::Rotate(Math::Conjugate(door.rotation), point - door.position);
}

// Of every way of the pairs, the one along which the doorway is met first (no way: none is), and how far along.
template <class Along>
DoorwayAhead FirstOf(const std::vector<PortalPair>& pairs, const Along& along) noexcept {
    DoorwayAhead first;
    for (const PortalPair& pair : pairs) {
        for (const PT::Passage* way : {&pair.in, &pair.out}) {
            const std::optional<float> at = along(*way);
            if (at && (first.way == nullptr || *at < first.distance)) first = DoorwayAhead{way, *at};
        }
    }
    return first;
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

const PortalPair* PortalRooms::At(const Math::Vec3 point) const noexcept {
    const auto found = std::find_if(pairs.begin(), pairs.end(), [&](const PortalPair& pair) { return pair.room.Holds(point); });
    return found != pairs.end() ? &*found : nullptr;
}

const PT::Passage* PortalRooms::WalkedThrough(const Math::Vec3 a, const Math::Vec3 b) const noexcept {
    return FirstOf(pairs, [&](const PT::Passage& way) { return PT::Crosses(way.from, a, b); }).way;
}

std::optional<DoorwayAhead> PortalRooms::Ahead(const Math::Ray& ray, const float range) const noexcept {
    const DoorwayAhead first = FirstOf(pairs, [&](const PT::Passage& way) -> std::optional<float> {
        const std::optional<PT::PortalHit> met = PT::NearestPortal({&way.from, 1}, ray, range);
        return met ? std::optional<float>(met->distance) : std::nullopt;
    });
    return first.way != nullptr ? std::optional<DoorwayAhead>(first) : std::nullopt;
}

Math::Vec3 PortalRooms::SeenFrom(const Math::Vec3 here, const Math::Vec3 point) const noexcept {
    const PortalPair* mine = At(here);
    const PortalPair* theirs = At(point);
    if ((mine == nullptr) == (theirs == nullptr)) return point;
    return theirs != nullptr ? theirs->out.Point(point) : mine->in.Point(point);
}

} // namespace object_fps_pvp::world
