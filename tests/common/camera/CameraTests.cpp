// The camera Module (docs/architecture/target/v2/transform-camera-declaration.zh-Hant.md, section 6.1, C-1 to
// C-5; Design Invariants CM-1 to CM-5 in docs/architecture/target/v2/camera.zh-Hant.md). Synthetic units only (no
// product). The expected projections are built with the Math functions the declaration names, from the arguments
// the Bevy formulas give, so a case checks which arguments the camera passes.
// Each CHECK carries a tag in brackets ("[cm-...]"): the mutants expect it
// (docs/architecture/target/v2/scripts/camera_mutations.json).
#include <doctest/doctest.h>

#include <bit>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Plane.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"

namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace T = GYO::Engine::Transform;

namespace {

bool SameMatrix(const M::Matrix4& a, const M::Matrix4& b) {
    for (std::size_t i = 0; i < 16; ++i) {
        if (std::bit_cast<std::uint32_t>(a.values[i]) != std::bit_cast<std::uint32_t>(b.values[i])) return false;
    }
    return true;
}

C::TargetSize Size(const int w, const int h, const float scale = 1.0F) { return {{w, h}, scale}; }

C::Projection Ortho(C::ScalingMode mode = C::ScalingWindowSize{}, M::Vec2 origin = {0.5F, 0.5F}, float scale = 1.0F) {
    C::OrthographicProjection o = C::OrthographicProjection::Default2d();
    o.scalingMode = mode;
    o.viewportOrigin = origin;
    o.scale = scale;
    return C::Projection{o};
}

M::Matrix4 ExpectedOrtho(float left, float right, float bottom, float top) {
    return M::MakeOrthographic(left, right, bottom, top, 1000.0F, -1000.0F);
}

T::GlobalTransform At(const M::Vec3 position) {
    T::Transform t;
    t.translation = position;
    return T::GlobalTransform{T::ToMatrix(t)};
}

bool Near(const float a, const float b, const float tolerance = 1e-3F) { return std::fabs(a - b) <= tolerance; }

// ---- A Product with the camera Module.
O::RegisterRow ModuleRow(std::string name, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = false;
    row.defaultOn = true;
    row.depends = std::move(depends);
    return row;
}
class ProbeModule final : public O::Module {
public:
    explicit ProbeModule(std::function<void(O::WorldSetup&)> build) : build_(std::move(build)) {}
    void Build(O::WorldSetup& setup) override { build_(setup); }

private:
    std::function<void(O::WorldSetup&)> build_;
};
// With a probe: a unit registered before camera (only a declared order puts its Systems after camera's).
O::RegisteredUnits Units(std::function<void(O::WorldSetup&)> probe = {}) {
    O::RegisteredUnits units;
    if (probe) {
        units.rows.push_back(ModuleRow("probe"));
        units.modules.push_back({"probe", std::make_unique<ProbeModule>(std::move(probe))});
    }
    units.rows.push_back(ModuleRow("entity_ids"));
    units.modules.push_back({"entity_ids", std::make_unique<GYO::Engine::EntityIds::EntityIdsModule>()});
    units.rows.push_back(ModuleRow("transform"));
    units.modules.push_back({"transform", std::make_unique<T::TransformModule>()});
    units.rows.push_back(ModuleRow("camera", {"transform"}));
    units.modules.push_back({"camera", std::make_unique<C::CameraModule>()});
    return units;
}
K::SystemOptions In(std::string name, std::string schedule, std::string stage) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::move(schedule);
    m.stage = std::move(stage);
    o.mounts.push_back(std::move(m));
    return o;
}
std::unique_ptr<O::Product> Make(std::function<void(O::WorldSetup&)> build, std::function<void(O::WorldSetup&)> probe = {},
                                 const std::string& tag = {}) {
    O::ProductDescription d;
    d.name = "game";
    O::WorldDescription w;
    w.name = "Main";
    w.build = std::move(build);
    d.worlds.push_back(std::move(w));
    auto built = O::Product::Build(std::move(d), Units(std::move(probe)));
    REQUIRE_MESSAGE(static_cast<bool>(built), tag << (built ? std::string() : built.error().detail));
    return std::move(*built);
}
K::World& WorldOf(O::Product& p) { return p.World("Main").GetWorld(); }
void Frames(O::Product& p, int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

K::SystemResult Spawn2d(K::Spawn<K::Bundle<C::Camera2d, T::Transform>> spawn, K::Local<int> done) {
    if (*done != 0) return {};
    *done = 1;
    auto id = spawn.New(C::Camera2d{}, T::Transform{});
    if (!id) return ::GYO::Engine::Base::Err(std::move(id).error());
    return {};
}
K::SystemResult Spawn3d(K::Spawn<K::Bundle<C::Camera3d, T::Transform>> spawn, K::Local<int> done) {
    if (*done != 0) return {};
    *done = 1;
    auto id = spawn.New(C::Camera3d{}, T::Transform{});
    if (!id) return ::GYO::Engine::Base::Err(std::move(id).error());
    return {};
}
std::vector<int>& Changes() {
    static std::vector<int> changes;
    return changes;
}
K::SystemResult CountChanged(K::Query<K::Read<C::ComputedCamera>, K::Changed<C::ComputedCamera>> changed) {
    Changes().push_back(static_cast<int>(changed.Count()));
    return {};
}

} // namespace

// ---- C-1: the initial values

TEST_CASE("camera: Camera2d brings Camera, the main target, the 2D orthographic Projection and ComputedCamera") {
    auto p = Make([](O::WorldSetup& s) { s.Registrar().AddSystem<&Spawn2d>(In("Spawn2d", "Main", "Update")); });
    Frames(*p);
    const std::vector<K::EntityId> ids = WorldOf(*p).Keys<C::Camera2d>();
    REQUIRE(ids.size() == 1);
    K::World& w = WorldOf(*p);
    CHECK_MESSAGE(w.Get<C::Camera>(ids[0]) != nullptr, "[cm-camera-chain] no Camera");
    REQUIRE_MESSAGE(w.Get<C::CameraTarget>(ids[0]) != nullptr, "[cm-camera-chain] no CameraTarget");
    CHECK(w.Get<C::CameraTarget>(ids[0])->id == 0);
    REQUIRE(w.Get<C::Projection>(ids[0]) != nullptr);
    const auto* ortho = std::get_if<C::OrthographicProjection>(w.Get<C::Projection>(ids[0]));
    REQUIRE_MESSAGE(ortho != nullptr, "[cm-camera2d-ortho] Camera2d brought a perspective Projection");
    CHECK_MESSAGE((ortho->nearClip == 1000.0F && ortho->farClip == -1000.0F), "[cm-camera2d-ortho] near and far are not swapped");
    REQUIRE_MESSAGE(w.Get<C::ComputedCamera>(ids[0]) != nullptr, "[cm-camera-chain] no ComputedCamera");
    CHECK(!w.Get<C::ComputedCamera>(ids[0])->valid);
    CHECK(w.Get<T::GlobalTransform>(ids[0]) != nullptr);
}

