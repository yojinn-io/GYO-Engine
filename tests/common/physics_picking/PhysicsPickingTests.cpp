// physics_picking (docs/architecture/target/v2/picking.zh-Hant.md, section backends; picking P5/P6 declaration section
// 4.4): which colliders a 3D camera's ray hits, their hit data, a query error, and the events through StepPicking. A
// Game World of the backend support with physics_3d and physics_picking; the camera is a 3D camera at the origin
// looking along +Z over a 200 x 100 target (the pointer at (100, 50) is on its axis). An exact ray is the author's
// (PointerRays::Set), from the near plane (z 0.1). Tags "[ppk-...]" are the mutants' expectations (mutations.json).
#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "engine/math/geometry/Aabb.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Physics3dModule.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/physics_picking/PhysicsPickingModule.hpp"

#include "PickingBackendSupport.hpp"

namespace {

using namespace GYO::Test::PickingBackend;
namespace P3 = GYO::Engine::Physics3d;

constexpr K::EntityId kCamera = 1;
constexpr float kNear = 0.1F; // PerspectiveProjection's default near plane
const M::Vec2 kCentre{100.0F, 50.0F};

std::vector<Unit> PhysicsUnits() {
    return {UnitOf<P3::Physics3dModule>("physics_3d", {"transform"}),
            UnitOf<GYO::Engine::PhysicsPicking::PhysicsPickingModule>(
                "physics_picking", {"world_picking", "physics_3d", "camera", "transform"})};
}

// The 3D camera, drawn once so that its derived values are there.
void Camera3d(BackendWorld& world) {
    world.Target(200, 100);
    world.AddCamera(kCamera, C::Projection{C::PerspectiveProjection{}}, false, At({0.0F, 0.0F, 0.0F}));
    world.Frame();
}

void AddCollider(BackendWorld& world, const K::EntityId id, P3::Shape shape, const M::Vec3 at,
                 const M::Vec3 scale = {1.0F, 1.0F, 1.0F}) {
    world.World().Insert(id, P3::Collider{std::move(shape)});
    world.Place(id, At(at, {}, scale));
}

// The author's ray along the camera's axis, from its near plane.
M::Ray Forward(const float x = 0.0F, const float y = 0.0F) { return M::Ray{{x, y, kNear}, {0.0F, 0.0F, 1.0F}}; }

// The entities the ray hits this frame, in the order reported.
std::vector<K::EntityId> HitBy(BackendWorld& world, const M::Ray& ray, const K::EntityId camera = kCamera) {
    BackendWorld::Ray(camera, ray);
    world.Frame();
    std::vector<K::EntityId> out;
    if (const std::optional<P::PointerHits> hits = world.HitsOf(camera)) {
        for (const auto& [entity, hit] : hits->picks) out.push_back(entity);
    }
    return out;
}

using Ids = std::vector<K::EntityId>;

} // namespace

TEST_CASE("physics_picking: every collider on the ray is reported; the nearest is hovered unless it lets the ray on") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    AddCollider(world, 11, P3::Ball{1.0F}, {0.0F, 0.0F, 10.0F});
    AddCollider(world, 10, P3::Ball{1.0F}, {0.0F, 0.0F, 5.0F});
    world.Move(kCentre);
    world.Frame();
    const std::optional<P::PointerHits> hits = world.HitsOf(kCamera);
    REQUIRE(hits.has_value());
    REQUIRE_MESSAGE(hits->picks.size() == 2, "[ppk-all-hits]");
    CHECK((hits->order == P::PickOrder{0, 0, 0}));
    CHECK(world.Hovered() == Ids{10});
    world.World().Insert(10, P::Pickable{.blocksLower = false, .hoverable = true});
    world.Frame();
    CHECK_MESSAGE(world.Hovered() == (Ids{10, 11}), "[ppk-all-hits] the one behind is reported too");
}

TEST_CASE("physics_picking: a collider behind the camera, or off the ray, is not hit") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    AddCollider(world, 20, P3::Ball{1.0F}, {0.0F, 0.0F, -5.0F});
    AddCollider(world, 21, P3::Ball{1.0F}, {5.0F, 0.0F, 5.0F});
    CHECK(HitBy(world, Forward()).empty());
}

TEST_CASE("physics_picking: only a 3D camera's rays hit colliders") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    world.AddCamera(2, C::Projection{C::OrthographicProjection::Default2d()}, true, At({0.0F, 0.0F, 0.0F}));
    world.Frame();
    AddCollider(world, 30, P3::Ball{1.0F}, {0.0F, 0.0F, 5.0F});
    CHECK_MESSAGE(HitBy(world, Forward(), 2).empty(), "[ppk-3d-camera] a 2D camera's ray");
    CHECK(HitBy(world, Forward()) == Ids{30});
}

