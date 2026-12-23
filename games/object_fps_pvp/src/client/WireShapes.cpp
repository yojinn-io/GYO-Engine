#include "object_fps_pvp/client/WireShapes.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec4.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <variant>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;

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
    const auto at = [&pose](const Math::Vec3 local) { return pose.translation + Math::Rotate(pose.rotation, local); };
    // One overload per kind: a new kind of Shape does not compile until it says what it draws.
    struct Kinds final {
        std::vector<WorldLine>& lines;
        const P::Pose& pose;
        const decltype(at)& place;
        void operator()(const P::Ball& ball) const { AddBall(lines, pose.translation, ball.radius); }
        void operator()(const P::Capsule& capsule) const { AddCapsule(lines, place(capsule.a), place(capsule.b), capsule.radius); }
        void operator()(const P::Cuboid& box) const { AddBox(lines, box.halfExtents, pose); }
        void operator()(const P::BoxSet&) const {}
    };
    std::visit(Kinds{lines, pose, at}, shape);
}

void AddOutline(std::vector<WorldLine>& lines, const character::HitShape& shape) {
    if (shape.box) {
        AddBox(lines, shape.box->half, P::Pose{shape.a, shape.box->rotation});
    } else {
        AddCapsule(lines, shape.a, shape.b, shape.radius);
    }
}

std::optional<std::pair<Math::Vec2, Math::Vec2>> PlaceLine(const Math::Matrix4& clipFromWorld, const Math::Matrix4& hudFromClip, const WorldLine& line) {
    const Math::Vec4 a = Math::Multiply(clipFromWorld, Math::Vec4{line.a.x, line.a.y, line.a.z, 1.0F});
    const Math::Vec4 b = Math::Multiply(clipFromWorld, Math::Vec4{line.b.x, line.b.y, line.b.z, 1.0F});
    // Cut before the divide by w (Liang and Barsky): an end behind the eye has a negative w, and dividing by it would
    // mirror it to the other side of the picture. Inside is z >= 0 (near) and z <= w (far).
    float from = 0.0F;
    float to = 1.0F;
    const auto cut = [&from, &to](const float insideA, const float insideB) {
        if (insideA < 0.0F && insideB < 0.0F) return false;
        if (insideA < 0.0F) from = std::max(from, insideA / (insideA - insideB));
        if (insideB < 0.0F) to = std::min(to, insideA / (insideA - insideB));
        return from <= to;
    };
    if (!cut(a.z, b.z) || !cut(a.w - a.z, b.w - b.z)) return std::nullopt;
    const auto place = [&](const float t) {
        const Math::Vec4 clip = a + (b - a) * t;
        const Math::Vec3 onHud = Math::TransformPoint(hudFromClip, Math::Vec3{clip.x / clip.w, clip.y / clip.w, 0.0F});
        return Math::Vec2{onHud.x, onHud.y};
    };
    return std::pair{place(from), place(to)};
}

} // namespace object_fps_pvp::client
