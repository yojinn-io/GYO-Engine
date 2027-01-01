// The overhead labels' placement (client/Overhead.hpp): where the anchor of a thing goes on the HUD's 2D layer, or why
// it does not show. Pure: the cameras' derived values are computed here as the camera Module computes them.
#include <doctest/doctest.h>

#include "object_fps_pvp/client/Overhead.hpp"

#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/scalar/Scalar.hpp"

#include <cmath>
#include <variant>
#include <vector>

namespace {
namespace C = GYO::Engine::Camera;
namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;
using object_fps_pvp::client::OccluderBox;
using object_fps_pvp::client::Occluders;
using object_fps_pvp::client::OverheadHidden;
using object_fps_pvp::client::PlaceOverhead;

// The Client's cameras (ClientWorld.cpp): the world camera (fov 1.2, near 0.05, far 150) and the HUD camera (2D,
// 1280 x 720 units, the origin at the centre, y up), on a 1280 x 720 window.
constexpr float kFov = 1.2F;
const C::TargetSize kWindow{{1280, 720}, 1.0F};

C::ComputedCamera WorldCamera() {
    C::PerspectiveProjection perspective;
    perspective.verticalFov = kFov;
    perspective.nearClip = 0.05F;
    perspective.farClip = 150.0F;
    return C::Compute(C::Camera{}, C::Projection{perspective}, &kWindow);
}

C::ComputedCamera HudCamera() {
    C::OrthographicProjection flat = C::OrthographicProjection::Default2d();
    flat.scalingMode = C::ScalingFixed{1280.0F, 720.0F};
    return C::Compute(C::Camera{}, C::Projection{flat}, &kWindow);
}

// The world camera at eye, looking along +Z (yaw 0).
T::GlobalTransform At(const Math::Vec3 eye) {
    T::Transform t;
    t.translation = eye;
    return T::GlobalTransform{T::ToMatrix(t)};
}

const T::GlobalTransform kHudView{T::ToMatrix(T::Transform{})};

Math::Vec2 Shown(const object_fps_pvp::client::OverheadPlacement& placement) {
    REQUIRE_MESSAGE(std::holds_alternative<Math::Vec2>(placement), "shown");
    return std::get<Math::Vec2>(placement);
}

OverheadHidden Hidden(const object_fps_pvp::client::OverheadPlacement& placement) {
    REQUIRE_MESSAGE(std::holds_alternative<OverheadHidden>(placement), "hidden");
    return std::get<OverheadHidden>(placement);
}

P::BoxSet Walls(std::vector<Math::Aabb> boxes) {
    auto built = P::BoxSet::Build(boxes);
    REQUIRE(static_cast<bool>(built));
    return std::move(built).value();
}
} // namespace

TEST_CASE("client: overhead: the anchor's place on the HUD is the world camera's picture of it") {
    const C::ComputedCamera world = WorldCamera();
    const C::ComputedCamera hud = HudCamera();
    REQUIRE(world.valid);
    REQUIRE(hud.valid);
    const Math::Vec3 eye{2.0F, 1.6F, -3.0F};
    const T::GlobalTransform view = At(eye);
    const float halfHeight = std::tan(kFov / 2.0F);
    const float halfWidth = halfHeight * 1280.0F / 720.0F;
    // Straight ahead: the centre.
    const Math::Vec2 ahead = Shown(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{0.0F, 0.0F, 10.0F}, {}));
    CHECK_MESSAGE(ahead.x == doctest::Approx(0.0F).epsilon(0.01), "[pvp-overhead-place]");
    CHECK(ahead.y == doctest::Approx(0.0F).epsilon(0.01));
    // To the right (+X) by an angle: x by the field of view, y unchanged.
    const float angle = 0.3F;
    const Math::Vec2 right =
        Shown(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{10.0F * std::tan(angle), 0.0F, 10.0F}, {}));
    CHECK_MESSAGE(right.x == doctest::Approx(std::tan(angle) / halfWidth * 640.0F).epsilon(0.001), "[pvp-overhead-place-x]");
    CHECK(std::abs(right.y) < 0.01F);
    // Above: y up on the HUD (the viewport's y runs down).
    const Math::Vec2 above = Shown(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{0.0F, 1.0F, 10.0F}, {}));
    CHECK_MESSAGE(above.y == doctest::Approx(0.1F / halfHeight * 360.0F).epsilon(0.001), "[pvp-overhead-place-y]");
    CHECK(std::abs(above.x) < 0.01F);
    // Both ways, as Bevy's 2d_viewport_to_world example checks: the ray back through the anchor's viewport point meets
    // the anchor.
    const Math::Vec3 anchor = eye + Math::Vec3{-1.5F, 0.7F, 6.0F};
    const auto point = C::WorldToViewport(world, view, anchor);
    REQUIRE(static_cast<bool>(point));
    const auto ray = C::ViewportToWorld(world, view, *point);
    REQUIRE(static_cast<bool>(ray));
    const Math::Vec3 along = anchor - ray->origin;
    const Math::Vec3 direction = ray->direction * (1.0F / Math::Length(ray->direction));
    const Math::Vec3 off = along - direction * Math::Dot(along, direction);
    CHECK(Math::Length(off) < 1e-3F);
    const Math::Vec2 placed = Shown(PlaceOverhead(world, view, hud, kHudView, anchor, {}));
    CHECK(placed.x == doctest::Approx(point->x - 640.0F).epsilon(0.001));
    CHECK(placed.y == doctest::Approx(360.0F - point->y).epsilon(0.001));
}