TEST_CASE("camera: Camera3d brings the perspective Projection") {
    auto p = Make([](O::WorldSetup& s) { s.Registrar().AddSystem<&Spawn3d>(In("Spawn3d", "Main", "Update")); });
    Frames(*p);
    const std::vector<K::EntityId> ids = WorldOf(*p).Keys<C::Camera3d>();
    REQUIRE(ids.size() == 1);
    REQUIRE(WorldOf(*p).Get<C::Projection>(ids[0]) != nullptr);
    CHECK_MESSAGE(std::holds_alternative<C::PerspectiveProjection>(*WorldOf(*p).Get<C::Projection>(ids[0])),
                  "[cm-camera3d-perspective]");
}

// ---- C-2, C-4: UpdateCameras

TEST_CASE("camera: without a target size the camera is not valid; once the size is set UpdateCameras computes it, and writes only changes") {
    Changes().clear();
    auto p = Make([](O::WorldSetup& s) {
        s.Registrar().AddSystem<&Spawn3d>(In("Spawn3d", "Main", "Update"));
        s.Registrar().AddSystem<&CountChanged>(In("CountChanged", "Main", "Last"));
    });
    Frames(*p, 3);  // spawned at the end of frame 1; frame 2 sees it added; frame 3 nothing
    const K::EntityId id = WorldOf(*p).Keys<C::Camera3d>().at(0);
    CHECK_MESSAGE(!WorldOf(*p).Get<C::ComputedCamera>(id)->valid, "[cm-valid-without-size] valid without a target size");
    WorldOf(*p).ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, Size(1920, 1080));
    Frames(*p, 2);
    const C::ComputedCamera& computed = *WorldOf(*p).Get<C::ComputedCamera>(id);
    CHECK(computed.valid);
    CHECK_MESSAGE(SameMatrix(computed.clipFromView, M::MakePerspective(M::Pi / 4.0F, 1920.0F / 1080.0F, 0.1F, 1000.0F)),
                  "[cm-perspective-aspect]");
    REQUIRE(Changes().size() == 5);
    CHECK_MESSAGE(Changes()[2] == 0, "[cm-writes-when-equal] an unchanged frame wrote ComputedCamera");
    CHECK(Changes()[3] == 1);
    CHECK_MESSAGE(Changes()[4] == 0, "[cm-writes-when-equal] an unchanged frame wrote ComputedCamera");
    // The window is resized: the next UpdateCameras writes the new values.
    WorldOf(*p).ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, Size(1000, 1000));
    Frames(*p);
    CHECK_MESSAGE((Changes().back() == 1 &&
                   SameMatrix(WorldOf(*p).Get<C::ComputedCamera>(id)->clipFromView, M::MakePerspective(M::Pi / 4.0F, 1.0F, 0.1F, 1000.0F))),
                  "[cm-recompute] a resize did not reach ComputedCamera");
}

TEST_CASE("camera: the orthographic area follows Bevy's ScalingMode, origin and scale on the logical size") {
    const C::Camera camera;
    const C::TargetSize hiDpi = Size(1600, 900, 2.0F);  // logical 800 x 450
    CHECK_MESSAGE(SameMatrix(C::Compute(camera, Ortho(), &hiDpi).clipFromView, ExpectedOrtho(-400, 400, -225, 225)),
                  "[cm-windowsize-logical] WindowSize does not use the logical size");
    CHECK_MESSAGE(SameMatrix(C::Compute(camera, Ortho(C::ScalingFixed{1280, 720}), &hiDpi).clipFromView,
                             ExpectedOrtho(-640, 640, -360, 360)),
                  "[cm-fixed] Fixed follows the target");
    CHECK_MESSAGE(SameMatrix(C::Compute(camera, Ortho(C::ScalingWindowSize{}, {0.0F, 1.0F}), &hiDpi).clipFromView,
                             ExpectedOrtho(0, 800, -450, 0)),
                  "[cm-origin] viewportOrigin (0, 1)");
    CHECK_MESSAGE(SameMatrix(C::Compute(camera, Ortho(C::ScalingWindowSize{}, {0.5F, 0.5F}, 2.0F), &hiDpi).clipFromView,
                             ExpectedOrtho(-800, 800, -450, 450)),
                  "[cm-scale] scale 2");
}

TEST_CASE("camera: each camera uses the size of its own target") {
    Changes().clear();
    auto p = Make([](O::WorldSetup&) {});
    K::World& w = WorldOf(*p);
    w.Insert(1, C::Camera{});
    w.Insert(1, C::CameraTarget{0});
    w.Insert(1, C::Projection{C::PerspectiveProjection{}});
    w.Insert(1, C::ComputedCamera{});
    w.Insert(1, C::CameraView{});
    w.Insert(2, C::Camera{});
    w.Insert(2, C::CameraTarget{1});
    w.Insert(2, C::Projection{C::PerspectiveProjection{}});
    w.Insert(2, C::ComputedCamera{});
    w.Insert(2, C::CameraView{});
    w.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, Size(800, 600));
    w.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{1}, Size(400, 400));
    Frames(*p);
    CHECK_MESSAGE(SameMatrix(w.Get<C::ComputedCamera>(2)->clipFromView, M::MakePerspective(M::Pi / 4.0F, 1.0F, 0.1F, 1000.0F)),
                  "[cm-target-own] the camera of target 1 used another target's size");
    CHECK(w.Get<C::ComputedCamera>(2)->targetPhysicalSize.x == 400);
    CHECK(w.Get<C::ComputedCamera>(1)->targetPhysicalSize.x == 800);
}

// ---- C-3: the viewport

