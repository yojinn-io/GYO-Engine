#include "object_fps_pvp/client/WireShapes.hpp"

#include "engine/math/linear/Quaternion.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <variant>

namespace object_fps_pvp::client {

namespace C = GYO::Engine::Camera;
namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

namespace {

constexpr int kCircleLines = 16;

// The arc from `from` toward `toward` (two perpendicular radii) around centre, `count` sixteenths of a circle long.
void AddArc(std::vector<WorldLine>& lines, const Math::Vec3 centre, const Math::Vec3 from, const Math::Vec3 toward, const int count) {
    const auto at = [&](const int i) {
        const float angle = 2.0F * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(kCircleLines);
        return centre + from * std::cos(angle) + toward * std::sin(angle);
    };
    for (int i = 0; i < count; ++i) lines.push_back(WorldLine{at(i), at(i + 1)});
}

void AddBall(std::vector<WorldLine>& lines, const Math::Vec3 centre, const float radius) {
    const Math::Vec3 x{radius, 0.0F, 0.0F};
    const Math::Vec3 y{0.0F, radius, 0.0F};
    const Math::Vec3 z{0.0F, 0.0F, radius};
    AddArc(lines, centre, x, y, kCircleLines);
    AddArc(lines, centre, y, z, kCircleLines);
    AddArc(lines, centre, z, x, kCircleLines);
}

// a and b in the world.
void AddCapsule(std::vector<WorldLine>& lines, const Math::Vec3 a, const Math::Vec3 b, const float radius) {
    const float length = Math::Distance(a, b);
    if (!(length > 0.0F)) {
        AddBall(lines, a, radius);
        return;
    }
    const Math::Vec3 along = (b - a) * (1.0F / length);
    // Any direction not along the capsule gives the two across it.
    const Math::Vec3 other = std::abs(along.y) < 0.9F ? Math::Vec3{0.0F, 1.0F, 0.0F} : Math::Vec3{1.0F, 0.0F, 0.0F};
    const Math::Vec3 cross = Math::Cross(along, other);
    const Math::Vec3 side = cross * (radius / Math::Length(cross));
    const Math::Vec3 front = Math::Cross(along, side);
    const Math::Vec3 over = along * radius;
    AddArc(lines, a, side, front, kCircleLines);
    AddArc(lines, b, side, front, kCircleLines);
    for (const Math::Vec3 radial : {side, side * -1.0F, front, front * -1.0F}) lines.push_back(WorldLine{a + radial, b + radial});
    for (const Math::Vec3 radial : {side, front}) {
        AddArc(lines, a, radial, over * -1.0F, kCircleLines / 2);
        AddArc(lines, b, radial, over, kCircleLines / 2);
    }
}

void AddBox(std::vector<WorldLine>& lines, const Math::Vec3 half, const P::Pose& pose) {
    // Corner i: bit 0 is +x, bit 1 is +y, bit 2 is +z.
    std::array<Math::Vec3, 8> corners;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const Math::Vec3 local{(i & 1U) != 0 ? half.x : -half.x, (i & 2U) != 0 ? half.y : -half.y, (i & 4U) != 0 ? half.z : -half.z};
        corners[i] = pose.translation + Math::Rotate(pose.rotation, local);
    }
    for (std::size_t i = 0; i < corners.size(); ++i) {
        for (const std::size_t bit : {std::size_t{1}, std::size_t{2}, std::size_t{4}}) {
            if ((i & bit) == 0) lines.push_back(WorldLine{corners[i], corners[i | bit]});
        }
    }
}

} // namespace

void AddOutline(std::vector<WorldLine>& lines, const P::Shape& shape, const P::Pose& pose) {
    if (const auto* box = std::get_if<P::Cuboid>(&shape)) {
        AddBox(lines, box->halfExtents, pose);
    } else if (const auto* ball = std::get_if<P::Ball>(&shape)) {
        AddBall(lines, pose.translation, ball->radius);
    } else if (const auto* capsule = std::get_if<P::Capsule>(&shape)) {
        AddCapsule(lines, pose.translation + Math::Rotate(pose.rotation, capsule->a), pose.translation + Math::Rotate(pose.rotation, capsule->b),
                   capsule->radius);
    }
}

void AddOutline(std::vector<WorldLine>& lines, const character::HitShape& shape) {
    if (shape.box) {
        AddBox(lines, shape.box->half, P::Pose{shape.a, shape.box->rotation});
    } else {
        AddCapsule(lines, shape.a, shape.b, shape.radius);
    }
}

std::optional<std::pair<Math::Vec2, Math::Vec2>> PlaceLine(const C::ComputedCamera& world, const T::GlobalTransform& worldView, const float nearClip,
                                                           const C::ComputedCamera& hud, const T::GlobalTransform& hudView, WorldLine line) {
    // How far past the near plane an end is, along the view (the camera looks along its +Z).
    const auto& m = worldView.matrix.values;
    const Math::Vec3 eye{m[12], m[13], m[14]};
    const Math::Vec3 forward{m[8], m[9], m[10]};
    // A little past the plane, so that rounding does not put the cut end behind it.
    const float cut = nearClip * 1.01F;
    const auto past = [&](const Math::Vec3 point) { return Math::Dot(point - eye, forward) - cut; };
    const float a = past(line.a);
    const float b = past(line.b);
    if (a < 0.0F && b < 0.0F) return std::nullopt;
    if (a < 0.0F) line.a = line.a + (line.b - line.a) * (a / (a - b));
    if (b < 0.0F) line.b = line.b + (line.a - line.b) * (b / (b - a));
    const auto place = [&](const Math::Vec3 point) -> std::optional<Math::Vec2> {
        const auto onPicture = C::WorldToViewport(world, worldView, point);
        if (!onPicture) return std::nullopt;
        const auto onHud = C::ViewportToWorld2d(hud, hudView, *onPicture);
        if (!onHud) return std::nullopt;
        return *onHud;
    };
    const auto from = place(line.a);
    const auto to = place(line.b);
    if (!from || !to) return std::nullopt;
    return std::pair{*from, *to};
}

} // namespace object_fps_pvp::client
