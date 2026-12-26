#pragma once

// Portals: two openings in one World that lead to each other (docs/architecture/target/v2/portal.zh-Hant.md, Design
// Invariants PT-1 to PT-4). What goes into one comes out of the other, turned by the difference between the two. The
// Module says where something comes out and whether it went through; when to ask, and what of a body, a shot or a view
// to change, is the author's (a character's speed, its view and its history are the game's). Bevy has no such Module:
// its games write the arithmetic themselves; here walking, shooting and drawing (portal_view) have to agree on it.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/kernel/Hash.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/math/geometry/Ray.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/transform/Transform.hpp"

namespace GYO::Engine::Portal {

// One portal, on an entity with a Transform: the middle of the opening's lower edge, +Z out of it, towards whoever may
// walk in. The Transform is its place in the World (a portal has no parent: what is decided never reads
// GlobalTransform), upright (turned about +Y only) and not scaled. Where two machines have to agree on what came out, the
// two portals' Transforms are the same bits on both: a rotation each makes of an angle with its own sine and cosine may
// not be (docs/architecture/math.md).
struct Portal final {
    // The portal this one leads to, of the same size. Usually that one leads back here; it does not have to.
    Kernel::EntityId other = 0;
    float width = 1.0F;
    float height = 2.0F;
};

inline void HashValue(Kernel::Hasher& h, const Portal& v) {
    Kernel::HashValue(h, v.other);
    Kernel::HashValue(h, v.width);
    Kernel::HashValue(h, v.height);
}

// A portal's values come from data (a scene's), so a wrong one is reported, not asserted.
enum class PortalErrorCode : std::uint8_t {
    // The entity is no portal or has a parent, or its size is not positive and finite, or its Transform not finite, not
    // upright or scaled.
    InvalidPortal = 1,
    // other is no portal in this World, has a parent, or is the portal itself.
    NoOther,
    // The two are not of one size: a point of one opening would have no place in the other.
    SizesDiffer,
};

[[nodiscard]] constexpr const char* ToString(const PortalErrorCode code) noexcept {
    switch (code) {
    case PortalErrorCode::InvalidPortal: return "InvalidPortal";
    case PortalErrorCode::NoOther: return "NoOther";
    case PortalErrorCode::SizesDiffer: return "SizesDiffer";
    }
    return "Unknown";
}

using PortalError = Base::Error<PortalErrorCode>;
static_assert(Base::CodedError<PortalError>);

template <class T>
using PortalResult = Base::Result<T, PortalError>;

// A portal's opening, checked: what the functions below take. Its front is the side +Z points to.
struct Opening final {
    Math::Vec3 position{};
    // About +Y only, unit length.
    Math::Quaternion rotation{};
    float width = 0.0F;
    float height = 0.0F;
};

[[nodiscard]] PortalResult<Opening> OpeningOf(const Portal& portal, const Transform::Transform& at);

// The direction out of the opening, unit length.
[[nodiscard]] Math::Vec3 OutwardOf(const Opening& opening) noexcept;
// How far the point is in front of the opening's plane; below 0 behind it.
[[nodiscard]] float InFrontOf(const Opening& opening, Math::Vec3 point) noexcept;

// The way from one portal to another. Of the same two openings, a point and a direction come out the same bits on every
// machine: no function of the platform's is taken but in Yaw.
struct Passage final {
    Opening from;
    Opening to;
    // from's turn undone, half a turn (into one opening is out of the other), to's turn.
    Math::Quaternion turn{};

    // Where a point is on the other side: one in front of from comes behind to by as much, and the other way round. For what
    // is seen or felt through the opening (a view, where a shot came from).
    [[nodiscard]] Math::Vec3 Point(Math::Vec3 point) const noexcept;
    [[nodiscard]] Math::Vec3 Vector(Math::Vec3 vector) const noexcept;
    // Not made unit length again: what keeps its rotation through many portals does that itself.
    [[nodiscard]] Math::Quaternion Rotation(Math::Quaternion rotation) const noexcept;
    // Point for something that went through: in front of to, never on the wrong side by rounding (it would stay behind the
    // opening, which leads nowhere from there). One that did not go through is put in front all the same: ask Crosses first.
    [[nodiscard]] Math::Vec3 Emerge(Math::Vec3 point) const noexcept;
    // What a yaw (math.md: positive turns +Z toward +X) grows by, in [-pi, pi]: half a turn may be either end, so wrap a
    // difference of two.
    [[nodiscard]] float Yaw() const noexcept;
};

[[nodiscard]] PortalResult<Passage> PassageOf(const Opening& from, const Opening& to);

// Where on the way from a to b (0 to 1) it goes through the opening: in from the front, a in front of the plane or on it and
// b behind it, within the edges (or on them, to a float's rounding). nullopt: it does not. By the way and not by the side alone, so no speed is too
// high; one that ends on the plane has not gone through, and does with its next step inwards. Nothing goes in from behind:
// what has just come out does not go back. For a body, a point well above its feet (its middle): the foot of the opening
// is an edge, and feet on the floor are on it.
[[nodiscard]] std::optional<float> Crosses(const Opening& opening, Math::Vec3 a, Math::Vec3 b) noexcept;

struct PortalHit final {
    // Which of the openings given.
    std::size_t index = 0;
    // From the ray's origin, in the World's units.
    float distance = 0.0F;
};

// The first opening the ray goes into within range (the World's units, whatever the direction's length; may be infinite),
// the earlier one given when two are as near. nullopt: none, a direction of no length or a range below 0.
[[nodiscard]] std::optional<PortalHit> NearestPortal(std::span<const Opening> openings, const Math::Ray& ray, float range) noexcept;

// What a System takes to look portals up. Without a parent: a Transform is a place in the World only then.
using Portals = Kernel::Query<Kernel::Read<Portal>, Kernel::Read<Transform::Transform>, Kernel::Without<Kernel::ChildOf>>;

// The way through this entity's portal. An error's detail names the entity at fault, this one or its other.
[[nodiscard]] PortalResult<Passage> PassageFrom(const Portals& portals, Kernel::EntityId portal);

} // namespace GYO::Engine::Portal
