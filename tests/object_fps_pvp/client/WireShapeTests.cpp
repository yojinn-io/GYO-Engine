// The developer console's outlines (client/WireShapes.hpp): a shape as lines in the world, and a line on the HUD's 2D
// layer. Pure: the cameras' derived values are computed here as the camera Module computes them.
#include <doctest/doctest.h>

#include "object_fps_pvp/client/WireShapes.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace {
namespace C = GYO::Engine::Camera;
namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;
namespace PC = object_fps_pvp::client;

// The Client's cameras, as in OverheadTests.cpp, at the origin: the world camera looking along +Z, the HUD's 2D camera.
// Their view matrices are the identity, so clipFromWorld is clipFromView.
const C::TargetSize kWindow{{1280, 720}, 1.0F};

Math::Matrix4 ClipFromWorld() {
    C::PerspectiveProjection perspective;
    perspective.verticalFov = 1.2F;
    perspective.nearClip = 0.05F;
    perspective.farClip = 150.0F;
    return C::Compute(C::Camera{}, C::Projection{perspective}, &kWindow).clipFromView;
}

Math::Matrix4 HudFromClip() {
    C::OrthographicProjection flat = C::OrthographicProjection::Default2d();
    flat.scalingMode = C::ScalingFixed{1280.0F, 720.0F};
    const auto inverse = Math::Inverse(C::Compute(C::Camera{}, C::Projection{flat}, &kWindow).clipFromView);
    REQUIRE(inverse.has_value());
    return *inverse;
}

auto Place(const PC::WorldLine& line) { return PC::PlaceLine(ClipFromWorld(), HudFromClip(), line); }

// How far a point is from the segment from a to b.
float FromSegment(const Math::Vec3 point, const Math::Vec3 a, const Math::Vec3 b) {
    const Math::Vec3 along = b - a;
    const float whole = Math::Dot(along, along);
    const float t = whole > 0.0F ? std::clamp(Math::Dot(point - a, along) / whole, 0.0F, 1.0F) : 0.0F;
    return Math::Distance(point, a + along * t);
}
} // namespace

TEST_CASE("client: outlines: a turned box is its twelve edges between its corners") {
    const Math::Vec3 half{1.0F, 2.0F, 3.0F};
    const P::Pose pose{{10.0F, 0.0F, -4.0F}, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float> / 2.0F)};
    std::vector<PC::WorldLine> lines;
    PC::AddOutline(lines, P::Shape{P::Cuboid{half}}, pose);
    REQUIRE_MESSAGE(lines.size() == 12, "[pvp-outline-box]");
    float length = 0.0F;
    for (const PC::WorldLine& line : lines) {
        length += Math::Distance(line.a, line.b);
        for (const Math::Vec3 end : {line.a, line.b}) {
            const Math::Vec3 from = end - pose.translation;
            // A quarter turn about Y: the box's x and z extents change places.
            CHECK_MESSAGE(std::abs(from.x) == doctest::Approx(3.0F), "[pvp-outline-box-turned]");
            CHECK(std::abs(from.y) == doctest::Approx(2.0F));
            CHECK(std::abs(from.z) == doctest::Approx(1.0F));
        }
    }
    CHECK_MESSAGE(length == doctest::Approx(4.0F * (2.0F + 4.0F + 6.0F)), "[pvp-outline-box] each edge once");
}