TEST_CASE("camera: a viewport sets the aspect and is clamped into the target") {
    C::Camera camera;
    camera.viewport = C::Viewport{{100, 50}, {800, 600}};
    const C::TargetSize size = Size(1920, 1080);
    const C::ComputedCamera inside = C::Compute(camera, C::Projection{C::PerspectiveProjection{}}, &size);
    CHECK_MESSAGE(SameMatrix(inside.clipFromView, M::MakePerspective(M::Pi / 4.0F, 800.0F / 600.0F, 0.1F, 1000.0F)),
                  "[cm-viewport-aspect] the aspect is not the viewport's");
    camera.viewport = C::Viewport{{1800, 1000}, {400, 400}};
    const C::ComputedCamera clamped = C::Compute(camera, C::Projection{C::PerspectiveProjection{}}, &size);
    CHECK_MESSAGE((clamped.viewport.size.x == 120 && clamped.viewport.size.y == 80), "[cm-viewport-clamp] "
                      << clamped.viewport.size.x << " x " << clamped.viewport.size.y);
    camera.viewport = C::Viewport{{-10, 0}, {100, 100}};
    const C::ComputedCamera negative = C::Compute(camera, C::Projection{C::PerspectiveProjection{}}, &size);
    CHECK_MESSAGE((negative.viewport.position.x == 0 && negative.viewport.size.x == 100), "[cm-viewport-clamp] negative position");
    camera.viewport = C::Viewport{{2000, 0}, {100, 100}};
    const C::ComputedCamera outside = C::Compute(camera, C::Projection{C::PerspectiveProjection{}}, &size);
    CHECK_MESSAGE((outside.viewport.position.x == 1919 && outside.viewport.size.x == 1), "[cm-viewport-clamp] outside "
                      << outside.viewport.position.x << " " << outside.viewport.size.x);
    camera.viewport = C::Viewport{{0, 0}, {0, 100}};
    CHECK(!C::Compute(camera, C::Projection{C::PerspectiveProjection{}}, &size).valid);
    // A minimized window (0 x 0) and a scale factor that is not positive leave the camera not valid.
    camera.viewport = C::Viewport{{10, 10}, {100, 100}};
    const C::TargetSize minimized = Size(0, 0);
    CHECK_MESSAGE(!C::Compute(camera, C::Projection{C::PerspectiveProjection{}}, &minimized).valid, "[cm-zero-target] valid in a 0 x 0 target");
    const C::TargetSize noScale = Size(1920, 1080, 0.0F);
    CHECK_MESSAGE(!C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &noScale).valid, "[cm-zero-scale] valid with scale factor 0");
}

// ---- C-5: the conversions

TEST_CASE("camera: ViewportToWorld2d maps the corners of a Fixed 1280 x 720 camera in a 2560 x 1440 window") {
    const C::TargetSize size = Size(2560, 1440);
    const C::ComputedCamera computed = C::Compute(C::Camera{}, Ortho(C::ScalingFixed{1280, 720}), &size);
    auto bottomRight = C::ViewportToWorld2d(computed, At({}), {2560.0F, 1440.0F});
    REQUIRE(static_cast<bool>(bottomRight));
    CHECK_MESSAGE((Near(bottomRight->x, 640.0F) && Near(bottomRight->y, -360.0F)), "[cm-to-world-2d] " << bottomRight->x << ", " << bottomRight->y);
    auto topLeft = C::ViewportToWorld2d(computed, At({}), {0.0F, 0.0F});
    REQUIRE(static_cast<bool>(topLeft));
    CHECK_MESSAGE((Near(topLeft->x, -640.0F) && Near(topLeft->y, 360.0F)), "[cm-to-world-2d-y] " << topLeft->x << ", " << topLeft->y);
    auto moved = C::ViewportToWorld2d(computed, At({100.0F, 20.0F, 0.0F}), {1280.0F, 720.0F});
    REQUIRE(static_cast<bool>(moved));
    CHECK((Near(moved->x, 100.0F) && Near(moved->y, 20.0F)));
}

TEST_CASE("camera: with a letterbox viewport the window position includes the viewport's offset (as Bevy)") {
    C::Camera camera;
    camera.viewport = C::Viewport{{0, 80}, {2560, 1440}};
    const C::TargetSize size = Size(2560, 1600);
    const C::ComputedCamera computed = C::Compute(camera, Ortho(C::ScalingFixed{1280, 720}), &size);
    auto corner = C::ViewportToWorld2d(computed, At({}), {2560.0F, 1520.0F});
    REQUIRE(static_cast<bool>(corner));
    CHECK_MESSAGE((Near(corner->x, 640.0F) && Near(corner->y, -360.0F)), "[cm-viewport-offset] " << corner->x << ", " << corner->y);
    auto back = C::WorldToViewport(computed, At({}), {-640.0F, 360.0F, 0.0F});
    REQUIRE(static_cast<bool>(back));
    CHECK_MESSAGE((Near(back->x, 0.0F) && Near(back->y, 80.0F)), "[cm-viewport-offset] back " << back->x << ", " << back->y);
}

TEST_CASE("camera: Letterbox cuts the viewport to its aspect, centred, and the conversions follow it") {
    const C::Letterbox box{1280.0F, 720.0F};
    // A 2560 x 1600 window (16:10): bars of 80 pixels above and below.
    const C::TargetSize tall = Size(2560, 1600);
    const C::ComputedCamera computed = C::Compute(C::Camera{}, Ortho(C::ScalingFixed{1280, 720}), &tall, &box);
    CHECK_MESSAGE((computed.valid && computed.viewport.position.x == 0 && computed.viewport.position.y == 80 &&
                   computed.viewport.size.x == 2560 && computed.viewport.size.y == 1440),
                  "[cm-letterbox-bars] " << computed.viewport.position.x << "," << computed.viewport.position.y << " "
                                         << computed.viewport.size.x << "x" << computed.viewport.size.y);
    CHECK_MESSAGE(SameMatrix(computed.clipFromView, ExpectedOrtho(-640, 640, -360, 360)), "[cm-letterbox-projection]");
    auto corner = C::ViewportToWorld2d(computed, At({}), {2560.0F, 1520.0F});
    REQUIRE(static_cast<bool>(corner));
    CHECK_MESSAGE((Near(corner->x, 640.0F) && Near(corner->y, -360.0F)), "[cm-letterbox-convert] " << corner->x << ", " << corner->y);
    // A 2001 x 720 window (wider): bars left and right, the odd pixel on the right.
    const C::TargetSize wide = Size(2001, 720);
    const C::ComputedCamera pillar = C::Compute(C::Camera{}, Ortho(C::ScalingFixed{1280, 720}), &wide, &box);
    CHECK_MESSAGE((pillar.viewport.position.x == 360 && pillar.viewport.position.y == 0 && pillar.viewport.size.x == 1280 &&
                   pillar.viewport.size.y == 720),
                  "[cm-letterbox-pillar] " << pillar.viewport.position.x << " " << pillar.viewport.size.x);
    // Inside the author's viewport, not the whole target.
    C::Camera inViewport;
    inViewport.viewport = C::Viewport{{100, 0}, {1600, 1600}};
    const C::ComputedCamera nested = C::Compute(inViewport, Ortho(C::ScalingFixed{1280, 720}), &tall, &box);
    CHECK_MESSAGE((nested.viewport.position.x == 100 && nested.viewport.position.y == 350 && nested.viewport.size.x == 1600 &&
                   nested.viewport.size.y == 900),
                  "[cm-letterbox-in-viewport] " << nested.viewport.position.y << " " << nested.viewport.size.y);
    CHECK_MESSAGE((inViewport.viewport->position.y == 0), "the author's viewport is not changed");
    const C::Letterbox broken{0.0F, 720.0F};
    CHECK_MESSAGE(!C::Compute(C::Camera{}, Ortho(), &tall, &broken).valid, "[cm-letterbox-invalid] a zero width must leave the camera not valid");
}