TEST_CASE("client: overhead: behind the camera, off the picture, or behind a wall, a label does not show; far is shown") {
    const C::ComputedCamera world = WorldCamera();
    const C::ComputedCamera hud = HudCamera();
    const Math::Vec3 eye{0.0F, 1.6F, 0.0F};
    const T::GlobalTransform view = At(eye);
    CHECK_MESSAGE(Hidden(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{0.0F, 0.0F, -5.0F}, {})) == OverheadHidden::Behind,
                  "[pvp-overhead-behind]");
    CHECK(Hidden(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{0.0F, 0.0F, 0.01F}, {})) == OverheadHidden::Behind);
    CHECK_MESSAGE(Hidden(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{20.0F, 0.0F, 5.0F}, {})) ==
                      OverheadHidden::OffScreen,
                  "[pvp-overhead-offscreen]");
    CHECK(Hidden(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{0.0F, -20.0F, 5.0F}, {})) == OverheadHidden::OffScreen);
    // A wall across the way at z 4..5; the anchor at z 10.
    const P::BoxSet wall = Walls({{{-3.0F, 0.0F, 4.0F}, {3.0F, 3.0F, 5.0F}}});
    const Math::Vec3 behindWall = eye + Math::Vec3{0.0F, 0.5F, 10.0F};
    CHECK_MESSAGE(Hidden(PlaceOverhead(world, view, hud, kHudView, behindWall, Occluders{&wall, {}})) == OverheadHidden::Occluded, "[pvp-overhead-occluded]");
    // The wall moved aside: shown.
    const P::BoxSet aside = Walls({{{10.0F, 0.0F, 4.0F}, {13.0F, 3.0F, 5.0F}}});
    Shown(PlaceOverhead(world, view, hud, kHudView, behindWall, Occluders{&aside, {}}));
    // An anchor against the wall's near face is not behind it.
    Shown(PlaceOverhead(world, view, hud, kHudView, Math::Vec3{0.0F, 2.0F, 4.0F}, Occluders{&wall, {}}));
    // No distance limit: 140 m away (inside the far plane) with nothing between, shown.
    const Math::Vec2 far = Shown(PlaceOverhead(world, view, hud, kHudView, eye + Math::Vec3{0.0F, 0.0F, 140.0F}, Occluders{&aside, {}}));
    CHECK_MESSAGE(std::abs(far.x) < 0.01F, "[pvp-overhead-no-distance-limit]");
    // A camera without a picture yet (no window size): nothing to place it in.
    const C::ComputedCamera none = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, nullptr);
    CHECK(Hidden(PlaceOverhead(none, view, hud, kHudView, behindWall, {})) == OverheadHidden::NoView);
}

