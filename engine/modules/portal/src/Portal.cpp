#include "engine/portal/Portal.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "engine/math/scalar/Angle.hpp"

namespace GYO::Engine::Portal {

namespace {

// How far a rotation's x and z, its length and a scale may be from an upright portal's: what composing and storing a
// rotation loses, far below a tilt anyone means.
constexpr float kTolerance = 1.0e-4F;

template <class T>
PortalResult<T> Refused(const PortalErrorCode code, const char* why) {
    return Base::Err(PortalError::Make(code, why));
}

bool IsNear(const float a, const float b) noexcept { return std::abs(a - b) <= kTolerance; }

} // namespace

PortalResult<Opening> OpeningOf(const Portal& portal, const Transform::Transform& at) {
    if (!(portal.width > 0.0F) || !(portal.height > 0.0F) || !std::isfinite(portal.width) || !std::isfinite(portal.height)) {
        return Refused<Opening>(PortalErrorCode::InvalidPortal, "its width and height must be positive");
    }
    if (!std::isfinite(Math::Dot(at.translation, at.translation))) {
        return Refused<Opening>(PortalErrorCode::InvalidPortal, "its position must be finite");
    }
    if (!IsNear(at.scale.x, 1.0F) || !IsNear(at.scale.y, 1.0F) || !IsNear(at.scale.z, 1.0F)) {
        return Refused<Opening>(PortalErrorCode::InvalidPortal, "it must not be scaled: width and height are its size");
    }
    const Math::Quaternion q = at.rotation;
    if (!IsNear(Math::LengthSquared(q), 1.0F) || !IsNear(q.x, 0.0F) || !IsNear(q.z, 0.0F)) {
        return Refused<Opening>(PortalErrorCode::InvalidPortal, "it must stand upright (turned about +Y only)");
    }
    return Opening{at.translation, Math::Normalize(Math::Quaternion{0.0F, q.y, 0.0F, q.w}), portal.width, portal.height};
}

Math::Vec3 OutwardOf(const Opening& opening) noexcept { return Math::Rotate(opening.rotation, {0.0F, 0.0F, 1.0F}); }

float InFrontOf(const Opening& opening, const Math::Vec3 point) noexcept {
    return Math::Dot(OutwardOf(opening), point - opening.position);
}

// Relative to the openings: two that are far apart (a room kept far from the map) lose nothing to the distance.
Math::Vec3 Passage::Point(const Math::Vec3 point) const noexcept { return to.position + Vector(point - from.position); }

Math::Vec3 Passage::Vector(const Math::Vec3 vector) const noexcept { return Math::Rotate(turn, vector); }

Math::Quaternion Passage::Rotation(const Math::Quaternion rotation) const noexcept { return Math::Multiply(turn, rotation); }

Math::Vec3 Passage::Emerge(const Math::Vec3 point) const noexcept {
    const Math::Vec3 out = Point(point);
    const float ahead = InFrontOf(to, out);
    if (ahead >= 0.0F) return out;
    // Past the plane by more than a float of this size can lose in the sum and in the next InFrontOf.
    const float reach = std::max({std::abs(out.x), std::abs(out.y), std::abs(out.z)});
    return out + OutwardOf(to) * (kTolerance + reach * 1.0e-6F - ahead);
}

float Passage::Yaw() const noexcept { return Math::WrapRadians(2.0F * std::atan2(turn.y, turn.w)); }

PortalResult<Passage> PassageOf(const Opening& from, const Opening& to) {
    if (from.width != to.width || from.height != to.height) {
        return Refused<Passage>(PortalErrorCode::SizesDiffer, "the two portals must be of one size");
    }
    // Half a turn about +Y, exactly.
    constexpr Math::Quaternion around{0.0F, 1.0F, 0.0F, 0.0F};
    return Passage{from, to, Math::Multiply(to.rotation, Math::Multiply(around, Math::Conjugate(from.rotation)))};
}

std::optional<float> Crosses(const Opening& opening, const Math::Vec3 a, const Math::Vec3 b) noexcept {
    const float before = InFrontOf(opening, a);
    const float after = InFrontOf(opening, b);
    if (!(before >= 0.0F) || !(after < 0.0F)) return std::nullopt;
    const float along = before / (before - after);
    const Math::Vec3 at = Math::Rotate(Math::Conjugate(opening.rotation), a + (b - a) * along - opening.position);
    if (!(std::abs(at.x) <= opening.width * 0.5F) || !(at.y >= 0.0F) || !(at.y <= opening.height)) return std::nullopt;
    return along;
}

std::optional<PortalHit> NearestPortal(const std::span<const Opening> openings, const Math::Ray& ray, const float range) noexcept {
    const float length = Math::Length(ray.direction);
    if (!(length > 0.0F) || !std::isfinite(length)) return std::nullopt;
    const Math::Vec3 end = ray.origin + ray.direction * (range / length);
    std::optional<PortalHit> nearest;
    for (std::size_t i = 0; i < openings.size(); ++i) {
        const std::optional<float> along = Crosses(openings[i], ray.origin, end);
        if (along && (!nearest || *along * range < nearest->distance)) nearest = PortalHit{i, *along * range};
    }
    return nearest;
}

PortalResult<Passage> PassageFrom(Portals& portals, const Kernel::EntityId portal) {
    const Portal* from = portals.Get<Portal>(portal);
    if (from == nullptr) return Refused<Passage>(PortalErrorCode::InvalidPortal, "the entity has no Portal with a Transform");
    const Portal* to = from->other != portal ? portals.Get<Portal>(from->other) : nullptr;
    if (to == nullptr) return Refused<Passage>(PortalErrorCode::NoOther, "other must be another portal of this World");
    auto here = OpeningOf(*from, *portals.Get<Transform::Transform>(portal));
    if (!here) return Base::Err(std::move(here).error());
    auto there = OpeningOf(*to, *portals.Get<Transform::Transform>(from->other));
    if (!there) return Base::Err(std::move(there).error());
    return PassageOf(*here, *there);
}

} // namespace GYO::Engine::Portal