TEST_CASE("camera: UpdateCameras uses a camera's Letterbox") {
    auto p = Make([](O::WorldSetup& s) { s.Registrar().AddSystem<&Spawn2d>(In("Spawn2d", "Main", "Update")); });
    Frames(*p);
    const K::EntityId id = WorldOf(*p).Keys<C::Camera2d>().at(0);
    WorldOf(*p).Insert(id, C::Letterbox{4.0F, 3.0F});
    WorldOf(*p).ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, Size(1600, 900));
    Frames(*p);
    const C::ComputedCamera& computed = *WorldOf(*p).Get<C::ComputedCamera>(id);
    CHECK_MESSAGE((computed.viewport.position.x == 200 && computed.viewport.size.x == 1200 && computed.viewport.size.y == 900),
                  "[cm-letterbox-system] " << computed.viewport.position.x << " " << computed.viewport.size.x);
}

TEST_CASE("camera: WorldToViewport and ViewportToWorld go there and back, perspective and orthographic") {
    const C::TargetSize size = Size(1280, 720);
    {
        const C::ComputedCamera computed = C::Compute(C::Camera{}, Ortho(C::ScalingFixed{1280, 720}), &size);
        auto position = C::WorldToViewport(computed, At({}), {100.0F, 50.0F, 0.0F});
        REQUIRE(static_cast<bool>(position));
        CHECK_MESSAGE((Near(position->x, 740.0F) && Near(position->y, 310.0F)), "[cm-to-viewport] " << position->x << ", " << position->y);
    }
    {
        const C::ComputedCamera computed = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
        const T::GlobalTransform view = At({0.0F, 0.0F, -10.0F});
        const M::Vec3 world{1.0F, 2.0F, 5.0F};
        auto position = C::WorldToViewport(computed, view, world);
        REQUIRE(static_cast<bool>(position));
        auto ray = C::ViewportToWorld(computed, view, *position);
        REQUIRE(static_cast<bool>(ray));
        // The ray starts on the near plane (view z = 0.1, world z = -9.9) and passes through the point.
        CHECK_MESSAGE(Near(ray->origin.z, -9.9F), "[cm-ray-near] the ray does not start on the near plane: " << ray->origin.z);
        CHECK_MESSAGE(ray->direction.z > 0.0F, "[cm-ray-direction] the ray points back: " << ray->direction.z);
        const float t = (world.z - ray->origin.z) / ray->direction.z;
        CHECK(Near(ray->origin.x + t * ray->direction.x, world.x));
        CHECK(Near(ray->origin.y + t * ray->direction.y, world.y));
    }
}

TEST_CASE("camera: the ray of a turned camera turns with it") {
    // Turned 90 degrees about Y: forward +Z becomes +X (math.md).
    const C::TargetSize size = Size(1280, 720);
    const C::ComputedCamera computed = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
    T::Transform turned;
    turned.rotation = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, M::Pi / 2.0F);
    auto ray = C::ViewportToWorld(computed, T::GlobalTransform{T::ToMatrix(turned)}, {640.0F, 360.0F});
    REQUIRE(static_cast<bool>(ray));
    CHECK_MESSAGE((ray->direction.x > 0.0F && Near(ray->direction.z, 0.0F) && Near(ray->origin.x, 0.1F)),
                  "[cm-ray-rotated] " << ray->direction.x << " " << ray->direction.z << " origin " << ray->origin.x);
}

TEST_CASE("camera: the conversions take logical pixels on a HiDPI target") {
    const C::TargetSize size = Size(2560, 1440, 2.0F);  // logical 1280 x 720
    const C::ComputedCamera computed = C::Compute(C::Camera{}, Ortho(C::ScalingFixed{1280, 720}), &size);
    auto corner = C::ViewportToWorld2d(computed, At({}), {1280.0F, 720.0F});
    REQUIRE(static_cast<bool>(corner));
    CHECK_MESSAGE((Near(corner->x, 640.0F) && Near(corner->y, -360.0F)), "[cm-convert-logical] " << corner->x << ", " << corner->y);
}

TEST_CASE("camera: WorldToViewport adds a pillarbox viewport's x offset") {
    C::Camera camera;
    camera.viewport = C::Viewport{{160, 0}, {2240, 1260}};
    const C::TargetSize size = Size(2560, 1440);
    const C::ComputedCamera computed = C::Compute(camera, Ortho(C::ScalingFixed{1280, 720}), &size);
    auto corner = C::WorldToViewport(computed, At({}), {-640.0F, 360.0F, 0.0F});
    REQUIRE(static_cast<bool>(corner));
    CHECK_MESSAGE((Near(corner->x, 160.0F) && Near(corner->y, 0.0F)), "[cm-world-to-viewport-offset] " << corner->x << ", " << corner->y);
}