TEST_CASE("client: overhead: a drawn box stands between as it is drawn: turned out of the way it does not; one the thing is in does not") {
    namespace Q = GYO::Engine::Math;
    const P::Cuboid leaf{{0.5F, 1.05F, 0.05F}};
    const Math::Vec3 eye{0.0F, 1.6F, 0.0F};
    const Math::Vec3 behind{0.0F, 1.6F, 6.0F};
    // A leaf across the way at z 3 (1 m along X, turned 0): the thing behind it is hidden.
    const std::vector<OccluderBox> across{{leaf, P::Pose{{0.0F, 1.05F, 3.0F}, Q::Quaternion{}}}};
    CHECK_MESSAGE(object_fps_pvp::client::Occluded(Occluders{nullptr, across}, eye, behind), "[pvp-overhead-drawn-boxes]");
    // The same leaf turned a quarter about +Y (its picture swung open): it runs along Z beside the way, not across it.
    const std::vector<OccluderBox> swung{
        {leaf, P::Pose{{0.6F, 1.05F, 3.0F}, Q::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, 1.5707963F)}}};
    CHECK_MESSAGE(!object_fps_pvp::client::Occluded(Occluders{nullptr, swung}, eye, behind), "[pvp-overhead-drawn-pose]");
    // Half way (turned 45 degrees about its hinge at x -0.5), it still crosses the way.
    const float half = 0.7853982F;
    const Math::Vec3 hinge{-0.5F, 1.05F, 3.0F};
    const std::vector<OccluderBox> halfway{
        {leaf, P::Pose{hinge + Q::Rotate(Q::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, -half), Math::Vec3{0.5F, 0.0F, 0.0F}),
                       Q::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, -half)}}};
    CHECK(object_fps_pvp::client::Occluded(Occluders{nullptr, halfway}, eye, behind));
    // A thing inside the box (a sound from the leaf itself) is not behind it; a thing against its far face is.
    CHECK_MESSAGE(!object_fps_pvp::client::Occluded(Occluders{nullptr, across}, eye, Math::Vec3{0.0F, 1.6F, 3.0F}), "[pvp-overhead-inside-box]");
    CHECK(object_fps_pvp::client::Occluded(Occluders{nullptr, across}, eye, Math::Vec3{0.0F, 1.6F, 3.2F}));
    // Against its near face: not behind it.
    CHECK(!object_fps_pvp::client::Occluded(Occluders{nullptr, across}, eye, Math::Vec3{0.0F, 1.6F, 2.95F}));
    // The walls and the boxes both count, and PlaceOverhead asks them.
    const P::BoxSet wall = Walls({{{-3.0F, 0.0F, 4.0F}, {3.0F, 3.0F, 5.0F}}});
    CHECK(object_fps_pvp::client::Occluded(Occluders{&wall, {}}, eye, behind));
    const C::ComputedCamera world = WorldCamera();
    const C::ComputedCamera hud = HudCamera();
    CHECK_MESSAGE(Hidden(PlaceOverhead(world, At(eye), hud, kHudView, behind, Occluders{nullptr, across})) == OverheadHidden::Occluded,
                  "[pvp-overhead-drawn-boxes]");
    Shown(PlaceOverhead(world, At(eye), hud, kHudView, behind, Occluders{nullptr, swung}));
}

TEST_CASE("client: overhead: a thing's own box does not hide its label; an eye inside a box does not see it as standing between") {
    namespace Q = GYO::Engine::Math;
    const P::Cuboid big{{0.6F, 1.2F, 0.2F}};
    // A target's box (owner 7) and its label's anchor above its top; the eye low and near its narrow side, so the line
    // to the anchor runs through the box's top.
    const std::vector<OccluderBox> target{{big, P::Pose{{0.0F, 1.2F, 0.0F}, Q::Quaternion{}}, 7}};
    const Math::Vec3 eye{0.0F, 1.6F, -0.5F};
    const Math::Vec3 anchor{0.0F, 2.75F, 0.15F};
    REQUIRE(object_fps_pvp::client::Occluded(Occluders{nullptr, target}, eye, anchor));
    CHECK_MESSAGE(!object_fps_pvp::client::Occluded(Occluders{nullptr, target}, eye, anchor, 7), "[pvp-overhead-own-box]");
    CHECK(object_fps_pvp::client::Occluded(Occluders{nullptr, target}, eye, anchor, 8));
    // The eye inside a box (a door's leaf swinging past it): that box does not stand between.
    const std::vector<OccluderBox> leaf{{P::Cuboid{{0.5F, 1.05F, 0.05F}}, P::Pose{{0.0F, 1.05F, 0.0F}, Q::Quaternion{}}, 1}};
    CHECK_MESSAGE(!object_fps_pvp::client::Occluded(Occluders{nullptr, leaf}, Math::Vec3{0.0F, 1.6F, 0.0F}, Math::Vec3{0.0F, 1.6F, 5.0F}),
                  "[pvp-overhead-eye-inside]");
    CHECK(object_fps_pvp::client::Occluded(Occluders{nullptr, leaf}, Math::Vec3{0.0F, 1.6F, -1.0F}, Math::Vec3{0.0F, 1.6F, 5.0F}));
}