TEST_CASE("physics_picking: a hit's depth is from the near plane; its position and normal in the world") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    AddCollider(world, 40, P3::Ball{1.0F}, {0.0F, 0.0F, 5.0F});
    BackendWorld::Ray(kCamera, Forward());
    world.Frame();
    const std::optional<P::PointerHits> hits = world.HitsOf(kCamera);
    REQUIRE(hits.has_value());
    const P::HitData& hit = hits->picks.front().second;
    CHECK(hit.camera == kCamera);
    CHECK_MESSAGE(hit.depth == doctest::Approx(4.0F - kNear), "[ppk-depth] along the ray from the near plane");
    REQUIRE(hit.position.has_value());
    CHECK(hit.position->z == doctest::Approx(4.0F));
    REQUIRE(hit.normal.has_value());
    CHECK(hit.normal->z == doctest::Approx(-1.0F));
}

TEST_CASE("physics_picking: a collider with a scale other than 1 makes the System fail once a ray is cast") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    AddCollider(world, 50, P3::Ball{1.0F}, {0.0F, 50.0F, 5.0F}, {2.0F, 2.0F, 2.0F});
    world.Frame(); // no pointer, no ray: nothing is asked
    world.Move(kCentre);
    const std::string error = world.FailedFrame();
    CHECK_MESSAGE(error.find("physics_picking") != std::string::npos, "[ppk-error] " << error);
    CHECK(error.find("entity 50") != std::string::npos);
}

TEST_CASE("physics_picking: a collider with a parent is not in the query; a BoxSet is one hit") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    world.Place(60, At({0.0F, 0.0F, 0.0F}));
    AddCollider(world, 61, P3::Ball{1.0F}, {0.0F, 0.0F, 5.0F});
    world.World().Insert(61, K::ChildOf{60});
    CHECK(HitBy(world, Forward()).empty());
    const std::vector<M::Aabb> boxes{{{-1.0F, -1.0F, 8.0F}, {1.0F, 1.0F, 9.0F}}, {{-1.0F, -1.0F, 11.0F}, {1.0F, 1.0F, 12.0F}}};
    auto set = P3::BoxSet::Build(boxes);
    REQUIRE(set.has_value());
    AddCollider(world, 62, std::move(*set), {0.0F, 0.0F, 0.0F});
    BackendWorld::Ray(kCamera, Forward());
    world.Frame();
    const std::optional<P::PointerHits> hits = world.HitsOf(kCamera);
    REQUIRE(hits.has_value());
    REQUIRE(hits->picks.size() == 1);
    CHECK(hits->picks[0].first == 62);
    CHECK(hits->picks[0].second.depth == doctest::Approx(8.0F - kNear));
}

TEST_CASE("physics_picking: a camera inside a collider hits it at depth 0; Pickable lets the ray past it") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    AddCollider(world, 70, P3::Capsule{{0.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, 0.5F}, {0.0F, 0.0F, 0.0F});
    AddCollider(world, 71, P3::Ball{1.0F}, {0.0F, 0.0F, 5.0F});
    world.Move(kCentre);
    world.Frame();
    const std::optional<P::PointerHits> hits = world.HitsOf(kCamera);
    REQUIRE(hits.has_value());
    REQUIRE(hits->picks.size() == 2);
    CHECK(hits->picks[0].first == 70);
    CHECK(hits->picks[0].second.depth == 0.0F);
    CHECK(world.Hovered() == Ids{70});
    world.World().Insert(70, P::Pickable{.blocksLower = false, .hoverable = false});
    world.Frame();
    CHECK(world.Hovered() == Ids{71});
}

TEST_CASE("physics_picking: a collider past the camera's far plane is still hit (the ray has no length)") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    AddCollider(world, 80, P3::Ball{1.0F}, {0.0F, 0.0F, 5000.0F});
    CHECK(HitBy(world, Forward()) == Ids{80});
}

TEST_CASE("physics_picking: a UI over the same camera (layer 1) blocks the colliders unless it lets them through") {
    BackendWorld world(PhysicsUnits());
    Camera3d(world);
    AddCollider(world, 90, P3::Ball{1.0F}, {0.0F, 0.0F, 5.0F});
    pending.otherHits.push_back(P::PointerHits{
        .pointer = P::kMousePointer, .order = {0, 1, 0}, .picks = {{91, P::HitData{.camera = kCamera, .depth = 0.0F, .position = {}, .normal = {}}}}});
    world.Move(kCentre);
    world.Frame();
    CHECK(world.Hovered() == Ids{91});
    world.World().Insert(91, P::Pickable{.blocksLower = false, .hoverable = false});
    world.Frame();
    CHECK(world.Hovered() == Ids{90});
}