TEST_CASE("camera: the conversions report no viewport size, past the near plane and past the far plane") {
    auto none = C::WorldToViewport(C::ComputedCamera{}, At({}), {});
    REQUIRE(!none);
    CHECK(none.error().code == C::ViewportConversionFailureCode::NoViewportSize);
    auto noRay = C::ViewportToWorld(C::ComputedCamera{}, At({}), {});
    CHECK_MESSAGE((!noRay && noRay.error().code == C::ViewportConversionFailureCode::NoViewportSize), "[cm-errors] ViewportToWorld");
    auto no2d = C::ViewportToWorld2d(C::ComputedCamera{}, At({}), {});
    CHECK_MESSAGE((!no2d && no2d.error().code == C::ViewportConversionFailureCode::NoViewportSize), "[cm-errors] ViewportToWorld2d");
    const C::TargetSize size = Size(1280, 720);
    const C::ComputedCamera ortho = C::Compute(C::Camera{}, Ortho(), &size);  // near z 1000, far z -1000
    auto nearer = C::WorldToViewport(ortho, At({}), {0.0F, 0.0F, 1500.0F});
    REQUIRE(!nearer);
    CHECK_MESSAGE(nearer.error().code == C::ViewportConversionFailureCode::PastNearPlane, "[cm-past-planes] ortho near");
    auto farther = C::WorldToViewport(ortho, At({}), {0.0F, 0.0F, -1500.0F});
    REQUIRE(!farther);
    CHECK_MESSAGE(farther.error().code == C::ViewportConversionFailureCode::PastFarPlane, "[cm-past-planes] ortho far");
    const C::ComputedCamera perspective = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
    auto close = C::WorldToViewport(perspective, At({}), {0.0F, 0.0F, 0.05F});
    REQUIRE(!close);
    CHECK_MESSAGE(close.error().code == C::ViewportConversionFailureCode::PastNearPlane, "[cm-past-planes] perspective near");
    auto behind = C::WorldToViewport(perspective, At({}), {0.0F, 0.0F, -5.0F});
    REQUIRE(!behind);
    CHECK_MESSAGE(behind.error().code == C::ViewportConversionFailureCode::PastFarPlane,
                  "[cm-past-planes] a point behind a perspective camera is past the far plane (as Bevy)");
    auto nan = C::WorldToViewport(perspective, At({}), {std::nanf(""), 0.0F, 5.0F});
    CHECK_MESSAGE((!nan && nan.error().code == C::ViewportConversionFailureCode::InvalidData), "[cm-errors] a NaN point");
    T::Transform flat;
    flat.scale = {0.0F, 1.0F, 1.0F};
    auto singular = C::WorldToViewport(perspective, T::GlobalTransform{T::ToMatrix(flat)}, {0.0F, 0.0F, 5.0F});
    CHECK_MESSAGE((!singular && singular.error().code == C::ViewportConversionFailureCode::InvalidData), "[cm-errors] a GlobalTransform that is not invertible");
}

TEST_CASE("camera: CameraTargetSizes keeps one size per id, finds only that id and removes it") {
    C::CameraTargetSizes sizes;
    sizes.Set(C::CameraTarget{2}, Size(20, 20));
    sizes.Set(C::CameraTarget{0}, Size(10, 10));
    CHECK_MESSAGE(sizes.Find(C::CameraTarget{1}) == nullptr, "[cm-sizes] found an id that was never set");
    REQUIRE(sizes.Find(C::CameraTarget{0}) != nullptr);
    REQUIRE(sizes.Find(C::CameraTarget{2}) != nullptr);
    CHECK_MESSAGE(sizes.Find(C::CameraTarget{2})->physicalSize.x == 20, "[cm-sizes] the sizes are out of order");
    sizes.Set(C::CameraTarget{0}, Size(30, 30));
    CHECK_MESSAGE(sizes.Find(C::CameraTarget{0})->physicalSize.x == 30, "[cm-sizes] a second Set did not replace the size");
    sizes.Remove(C::CameraTarget{0});
    CHECK_MESSAGE(sizes.Find(C::CameraTarget{0}) == nullptr, "[cm-sizes] Remove left the size");
    CHECK(sizes.Find(C::CameraTarget{2}) != nullptr);
}

namespace {
std::vector<std::string>& Reads() {
    static std::vector<std::string> reads;
    return reads;
}
// In the probe (registered before camera): PostUpdate, after the public set.
K::SystemResult ReadAfterUpdate(K::Query<K::Read<C::ComputedCamera>> cameras) {
    cameras.ForEach([](K::EntityId, const C::ComputedCamera& c) { Reads().push_back(c.valid ? "valid" : "not valid"); });
    return {};
}
void ProbeAfterUpdate(O::WorldSetup& s) {
    K::SystemOptions o = In("ReadAfterUpdate", "Main", "PostUpdate");
    o.mounts[0].after = {C::UpdateSet{}};
    s.Registrar().AddSystem<&ReadAfterUpdate>(o);
}
void PutCamera(K::World& w) {
    w.Insert(1, C::Camera{});
    w.Insert(1, C::CameraTarget{0});
    w.Insert(1, C::Projection{C::PerspectiveProjection{}});
    w.Insert(1, C::ComputedCamera{});
    w.Insert(1, C::CameraView{});
    w.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, Size(800, 600));
}
} // namespace

TEST_CASE("camera: a System ordered after CameraUpdate in PostUpdate reads this frame's ComputedCamera") {
    Reads().clear();
    // With the System out of the set, the order to the empty set makes no edge and the read below fails.
    auto p = Make([](O::WorldSetup&) {}, &ProbeAfterUpdate, "[cm-update-set] ");
    PutCamera(WorldOf(*p));
    Frames(*p);
    CHECK_MESSAGE((Reads().size() == 1 && Reads()[0] == "valid"), "[cm-update-set] read before UpdateCameras");
}

TEST_CASE("camera: a World with the skeleton off names where UpdateCameras runs") {
    O::ProductDescription d;
    d.name = "game";
    O::WorldDescription w;
    w.name = "Main";
    w.skeleton = O::ScheduleSkeleton::Off;
    w.frame = {"Frame"};
    w.options.Set(C::CameraOptions{"Frame", "Late"});
    w.options.Set(T::TransformOptions{"Frame", "Late"});
    w.build = [](O::WorldSetup& s) {
        K::ScheduleOptions frame;
        frame.name = "Frame";
        frame.stages = {"Logic", "Late"};
        s.Registrar().Schedule(frame);
    };
    d.worlds.push_back(std::move(w));
    auto built = O::Product::Build(std::move(d), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), "[cm-options] " << (built ? std::string() : built.error().detail));
    PutCamera((*built)->World("Main").GetWorld());
    Frames(**built);
    CHECK_MESSAGE((*built)->World("Main").GetWorld().Get<C::ComputedCamera>(1)->valid, "[cm-options] UpdateCameras did not run in Late");
}

// ---- CameraView: world to clip space made once, after the propagation (render-pipeline declaration section 13, A1; CM-7)

TEST_CASE("camera: ViewOf makes viewFromWorld and clipFromWorld from the view point; one with no inverse is not valid") {
    const C::TargetSize size = Size(800, 600);
    const C::ComputedCamera computed = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
    const T::GlobalTransform view = At({3.0F, 1.0F, -5.0F});
    const C::CameraView made = C::ViewOf(computed, view);
    REQUIRE_MESSAGE(made.valid, "[cm-view-valid] a valid camera at an invertible view point");
    CHECK_MESSAGE(SameMatrix(made.viewFromWorld, *M::Inverse(view.matrix)), "[cm-view-from-world] the view point's inverse");
    CHECK_MESSAGE(SameMatrix(made.clipFromWorld, M::Multiply(computed.clipFromView, *M::Inverse(view.matrix))),
                  "[cm-clip-from-world] clipFromView times the view point's inverse");
    T::GlobalTransform flat;
    flat.matrix.values[0] = 0.0F;  // a zero scale on x: no inverse
    CHECK_MESSAGE(!C::ViewOf(computed, flat).valid, "[cm-view-singular] a view point with no inverse: not valid");
    CHECK_MESSAGE(!C::ViewOf(C::ComputedCamera{}, view).valid, "[cm-view-needs-computed] a camera that is not valid: not valid");
    // The conversions keep their own reasons: a view point with no inverse is InvalidData, not NoViewportSize.
    const auto converted = C::WorldToViewport(computed, flat, M::Vec3{0.0F, 0.0F, 1.0F});
    REQUIRE(!converted);
    CHECK_MESSAGE(converted.error().code == C::ViewportConversionFailureCode::InvalidData, "[cm-singular-invalid-data]");
}