TEST_CASE("client: overhead: the crosshair looks from the world camera through the middle of its picture") {
    const C::ComputedCamera world = WorldCamera();
    const Math::Vec3 eye{2.0F, 1.6F, -3.0F};
    const auto ray = object_fps_pvp::client::CrosshairRay(world, At(eye));
    REQUIRE_MESSAGE(ray.has_value(), "[pvp-overhead-crosshair-ray]");
    // Straight ahead (+Z at yaw 0), a unit vector, from the eye (its near plane).
    CHECK(ray->direction.x == doctest::Approx(0.0F).epsilon(1e-4));
    CHECK(ray->direction.y == doctest::Approx(0.0F).epsilon(1e-4));
    CHECK_MESSAGE(ray->direction.z == doctest::Approx(1.0F), "[pvp-overhead-crosshair-ray] ahead");
    CHECK(Math::Distance(ray->origin, eye) < 0.1F);
    const C::ComputedCamera none = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, nullptr);
    CHECK_FALSE(object_fps_pvp::client::CrosshairRay(none, At(eye)).has_value());
}

TEST_CASE("client: overhead: props stand between as walls do, but for the one box an end is in; and the crosshair rests on them as no one's") {
    using object_fps_pvp::client::Occluded;
    // A quarter turn about +Y, 6 m ahead: what is along the group's X is along the map's -Z. Two boxes there, at z 5 and 3.
    const P::Pose pose{{0.0F, 0.0F, 6.0F}, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, 1.5707963F)};
    const std::vector<object_fps_pvp::world::PropGroup> props{{Walls({{{0.5F, 0.0F, -1.0F}, {1.5F, 3.0F, 1.0F}}, {{2.75F, 0.0F, -1.0F}, {3.25F, 3.0F, 1.0F}}}), pose}};
    const Occluders occluders{.walls = nullptr, .boxes = {}, .props = props};
    const Math::Vec3 eye{0.0F, 1.6F, 0.0F};
    CHECK_MESSAGE(Occluded(occluders, eye, {0.0F, 1.6F, 8.0F}), "[pvp-prop-occluded]");
    CHECK_MESSAGE(Occluded(occluders, eye, {0.0F, 1.6F, 4.0F}), "[pvp-prop-occluded] between the two, behind the nearer");
    CHECK_MESSAGE(!Occluded(occluders, eye, {0.0F, 1.6F, 2.0F}), "[pvp-prop-occluded] before both");
    CHECK_MESSAGE(!Occluded(occluders, eye, {4.0F, 1.6F, 8.0F}), "[pvp-prop-occluded] beside them");
    CHECK_MESSAGE(!Occluded(occluders, eye, {0.0F, 1.6F, 3.0F}), "[pvp-prop-inside] in the nearer");
    CHECK_MESSAGE(Occluded(occluders, eye, {0.0F, 1.6F, 5.0F}), "[pvp-prop-inside] in the farther, behind the nearer");
    CHECK_MESSAGE(!Occluded(occluders, {0.0F, 1.6F, 3.0F}, {0.0F, 1.6F, 5.0F}), "[pvp-prop-inside] from one into the other");
    CHECK_MESSAGE(Occluded(occluders, {0.0F, 1.6F, 3.0F}, {0.0F, 1.6F, 8.0F}), "[pvp-prop-inside] from the nearer, behind the farther");

    const Math::Ray ray{eye, {0.0F, 0.0F, 1.0F}};
    const auto body = [](const float z) {
        return std::vector<object_fps_pvp::client::AimShape>{{{.a = {0.0F, 1.0F, z}, .b = {0.0F, 1.7F, z}, .radius = 0.25F}, 7}};
    };
    CHECK_MESSAGE(object_fps_pvp::client::AimedAt(ray, 150.0F, occluders, body(8.0F)) == 0, "[pvp-prop-aim] behind them");
    CHECK_MESSAGE(object_fps_pvp::client::AimedAt(ray, 150.0F, occluders, body(2.0F)) == 7, "[pvp-prop-aim] before them");
}