TEST_CASE("client: outlines: a capsule's and a ball's lines lie on their surface") {
    object_fps_pvp::character::HitShape shape;
    shape.radius = 0.25F;
    for (const Math::Vec3 b : {Math::Vec3{1.0F, 2.0F, 3.5F}, Math::Vec3{1.0F, 3.0F, 3.0F}, Math::Vec3{1.0F, 2.0F, 3.0F}}) {
        shape.a = {1.0F, 2.0F, 3.0F};
        shape.b = b;
        std::vector<PC::WorldLine> lines;
        PC::AddOutline(lines, shape);
        REQUIRE_FALSE(lines.empty());
        float highest = -100.0F;
        for (const PC::WorldLine& line : lines) {
            for (const Math::Vec3 end : {line.a, line.b}) {
                CHECK_MESSAGE(FromSegment(end, shape.a, shape.b) == doctest::Approx(0.25F).epsilon(0.001), "[pvp-outline-capsule]");
                highest = std::max(highest, end.y);
            }
            // Along the surface too, not through the shape: a chord of a sixteenth of a circle, or a straight side.
            CHECK_MESSAGE(FromSegment((line.a + line.b) * 0.5F, shape.a, shape.b) > 0.24F, "[pvp-outline-capsule-along]");
        }
        // The ends' domes are there: the top of an upright one is a radius over its end.
        CHECK_MESSAGE(highest == doctest::Approx(std::max(shape.a.y, shape.b.y) + 0.25F).epsilon(0.001), "[pvp-outline-capsule-ends]");
    }
    // A collider's capsule stands where its pose puts it, one that is not about its own origin too.
    std::vector<PC::WorldLine> off;
    PC::AddOutline(off, P::Shape{P::Capsule{{0.0F, 0.0F, 0.0F}, {0.0F, 2.0F, 0.0F}, 0.5F}}, P::Pose{{5.0F, 0.0F, 0.0F}, {}});
    REQUIRE_FALSE(off.empty());
    for (const PC::WorldLine& line : off) {
        CHECK_MESSAGE(FromSegment(line.a, {5.0F, 0.0F, 0.0F}, {5.0F, 2.0F, 0.0F}) == doctest::Approx(0.5F).epsilon(0.001), "[pvp-outline-posed]");
    }
    std::vector<PC::WorldLine> lines;
    PC::AddOutline(lines, P::Shape{P::CapsuleY(1.0F, 0.5F)}, P::Pose{{5.0F, 0.0F, 0.0F}, {}});
    REQUIRE_FALSE(lines.empty());
    for (const PC::WorldLine& line : lines) {
        CHECK_MESSAGE(FromSegment(line.a, {5.0F, -1.0F, 0.0F}, {5.0F, 1.0F, 0.0F}) == doctest::Approx(0.5F).epsilon(0.001), "[pvp-outline-posed]");
    }
}

TEST_CASE("client: outlines: a line is cut at the camera's near and far planes; one wholly past either is not placed") {
    const auto before = Place({{-1.0F, 0.0F, 10.0F}, {1.0F, 0.0F, 10.0F}});
    REQUIRE(before.has_value());
    // A metre aside at ten metres, by the field of view, on a HUD 720 units high.
    const float aside = 0.1F / std::tan(0.6F) * 360.0F;
    CHECK_MESSAGE(before->first.x == doctest::Approx(-aside).epsilon(0.001), "[pvp-outline-place]");
    CHECK_MESSAGE(before->second.x == doctest::Approx(aside).epsilon(0.001), "[pvp-outline-place]");
    const auto above = Place({{0.0F, 0.0F, 10.0F}, {0.0F, 1.0F, 10.0F}});
    REQUIRE(above.has_value());
    CHECK_MESSAGE(above->second.y == doctest::Approx(aside).epsilon(0.001), "[pvp-outline-place] y up");
    CHECK_MESSAGE(!Place({{-1.0F, 0.0F, -10.0F}, {1.0F, 0.0F, -1.0F}}).has_value(), "[pvp-outline-behind]");
    // From before the camera to behind it, a metre to the right: its far end where that point is alone, the other off
    // the right of the picture (not mirrored to the left).
    for (const bool turned : {false, true}) {
        const Math::Vec3 ahead{1.0F, 0.0F, 10.0F};
        const Math::Vec3 behind{1.0F, 0.0F, -10.0F};
        const auto cut = Place(turned ? PC::WorldLine{behind, ahead} : PC::WorldLine{ahead, behind});
        REQUIRE_MESSAGE(cut.has_value(), "[pvp-outline-cut]");
        const Math::Vec2 seen = turned ? cut->second : cut->first;
        const Math::Vec2 off = turned ? cut->first : cut->second;
        CHECK_MESSAGE(seen.x == doctest::Approx(before->second.x), "[pvp-outline-cut]");
        CHECK_MESSAGE(off.x > 640.0F, "[pvp-outline-cut] " << off.x);
    }
    // To past the far plane (150 m): cut there, not dropped.
    CHECK_MESSAGE(!Place({{0.0F, 0.0F, 200.0F}, {1.0F, 0.0F, 300.0F}}).has_value(), "[pvp-outline-far]");
    const auto distant = Place({{1.0F, 0.0F, 10.0F}, {1.0F, 0.0F, 1000.0F}});
    REQUIRE_MESSAGE(distant.has_value(), "[pvp-outline-far]");
    CHECK_MESSAGE(distant->second.x == doctest::Approx(aside * 10.0F / 150.0F).epsilon(0.001), "[pvp-outline-far]");
}