namespace {
std::vector<int>& ViewChanges() {
    static std::vector<int> changes;
    return changes;
}
K::SystemResult CountViewChanged(K::Query<K::Read<C::CameraView>, K::Changed<C::CameraView>> changed) {
    ViewChanges().push_back(static_cast<int>(changed.Count()));
    return {};
}
} // namespace

TEST_CASE("camera: UpdateCameraViews takes this frame's GlobalTransform; a move writes CameraView, not ComputedCamera") {
    Changes().clear();
    ViewChanges().clear();
    auto p = Make([](O::WorldSetup& s) {
        s.Registrar().AddSystem<&CountChanged>(In("CountChanged", "Main", "Last"));
        s.Registrar().AddSystem<&CountViewChanged>(In("CountViewChanged", "Main", "Last"));
    });
    K::World& w = WorldOf(*p);
    w.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, Size(800, 600));
    w.Insert(1, C::Camera{});
    w.Insert(1, C::CameraTarget{});
    w.Insert(1, C::Projection{C::PerspectiveProjection{}});
    w.Insert(1, C::ComputedCamera{});
    w.Insert(1, C::CameraView{});
    w.Insert(1, T::Transform{});
    w.Insert(1, T::GlobalTransform{});
    Frames(*p, 2);
    // The host moves the camera between frames: the propagation, then UpdateCameraViews, in the next frame.
    T::Transform moved;
    moved.translation = {0.0F, 2.0F, -10.0F};
    w.Insert(1, moved);
    Frames(*p);
    const C::CameraView& view = *w.Get<C::CameraView>(1);
    CHECK_MESSAGE(SameMatrix(view.clipFromWorld, M::Multiply(w.Get<C::ComputedCamera>(1)->clipFromView, *M::Inverse(T::ToMatrix(moved)))),
                  "[cm-view-this-frame] the view point of this frame (after the propagation)");
    REQUIRE(ViewChanges().size() == 3);
    CHECK_MESSAGE(ViewChanges()[2] == 1, "[cm-view-written-when-moved] a camera that moved has its CameraView written");
    CHECK_MESSAGE(Changes()[2] == 0, "[cm-computed-not-written-when-moved] ComputedCamera does not depend on the view point");
    Frames(*p);
    CHECK_MESSAGE(ViewChanges().back() == 0, "[cm-view-written-when-equal] a camera that stays is not written again");
}

namespace {
std::vector<int>& SizeChanges() {
    static std::vector<int> changes;
    return changes;
}
// Each frame the same size; from frame 3 another one, and from frame 5 the main target's size taken away.
K::SystemResult WriteSameSize(K::ResMut<C::CameraTargetSizes> sizes, K::Local<int> frame) {
    ++*frame;
    if (*frame >= 5) {
        C::RemoveTargetSize(sizes, C::kMainTarget);
        return {};
    }
    C::WriteTargetSize(sizes, C::kMainTarget, *frame >= 3 ? Size(640, 480) : Size(800, 600));
    return {};
}
K::SystemResult ReadSizesChanged(K::Res<C::CameraTargetSizes> sizes) {
    SizeChanges().push_back(sizes.Changed() ? 1 : 0);
    return {};
}
} // namespace

TEST_CASE("camera: WriteTargetSize writes only a size that differs; RemoveTargetSize only takes one that is there") {
    SizeChanges().clear();
    auto p = Make([](O::WorldSetup& s) {
        s.Registrar().AddSystem<&WriteSameSize>(In("WriteSameSize", "Main", "Update"));
        s.Registrar().AddSystem<&ReadSizesChanged>(In("ReadSizesChanged", "Main", "Last"));
    });
    Frames(*p, 6);
    REQUIRE(SizeChanges().size() == 6);
    CHECK_MESSAGE(SizeChanges()[0] == 1, "[cm-size-first-written] the first size is written");
    CHECK_MESSAGE(SizeChanges()[1] == 0, "[cm-size-same-not-written] the same size again is not a change");
    CHECK_MESSAGE(SizeChanges()[2] == 1, "[cm-size-other-written] another size is");
    CHECK_MESSAGE((SizeChanges()[4] == 1 && WorldOf(*p).Resource<C::CameraTargetSizes>()->Find(C::kMainTarget) == nullptr),
                  "[cm-size-removed] taking the size away is a change");
    CHECK_MESSAGE(SizeChanges()[5] == 0, "[cm-size-remove-none] taking away a size that is not there is not");
}

// ---- The author's near plane (PerspectiveProjection::nearClipPlane)

namespace {

// A 90 degree camera on a 200 x 100 target, near 0.1, far 100, with this near plane.
C::ComputedCamera WithNearPlane(const std::optional<M::Plane> plane) {
    C::PerspectiveProjection projection;
    projection.verticalFov = M::Pi / 2.0F;
    projection.farClip = 100.0F;
    projection.nearClipPlane = plane;
    const C::TargetSize size = Size(200, 100);
    return C::Compute(C::Camera{}, C::Projection{projection}, &size);
}

M::Vec4 Clip(const M::Matrix4& clipFromView, const M::Vec3 p) { return M::Multiply(clipFromView, M::Vec4{p.x, p.y, p.z, 1.0F}); }

} // namespace