TEST_CASE("client: overhead: the crosshair rests on the nearest of the walls, the scene's boxes and the bodies") {
    using object_fps_pvp::client::AimedAt;
    using object_fps_pvp::client::AimShape;
    const Math::Ray ray{{0.0F, 1.6F, 0.0F}, {0.0F, 0.0F, 1.0F}};
    // A standing body 10 m ahead (a capsule from the hips to the neck), whose id is 7.
    const std::vector<AimShape> one{AimShape{{.a = {0.0F, 1.0F, 10.0F}, .b = {0.0F, 1.7F, 10.0F}, .radius = 0.25F}, 7}};
    CHECK_MESSAGE(AimedAt(ray, 150.0F, {}, one) == 7, "[pvp-overhead-aim-body] on the body");
    // A hit shape that is a box, which reaches wider than a capsule of its ends would.
    const std::vector<AimShape> square{AimShape{{.a = {0.4F, 1.6F, 10.0F}, .b = {0.4F, 1.6F, 10.0F}, .box = object_fps_pvp::character::HitShape::Box{{0.5F, 0.5F, 0.5F}, {}}}, 7}};
    CHECK_MESSAGE(AimedAt(ray, 150.0F, {}, square) == 7, "[lt-aim-box]");
    // Beside it: nothing.
    const std::vector<AimShape> beside{AimShape{{.a = {0.6F, 1.0F, 10.0F}, .b = {0.6F, 1.7F, 10.0F}, .radius = 0.25F}, 7}};
    CHECK_MESSAGE(AimedAt(ray, 150.0F, {}, beside) == 0, "[pvp-overhead-aim-miss]");
    // Beyond the range: nothing.
    CHECK(AimedAt(ray, 5.0F, {}, one) == 0);
    // A wall in front hides it: no one is aimed at.
    const P::BoxSet wall = Walls({Math::Aabb{{-2.0F, 0.0F, 5.0F}, {2.0F, 3.0F, 5.5F}}});
    CHECK_MESSAGE(AimedAt(ray, 150.0F, Occluders{&wall, {}}, one) == 0, "[pvp-overhead-aim-wall]");
    // A scene box whose face is the wall's face (both met at exactly 5 m): the wall.
    const std::vector<OccluderBox> flush{OccluderBox{P::Cuboid{{0.5F, 1.0F, 0.25F}}, P::Pose{{0.0F, 1.0F, 5.25F}, {}}, 103}};
    CHECK_MESSAGE(AimedAt(ray, 150.0F, Occluders{&wall, flush}, {}) == 0, "[pvp-overhead-aim-tie] at one distance the wall");
    // The wall behind it does not.
    const P::BoxSet far = Walls({Math::Aabb{{-2.0F, 0.0F, 20.0F}, {2.0F, 3.0F, 20.5F}}});
    CHECK(AimedAt(ray, 150.0F, Occluders{&far, {}}, one) == 7);
    // Two bodies one behind the other: the one in front.
    const std::vector<AimShape> two{AimShape{{.a = {0.0F, 1.0F, 20.0F}, .b = {0.0F, 1.7F, 20.0F}, .radius = 0.25F}, 8},
                                    AimShape{{.a = {0.0F, 1.0F, 10.0F}, .b = {0.0F, 1.7F, 10.0F}, .radius = 0.25F}, 7}};
    CHECK_MESSAGE(AimedAt(ray, 150.0F, {}, two) == 7, "[pvp-overhead-aim-front]");
    // A scene box (a target, a door) is aimed at as its owner, and hides what is behind it.
    const std::vector<OccluderBox> box{OccluderBox{P::Cuboid{{0.5F, 1.0F, 0.2F}}, P::Pose{{0.0F, 1.0F, 6.0F}, {}}, 103}};
    CHECK_MESSAGE(AimedAt(ray, 150.0F, Occluders{nullptr, box}, one) == 103, "[pvp-overhead-aim-box]");
    CHECK(AimedAt(ray, 150.0F, Occluders{nullptr, box}, {}) == 103);
}
