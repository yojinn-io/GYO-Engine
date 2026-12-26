#include "engine/portal/Portal.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "engine/math/scalar/Angle.hpp"

namespace GYO::Engine::Portal {

namespace {

// How far a rotation's x and z and its squared length, and a scale, may be from an upright portal's: what composing and
// storing them loses, far below a tilt or a size anyone means.
constexpr float kUprightTolerance = 1.0e-4F;
constexpr float kScaleTolerance = 1.0e-4F;

// How far in front Emerge puts what rounding left behind the plane: more than a float of the place's size can lose in the
// sum and in the next InFrontOf (its share of the largest coordinate), and a tenth of a millimetre near the origin.
constexpr float kEmergeAhead = 1.0e-4F;
constexpr float kEmergeAheadShare = 1.0e-6F;

auto Refused(const PortalErrorCode code, const char* why, std::string which = {}) {
    return Base::Err(PortalError::Make(code, why, std::move(which)));
}

bool IsNear(const float a, const float b, const float tolerance) noexcept { return std::abs(a - b) <= tolerance; }

// Whether a point of the opening's plane is within its edges, or on them; not for a point that is no number.
bool IsWithinEdges(const Opening& opening, const Math::Vec3 point) noexcept {
    const Math::Vec3 at = Math::Rotate(Math::Conjugate(opening.rotation), point - opening.position);
    return std::abs(at.x) <= opening.width * 0.5F && at.y >= 0.0F && at.y <= opening.height;
}

} // namespace

PortalResult<Opening> OpeningOf(const Portal& portal, const Transform::Transform& at) {
    if (!(portal.width > 0.0F) || !(portal.height > 0.0F) || !std::isfinite(portal.width) || !std::isfinite(portal.height)) {
        return Refused(PortalErrorCode::InvalidPortal, "its width and height must be positive and finite");
    }
    if (!Math::IsFinite(at.translation)) return Refused(PortalErrorCode::InvalidPortal, "its position must be finite");
    const auto unscaled = [](const float scale) { return IsNear(scale, 1.0F, kScaleTolerance); };
    if (!unscaled(at.scale.x) || !unscaled(at.scale.y) || !unscaled(at.scale.z)) {
        return Refused(PortalErrorCode::InvalidPortal, "it must not be scaled: width and height are its size");
    }
    const Math::Quaternion q = at.rotation;
    if (!IsNear(Math::LengthSquared(q), 1.0F, kUprightTolerance) || !IsNear(q.x, 0.0F, kUprightTolerance) || !IsNear(q.z, 0.0F, kUprightTolerance)) {
        return Refused(PortalErrorCode::InvalidPortal, "it must stand upright (turned about +Y only)");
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
    const float largest = std::max({std::abs(out.x), std::abs(out.y), std::abs(out.z)});
    return out + OutwardOf(to) * (kEmergeAhead + largest * kEmergeAheadShare - ahead);
}

float Passage::Yaw() const noexcept { return Math::WrapRadians(2.0F * std::atan2(turn.y, turn.w)); }

PortalResult<Passage> PassageOf(const Opening& from, const Opening& to) {
    if (from.width != to.width || from.height != to.height) {
        return Refused(PortalErrorCode::SizesDiffer, "the two portals must be of one size");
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
    if (!IsWithinEdges(opening, a + (b - a) * along)) return std::nullopt;
    return along;
}

std::optional<PortalHit> NearestPortal(const std::span<const Opening> openings, const Math::Ray& ray, const float range) noexcept {
    const float length = Math::Length(ray.direction);
    std::optional<PortalHit> nearest;
    for (std::size_t i = 0; i < openings.size(); ++i) {
        // As Crosses, from in front (or on the plane) to behind; along the ray and not to its end, so a range may be
        // infinite. A direction of no length goes towards no plane.
        const float before = InFrontOf(openings[i], ray.origin);
        const float towards = -Math::Dot(OutwardOf(openings[i]), ray.direction);
        if (!(before >= 0.0F) || !(towards > 0.0F)) continue;
        const float along = before / towards;
        const float distance = along * length;
        if (!(distance <= range) || !IsWithinEdges(openings[i], ray.origin + ray.direction * along)) continue;
        if (!nearest || distance < nearest->distance) nearest = PortalHit{i, distance};
    }
    return nearest;
}

PortalResult<Passage> PassageFrom(const Portals& portals, const Kernel::EntityId portal) {
    // Which of the two is at fault: what is told is told to whoever wrote the scene.
    const auto entity = [](const Kernel::EntityId id) { return "entity " + std::to_string(id); };
    const auto opening = [&](const Portal& of, const Kernel::EntityId id) -> PortalResult<Opening> {
        auto made = OpeningOf(of, *portals.Get<Transform::Transform>(id));
        if (!made) {
            PortalError error = std::move(made).error();
            error.detail = entity(id);
            return Base::Err(std::move(error));
        }
        return made;
    };
    const Portal* from = portals.Get<Portal>(portal);
    if (from == nullptr) return Refused(PortalErrorCode::InvalidPortal, "it has no Portal with a Transform, or it has a parent", entity(portal));
    const Portal* to = from->other != portal ? portals.Get<Portal>(from->other) : nullptr;
    if (to == nullptr) return Refused(PortalErrorCode::NoOther, "other must be another portal of this World, without a parent", entity(portal));
    auto here = opening(*from, portal);
    if (!here) return Base::Err(std::move(here).error());
    auto there = opening(*to, from->other);
    if (!there) return Base::Err(std::move(there).error());
    auto passage = PassageOf(*here, *there);
    if (!passage) return Refused(passage.error().code, "the two portals must be of one size", entity(portal));
    return passage;
}

} // namespace GYO::Engine::Portal