TEST_CASE("camera: a nearClipPlane is the near plane: depth 0 on it, clipped behind it, x and y as without it, nothing before farClip cut") {
    const C::ComputedCamera plain = WithNearPlane(std::nullopt);
    CHECK_MESSAGE(SameMatrix(plain.clipFromView, plain.ordinaryClipFromView), "[cm-near-plane-none] none: the one projection");
    // Turned to each side, a little and more, in front of the camera at 4 to 6 along +Z.
    for (const M::Vec3 normal : {M::Vec3{0.0F, 0.0F, 1.0F}, M::Vec3{0.28F, 0.0F, 0.96F}, M::Vec3{0.0F, 0.28F, 0.96F}, M::Vec3{0.48F, 0.36F, 0.8F}, M::Vec3{-0.48F, 0.36F, 0.8F},
                                 M::Vec3{0.6F, 0.0F, 0.8F}, M::Vec3{-0.6F, 0.0F, 0.8F}, M::Vec3{0.0F, 0.6F, 0.8F}, M::Vec3{0.0F, -0.6F, 0.8F}}) {
        const M::Plane plane = M::MakePlane(M::Vec3{0.0F, 0.0F, 5.0F}, normal);
        const C::ComputedCamera cut = WithNearPlane(plane);
        REQUIRE(cut.valid);
        CHECK_MESSAGE(SameMatrix(cut.ordinaryClipFromView, plain.clipFromView), "[cm-near-plane-ordinary] the projection without it is kept");
        bool onPlane = true;
        bool sides = true;
        bool sameXy = true;
        bool beforeFar = true;
        float deepest = 0.0F;
        // The view's points at 21 x 21 places of the picture (its corners among them) and depths up to farClip.
        for (int i = -10; i <= 10; ++i) {
            for (int j = -10; j <= 10; ++j) {
                const M::Vec3 along{static_cast<float>(i) * 0.2F, static_cast<float>(j) * 0.1F, 1.0F};
                const float facing = M::Dot(plane.normal, along);
                if (facing > 0.01F) {
                    const M::Vec4 at = Clip(cut.clipFromView, along * (plane.distance / facing));
                    onPlane = onPlane && std::fabs(at.z / at.w) < 1e-4F;
                }
                for (const float z : {0.5F, 2.0F, 4.0F, 7.0F, 20.0F, 60.0F, 100.0F}) {
                    const M::Vec3 p = along * z;
                    const float distance = M::SignedDistance(plane, p);
                    const M::Vec4 at = Clip(cut.clipFromView, p);
                    const M::Vec4 without = Clip(plain.clipFromView, p);
                    sameXy = sameXy && at.x == without.x && at.y == without.y && at.w == without.w;
                    if (std::fabs(distance) < 1e-3F) continue;
                    sides = sides && (at.z > 0.0F) == (distance > 0.0F);
                    if (distance <= 0.0F) continue;
                    beforeFar = beforeFar && at.z <= at.w * 1.0001F;
                    deepest = std::fmax(deepest, at.z / at.w);
                }
            }
        }
        CHECK_MESSAGE(onPlane, "[cm-near-plane-depth] depth 0 on the plane");
        CHECK_MESSAGE(sides, "[cm-near-plane-sides] in front of it kept, behind it clipped");
        CHECK_MESSAGE(sameXy, "[cm-near-plane-xy] x, y and w as without it");
        CHECK_MESSAGE(beforeFar, "[cm-near-plane-far] what is in front of it up to farClip is not cut");
        CHECK_MESSAGE(Near(deepest, 1.0F), "[cm-near-plane-far-tight] the depths reach 1: none of their range is lost");
    }
    // The point behind the plane is past the near plane for the conversions too.
    const auto hidden = C::WorldToViewport(WithNearPlane(M::MakePlane(M::Vec3{0.0F, 0.0F, 5.0F}, M::Vec3{0.0F, 0.0F, 1.0F})), At({}), {0.0F, 0.0F, 3.0F});
    REQUIRE(!static_cast<bool>(hidden));
    CHECK_MESSAGE(hidden.error().code == C::ViewportConversionFailureCode::PastNearPlane, "[cm-near-plane-conversion]");
}

TEST_CASE("camera: a nearClipPlane at nearClip changes nothing; one the eye is past is not used; one with the whole view behind it leaves the camera not valid") {
    const C::ComputedCamera plain = WithNearPlane(std::nullopt);
    const C::ComputedCamera same = WithNearPlane(M::Plane{{0.0F, 0.0F, 1.0F}, 0.1F});
    bool close = same.valid;
    for (std::size_t i = 0; i < 16; ++i) close = close && Near(same.clipFromView.values[i], plain.clipFromView.values[i], 1e-5F);
    CHECK_MESSAGE(close, "[cm-near-plane-at-near] the plane at nearClip: the ordinary projection");
    for (const float distance : {0.0F, -2.0F}) {
        const C::ComputedCamera past = WithNearPlane(M::Plane{{0.6F, 0.0F, 0.8F}, distance});
        CHECK_MESSAGE((past.valid && SameMatrix(past.clipFromView, plain.clipFromView)), "[cm-near-plane-eye-past] the eye on the plane or past it: the ordinary one");
    }
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    CHECK_MESSAGE(!WithNearPlane(M::Plane{{0.0F, 0.0F, 1.0F}, 101.0F}).valid, "[cm-near-plane-nothing-seen] beyond farClip");
    CHECK_MESSAGE(!WithNearPlane(M::Plane{{0.0F, 0.0F, -1.0F}, 1.0F}).valid, "[cm-near-plane-nothing-seen] facing away behind the eye");
    CHECK_MESSAGE((!WithNearPlane(M::Plane{{0.0F, 0.0F, 1.0F}, nan}).valid && !WithNearPlane(M::Plane{{nan, 0.0F, 1.0F}, 1.0F}).valid),
                  "[cm-near-plane-not-finite]");
    // Where one half alone is not finite and the distance also says the eye is past the plane: still not a plane to skip.
    CHECK_MESSAGE((!WithNearPlane(M::Plane{{0.0F, 0.0F, 1.0F}, -inf}).valid && !WithNearPlane(M::Plane{{nan, 0.0F, 1.0F}, -1.0F}).valid),
                  "[cm-near-plane-not-finite] past the eye");
}

TEST_CASE("camera: the conversions with a nearClipPlane: rays forward from the plane, there and back; none where the plane leaves nothing to see, nor behind the eye") {
    for (const M::Vec3 normal : {M::Vec3{0.6F, 0.0F, 0.8F}, M::Vec3{-0.48F, 0.36F, 0.8F}, M::Vec3{0.0F, 0.0F, 1.0F}}) {
        const M::Plane plane = M::MakePlane(M::Vec3{0.0F, 0.0F, 5.0F}, normal);
        const C::ComputedCamera cut = WithNearPlane(plane);
        REQUIRE(cut.valid);
        bool seen = true;
        bool forward = true;
        bool back = true;
        bool flat = true;
        for (float x = 5.0F; x < 200.0F; x += 10.0F) {
            for (float y = 5.0F; y < 100.0F; y += 10.0F) {
                // The line of sight through (x, y) at view depth 1; it meets the plane at view depth distance / facing.
                const M::Vec3 along{x / 50.0F - 2.0F, 1.0F - y / 50.0F, 1.0F};
                const float facing = M::Dot(plane.normal, along);
                const float meets = plane.distance / facing;
                if (std::fabs(facing) < 1e-3F || std::fabs(meets - 100.0F) < 1.0F) continue;
                const auto ray = C::ViewportToWorld(cut, At({}), {x, y});
                const auto point = C::ViewportToWorld2d(cut, At({}), {x, y});
                const bool open = meets > 0.0F && meets < 100.0F;
                seen = seen && static_cast<bool>(ray) == open && static_cast<bool>(point) == open &&
                       (open || (ray.error().code == C::ViewportConversionFailureCode::PastNearPlane && point.error().code == C::ViewportConversionFailureCode::PastNearPlane));
                if (!open || !ray || !point) continue;
                forward = forward && ray->direction.z > 0.0F && Near(ray->origin.z / meets, 1.0F) && Near((ray->origin.z + ray->direction.z) / 100.0F, 1.0F);
                flat = flat && point->x == ray->origin.x && point->y == ray->origin.y;
                const auto there = C::WorldToViewport(cut, At({}), ray->origin + ray->direction * 0.5F);
                back = back && static_cast<bool>(there) && Near(there->x, x, 0.05F) && Near(there->y, y, 0.05F);
            }
        }
        CHECK_MESSAGE(seen, "[cm-near-plane-ray-none] no ray where the plane is behind the eye or beyond farClip on that line, a ray elsewhere");
        CHECK_MESSAGE(forward, "[cm-near-plane-ray] from the plane to the ordinary far plane");
        CHECK_MESSAGE(flat, "[cm-near-plane-ray-2d] the point on the plane");
        CHECK_MESSAGE(back, "[cm-near-plane-ray-back] a point of the ray is back at its position");
    }
    // Behind the eye, where the slanted projection's depth is between 0 and 1.
    const auto behind = C::WorldToViewport(WithNearPlane(M::MakePlane(M::Vec3{0.0F, 0.0F, 5.0F}, M::Vec3{0.6F, 0.0F, 0.8F})), At({}), {0.0F, 0.0F, -20.0F});
    REQUIRE_MESSAGE(!static_cast<bool>(behind), "[cm-near-plane-behind-eye] a point behind the eye has no place on the picture");
    CHECK_MESSAGE(behind.error().code == C::ViewportConversionFailureCode::PastFarPlane, "[cm-near-plane-behind-eye] as without a plane");
}

TEST_CASE("camera: UpdateCameras writes ordinaryClipFromView when it alone changes") {
    auto p = Make([](O::WorldSetup& s) { s.Registrar().AddSystem<&Spawn3d>(In("Spawn3d", "Main", "Update")); });
    Frames(*p);
    const K::EntityId id = WorldOf(*p).Keys<C::Camera3d>().at(0);
    WorldOf(*p).ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, Size(200, 100));
    C::PerspectiveProjection projection;
    projection.nearClipPlane = M::Plane{{0.0F, 0.0F, 1.0F}, 5.0F};
    for (const float nearClip : {0.1F, 0.2F}) {
        projection.nearClip = nearClip;
        WorldOf(*p).Insert(id, C::Projection{projection});
        Frames(*p);
        const C::ComputedCamera& computed = *WorldOf(*p).Get<C::ComputedCamera>(id);
        CHECK_MESSAGE((computed.valid && SameMatrix(computed.ordinaryClipFromView, M::MakePerspective(projection.verticalFov, 2.0F, nearClip, projection.farClip))),
                      "[cm-near-plane-ordinary-written] nearClip " << nearClip);
    }
}

// ---- The summary (CM-3, CM-5)

TEST_CASE("camera: the summary hashes the author's settings and nothing of ComputedCamera or the target sizes") {
    auto a = Make([](O::WorldSetup&) {});
    auto b = Make([](O::WorldSetup&) {});
    for (O::Product* p : {a.get(), b.get()}) {
        WorldOf(*p).Insert(1, C::Camera{});
        WorldOf(*p).Insert(1, C::Projection{C::PerspectiveProjection{}});
    }
    auto text = [](O::Product& p) {
        auto s = WorldOf(p).Summary();
        REQUIRE(static_cast<bool>(s));
        return s->Text();
    };
    WorldOf(*a).Insert(1, C::ComputedCamera{});
    WorldOf(*b).Insert(1, C::ComputedCamera{true});
    CHECK_MESSAGE(text(*a) == text(*b), "[cm-hash-computed-empty]");
    WorldOf(*b).Insert(1, C::ComputedCamera{});
    WorldOf(*b).ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, Size(10, 10));
    CHECK_MESSAGE(text(*a) == text(*b), "[cm-hash-target-sizes-empty]");
    WorldOf(*b).Insert(1, C::Projection{C::PerspectiveProjection{1.0F}});
    CHECK_MESSAGE(text(*a) != text(*b), "[cm-hash-settings] Projection");
    for (const M::Plane& plane : {M::Plane{{0.0F, 0.0F, 1.0F}, 5.0F}, M::Plane{{0.0F, 0.0F, 1.0F}, 6.0F}, M::Plane{{0.6F, 0.0F, 0.8F}, 5.0F}, M::Plane{{0.0F, 0.6F, 0.8F}, 5.0F}}) {
        const std::string before = text(*b);
        C::PerspectiveProjection cut;
        cut.nearClipPlane = plane;
        WorldOf(*b).Insert(1, C::Projection{cut});
        CHECK_MESSAGE((text(*a) != text(*b) && text(*b) != before), "[cm-hash-near-plane] a nearClipPlane, its normal, its distance");
    }
    WorldOf(*b).Insert(1, C::Projection{C::PerspectiveProjection{}});
    C::Camera ordered;
    ordered.order = 3;
    WorldOf(*b).Insert(1, ordered);
    CHECK_MESSAGE(text(*a) != text(*b), "[cm-hash-settings] Camera");
    WorldOf(*b).Insert(1, C::Camera{});
    WorldOf(*b).Insert(1, C::CameraTarget{4});
    CHECK_MESSAGE(text(*a) != text(*b), "[cm-hash-settings] CameraTarget");
    WorldOf(*a).Insert(1, Ortho());
    WorldOf(*b).Insert(1, C::CameraTarget{});
    WorldOf(*b).Insert(1, Ortho(C::ScalingFixed{2.0F, 3.0F}));
    CHECK_MESSAGE(text(*a) != text(*b), "[cm-hash-settings] OrthographicProjection");
    WorldOf(*b).Insert(1, Ortho());
    WorldOf(*a).Insert(1, C::CameraTarget{});
    REQUIRE(text(*a) == text(*b));
    WorldOf(*a).Insert(1, C::Letterbox{16.0F, 9.0F});
    WorldOf(*b).Insert(1, C::Letterbox{4.0F, 3.0F});
    CHECK_MESSAGE(text(*a) != text(*b), "[cm-hash-settings] Letterbox");
}
