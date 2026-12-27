// The portal_view Module (docs/architecture/target/v2/portal-view.zh-Hant.md, Design Invariants PV-1 to PV-4): the cameras,
// pictures and surfaces it keeps, what turns them off, and what a frame then draws. Each CHECK carries a tag in brackets
// ("[pv-...]"): the mutants expect it (tests/common/portal/mutations.json).
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Receipts.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/mesh_render/MeshRenderModule.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/portal/PortalModule.hpp"
#include "engine/portal_view/PortalViewModule.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/visibility/VisibilityModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"

namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace P = GYO::Engine::Portal;
namespace PV = GYO::Engine::PortalView;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace T = GYO::Engine::Transform;

namespace {

constexpr K::EntityId kViewer = 1;
constexpr K::EntityId kOutside = 2;
constexpr K::EntityId kInside = 3;
constexpr std::uint32_t kSurfaceLayer = 1U << 5U;
constexpr std::uint32_t kHandLayer = 1U << 1U;

struct View final {
    K::EntityId id = 0;
    PV::PortalCamera camera;
    std::uint32_t target = 0;
};
// The Module's cameras at the end of the last frame, and what that frame drew.
std::vector<View> views;
std::vector<R::RenderPass> drawn;

K::SystemResult RecordViews(K::Query<K::Read<PV::PortalCamera>, K::Read<C::CameraTarget>> cameras) {
    views.clear();
    cameras.ForEach([](const K::EntityId id, const PV::PortalCamera& camera, const C::CameraTarget& target) { views.push_back({id, camera, target.id}); });
    return {};
}
K::SystemResult RecordPasses(K::Res<R::RenderCommands> commands) {
    drawn = commands->passes;
    return {};
}

K::SystemOptions In(std::string name, std::string schedule, const std::string_view stage) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::move(schedule);
    m.stage = std::string(stage);
    o.mounts.push_back(std::move(m));
    return o;
}

template <class Unit>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = name;
    row.kind = O::UnitKind::Module;
    row.libraryOnly = false;
    row.depends = std::move(depends);
    units.rows.push_back(std::move(row));
    units.modules.push_back({std::move(name), std::make_unique<Unit>()});
}

T::Transform At(const M::Vec3 position, const float yaw = 0.0F) {
    T::Transform t;
    t.translation = position;
    t.rotation = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, yaw);
    return t;
}

// A map with an opening at its middle facing +Z, a room 200 m away with its own facing +X, and a viewer in front of the
// first looking into it.
class Scene final {
public:
    Scene() {
        views.clear();
        drawn.clear();
        O::RegisteredUnits units;
        O::RegisterRow render;
        render.name = "render";
        render.kind = O::UnitKind::Module;
        render.libraryOnly = true;
        units.rows.push_back(std::move(render));
        Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
        Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
        Add<T::TransformModule>(units, "transform");
        Add<C::CameraModule>(units, "camera", {"transform"});
        Add<P::PortalModule>(units, "portal", {"transform"});
        Add<GYO::Engine::WorldRender::WorldRenderModule>(units, "world_render", {"render"});
        Add<GYO::Engine::Visibility::VisibilityModule>(units, "visibility", {"render", "transform", "camera"});
        Add<PV::PortalViewModule>(units, "portal_view", {"portal", "camera", "transform", "render", "world_render"});
        Add<RW::RenderWorldModule>(units, "render_world", {"render"});
        Add<GYO::Engine::CameraRender::CameraRenderModule>(units, "camera_render", {"render", "render_world"});
        Add<GYO::Engine::MeshRender::MeshRenderModule>(units, "mesh_render", {"render", "render_world", "camera_render"});
        O::ProductDescription d;
        d.name = "doors";
        O::WorldDescription game;
        game.name = "Game";
        game.units = {"entity_ids", "world_asset", "transform", "camera", "portal", "world_render", "visibility", "portal_view"};
        // The ids below 1000 are the test's.
        game.options.Set(GYO::Engine::EntityIds::EntityIdsOptions{1000, 1999});
        game.build = [](O::WorldSetup& s) {
            s.Registrar().AddSystem<&RecordViews>(In("TestRecordViews", std::string(O::DefaultSchedules::frame), O::DefaultSchedules::last));
        };
        d.worlds.push_back(std::move(game));
        O::WorldDescription render_;
        render_.name = "Render";
        render_.units = {"entity_ids", "render_world", "camera_render", "mesh_render"};
        render_.extractFrom = "Game";
        render_.build = [](O::WorldSetup& s) {
            s.Registrar().AddSystem<&RecordPasses>(In("TestRecordPasses", "Main", RW::kSubmitStage));
            GYO::Test::AddAllDoneBackend(s.Registrar(), "Main");
        };
        d.worlds.push_back(std::move(render_));
        auto built = O::Product::Build(std::move(d), std::move(units));
        REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
        product_ = std::move(*built);

        Furnish();
    }

    void Furnish() const {
        World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{160, 90}, 1.0F});
        CameraAt(kViewer, At({0.0F, 1.6F, 3.0F}, M::Pi));
        World().Insert(kViewer, R::RenderLayers{1U | kHandLayer | kSurfaceLayer});
        World().Insert(kViewer, PV::PortalViewer{1U, kSurfaceLayer, 0.2F});
        DoorAt(kOutside, kInside, At({0.0F, 0.0F, 0.0F}));
        DoorAt(kInside, kOutside, At({200.0F, 0.0F, 0.0F}, M::Pi / 2.0F));
    }

    [[nodiscard]] K::World& World() const { return product_->World("Game").GetWorld(); }
    [[nodiscard]] K::World& RenderedBy() const { return product_->World("Render").GetWorld(); }
    void ReplaceWorld() const { REQUIRE(static_cast<bool>(product_->ReplaceWorld("Game", O::ReplaceRequest{{}, {}, O::ReplaceOrder::BuildNewFirst}))); }
    void Frames(const int count = 1) const {
        for (int i = 0; i < count; ++i) {
            auto ran = product_->RunFrame();
            REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
        }
    }
    void CameraAt(const K::EntityId id, const T::Transform& at, const std::int32_t order = 0) const {
        C::Camera camera;
        camera.order = order;
        World().Insert(id, camera);
        World().Insert(id, C::Camera3d{});
        World().Insert(id, C::CameraTarget{});
        C::PerspectiveProjection projection;
        projection.verticalFov = 1.2F;
        World().Insert(id, C::Projection{projection});
        World().Insert(id, C::ComputedCamera{});
        World().Insert(id, C::CameraView{});
        Place(id, at);
    }
    void DoorAt(const K::EntityId id, const K::EntityId other, const T::Transform& at) const {
        World().Insert(id, P::Portal{other, 0.9F, 2.1F});
        Place(id, at);
    }
    void Place(const K::EntityId id, const T::Transform& at) const {
        World().Insert(id, at);
        World().Insert(id, T::GlobalTransform{T::ToMatrix(at)});
    }

private:
    std::unique_ptr<O::Product> product_;
};

// The Module's camera for this portal and viewer; the case fails without one.
View ViewOf(const K::EntityId portal, const K::EntityId viewer = kViewer) {
    const auto found = std::find_if(views.begin(), views.end(), [&](const View& v) { return v.camera.portal == portal && v.camera.viewer == viewer; });
    REQUIRE_MESSAGE(found != views.end(), "[pv-made] a camera for each portal and viewer");
    return *found;
}

bool IsOn(const Scene& s, const K::EntityId portal = kOutside) {
    const View view = ViewOf(portal);
    const bool active = s.World().Get<C::Camera>(view.id)->active;
    const std::uint32_t mask = s.World().Get<R::RenderLayers>(view.camera.surface)->mask;
    CHECK_MESSAGE(mask == (active ? kSurfaceLayer : 0U), "[pv-surface-with-camera] the surface is drawn while its camera draws, by the viewer alone");
    return active;
}

bool Same(const M::Vec3 a, const M::Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// Clip space's x and y over w, and the depth, of a point for a camera of this frame.
M::Vec3 OnScreen(const Scene& s, const K::EntityId camera, const M::Vec3 point) {
    const C::CameraView* view = s.World().Get<C::CameraView>(camera);
    REQUIRE((view != nullptr && view->valid));
    const auto& m = view->clipFromWorld.values;
    const float w = m[3] * point.x + m[7] * point.y + m[11] * point.z + m[15];
    return {(m[0] * point.x + m[4] * point.y + m[8] * point.z + m[12]) / w, (m[1] * point.x + m[5] * point.y + m[9] * point.z + m[13]) / w,
            (m[2] * point.x + m[6] * point.y + m[10] * point.z + m[14]) / w};
}

// Every point of the room is where the viewer would see it if the room were behind the opening.
bool ShowsTheOtherSide(const Scene& s, const K::EntityId from = kOutside, const K::EntityId to = kInside, const K::EntityId viewer = kViewer) {
    const auto opening = [&](const K::EntityId id) { return *P::OpeningOf(*s.World().Get<P::Portal>(id), *s.World().Get<T::Transform>(id)); };
    const auto back = P::PassageOf(opening(to), opening(from));
    const P::Opening room = opening(to);
    for (const M::Vec3 local : {M::Vec3{0.0F, 1.0F, 2.0F}, M::Vec3{1.5F, 0.0F, 6.0F}, M::Vec3{-2.0F, 3.0F, 9.0F}}) {
        const M::Vec3 point = room.position + M::Rotate(room.rotation, local);
        const M::Vec3 shown = OnScreen(s, ViewOf(from, viewer).id, point);
        const M::Vec3 wanted = OnScreen(s, viewer, back->Point(point));
        if (std::abs(shown.x - wanted.x) > 1.0e-3F || std::abs(shown.y - wanted.y) > 1.0e-3F) return false;
    }
    return true;
}

// The shape of what a frame draws: each pass's kind, the target it draws on, and its draws.
struct PassShape final {
    std::size_t kind = 0;
    bool onMain = false;
    std::size_t draws = 0;
    friend bool operator==(const PassShape&, const PassShape&) = default;
};
std::vector<PassShape> Shapes(const std::vector<R::RenderPass>& passes) {
    std::vector<PassShape> shapes;
    for (const R::RenderPass& pass : passes) {
        const auto* p3 = std::get_if<R::Pass3D>(&pass);
        shapes.push_back({pass.index(), !R::WritesOf(pass).colourTarget.has_value(), p3 != nullptr ? p3->draws.size() : 0});
    }
    return shapes;
}
std::size_t On(const std::vector<PassShape>& shapes, const bool main) {
    return static_cast<std::size_t>(std::count_if(shapes.begin(), shapes.end(), [&](const PassShape& s) { return s.onMain == main; }));
}

// A flat square of cells by cells quads, 1 by 1 around the origin: 6 indices a quad, as a map's region is built.
std::shared_ptr<const GYO::Engine::Model::ModelData> Ground(const std::uint32_t cells) {
    GYO::Engine::Model::ModelData model;
    model.nodes.emplace_back();
    GYO::Engine::Model::Mesh mesh;
    for (std::uint32_t z = 0; z < cells; ++z) {
        for (std::uint32_t x = 0; x < cells; ++x) {
            const auto first = static_cast<std::uint32_t>(mesh.positions.size());
            const float size = 1.0F / static_cast<float>(cells);
            const M::Vec3 corner{static_cast<float>(x) * size - 0.5F, 0.0F, static_cast<float>(z) * size - 0.5F};
            for (const M::Vec3 step : {M::Vec3{}, M::Vec3{size, 0.0F, 0.0F}, M::Vec3{size, 0.0F, size}, M::Vec3{0.0F, 0.0F, size}}) {
                mesh.positions.push_back(corner + step);
            }
            for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) mesh.indices.push_back(first + i);
        }
    }
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const GYO::Engine::Model::ModelData>(std::move(model));
}

R::Mesh3d MeshOf(std::shared_ptr<const GYO::Engine::Model::ModelData> model) {
    R::Mesh3d mesh;
    mesh.model = std::move(model);
    return mesh;
}

} // namespace

TEST_CASE("portal_view: a portal's camera sees the other side where the viewer would, in the frame the viewer moves in") {
    const Scene s;
    s.Frames();
    CHECK_MESSAGE((!IsOn(s) && !IsOn(s, kInside)), "[pv-made-off] in the frame it is made in, not placed yet: off");
    s.Frames();
    REQUIRE_MESSAGE(IsOn(s), "[pv-on] in front of it, looking at it");
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-place] the other side is where it would be behind the opening");
    const K::EntityId camera = ViewOf(kOutside).id;
    CHECK_MESSAGE(s.World().Get<C::Camera>(camera)->order < s.World().Get<C::Camera>(kViewer)->order, "[pv-before-viewer] drawn before the viewer looks at it");
    CHECK_MESSAGE(s.World().Get<R::RenderLayers>(camera)->mask == 1U, "[pv-layers] it draws the viewer's layers for the other side, no hand and no surface");
    const auto* size = s.World().Resource<C::CameraTargetSizes>()->Find(C::CameraTarget{ViewOf(kOutside).target});
    REQUIRE(size != nullptr);
    CHECK_MESSAGE(size->physicalSize == (M::Vec2i{160, 90}), "[pv-size] its picture is of the viewer's target's size");

    s.Place(kViewer, At({0.5F, 1.4F, 1.1F}, M::Pi + 0.3F));
    s.Frames();
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-same-frame] of the viewer's place in this frame, not the last one's");
    s.Place(kInside, At({-150.0F, 3.0F, 80.0F}, -0.8F));
    s.Frames();
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-door-moves] and of the portals'");
    s.World().Insert(kViewer, C::Projection{C::PerspectiveProjection{0.7F, 0.1F, 500.0F, std::nullopt}});
    C::Camera half = *s.World().Get<C::Camera>(kViewer);
    half.order = 7;
    half.viewport = C::Viewport{{0, 0}, {80, 90}};
    s.World().Insert(kViewer, half);
    s.Frames();
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-same-lens] through the viewer's lens and viewport");
    CHECK_MESSAGE(s.World().Get<C::Camera>(camera)->order == 6, "[pv-order-follows] still just before the viewer");
    s.World().Insert(kViewer, PV::PortalViewer{1U | kSurfaceLayer, kSurfaceLayer, 0.2F});
    s.Frames();
    CHECK_MESSAGE(s.World().Get<R::RenderLayers>(camera)->mask == 1U, "[pv-layers-no-surface] never the surfaces, though asked for");
}

TEST_CASE("portal_view: what stands between a portal's camera and the opening it looks out of is cut away, but near the opening") {
    const Scene s;
    // Away from the World's origin and turned, as a map's door is.
    const T::Transform door = At({12.0F, 1.0F, -7.0F}, 0.6F);
    s.DoorAt(kOutside, kInside, door);
    const auto stand = [&](const M::Vec3 fromDoor, const float yaw) {
        s.Place(kViewer, At(door.translation + M::Rotate(door.rotation, fromDoor), 0.6F + yaw));
    };
    stand({0.0F, 1.6F, 3.0F}, M::Pi);
    s.Frames(2);
    // The room's door faces +X: behind it is a smaller x.
    const auto depth = [&](const float x) { return OnScreen(s, ViewOf(kOutside).id, {x, 1.0F, 0.1F}).z; };
    CHECK_MESSAGE(depth(199.9F) < 0.0F, "[pv-cut] just behind the opening: not drawn");
    CHECK_MESSAGE(depth(200.1F) > 0.0F, "[pv-cut-keeps] just in front of it: drawn");
    const auto cuts = [&] { return std::get<C::PerspectiveProjection>(*s.World().Get<C::Projection>(ViewOf(kOutside).id)).nearClipPlane.has_value(); };
    stand({0.0F, 1.6F, PV::kOrdinaryWithin + 0.01F}, M::Pi);
    s.Frames();
    CHECK_MESSAGE((IsOn(s) && cuts()), "[pv-cut-until] still so just past kOrdinaryWithin");
    stand({0.0F, 1.6F, PV::kOrdinaryWithin - 0.01F}, M::Pi);
    s.Frames();
    CHECK_MESSAGE((IsOn(s) && !cuts()), "[pv-ordinary] nearer: an ordinary near plane");
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-ordinary-place] at the same place");
    // Against the wall, 1 m beside the opening: the other side's wall stands between.
    stand({1.5F, 1.6F, 0.1F}, M::Pi * 1.25F);
    s.Frames();
    CHECK_MESSAGE((IsOn(s) && cuts()), "[pv-cut-beside] near the opening's plane but not the opening: still cut");
}

TEST_CASE("portal_view: the surface fills the opening and goes behind it, so that no near plane reaches through") {
    const Scene s;
    s.DoorAt(kOutside, kInside, At({1.0F, 2.0F, 0.5F}, 0.4F));
    s.Frames(2);
    const K::EntityId surface = ViewOf(kOutside).camera.surface;
    const T::Transform* at = s.World().Get<T::Transform>(surface);
    REQUIRE(at != nullptr);
    const T::Transform wanted = At({1.0F, 2.0F, 0.5F}, 0.4F);
    CHECK_MESSAGE((Same(at->translation, wanted.translation) && std::abs(M::Dot(at->rotation, wanted.rotation)) > 0.99999F), "[pv-surface-place] at the opening, turned as it is");
    CHECK_MESSAGE(Same(at->scale, {0.9F, 2.1F, 0.2F}), "[pv-surface-size] of its size, as deep as the viewer asked");
    const auto* mesh = s.World().Get<R::Mesh3d>(surface);
    const auto& box = (*std::get<std::shared_ptr<const GYO::Engine::Model::ModelData>>(mesh->model)).meshes[0];
    CHECK_MESSAGE(box.indices.size() == 30, "[pv-surface-box] a back and four sides, no front");
    // No triangle lies in the front plane; the back is whole; only the front edge lies on the opening's outline.
    float back = 0.0F;
    for (const M::Vec3 corner : box.positions) {
        const bool inside = corner.y > 0.0F && corner.y < 1.0F && std::abs(corner.x) < 0.5F;
        CHECK_MESSAGE(inside == (corner.z != 0.0F), "[pv-surface-taper] behind the opening off the floor's and the jambs' planes");
    }
    for (std::size_t i = 0; i < box.indices.size(); i += 3) {
        const M::Vec3 a = box.positions[box.indices[i]];
        const M::Vec3 b = box.positions[box.indices[i + 1]];
        const M::Vec3 c = box.positions[box.indices[i + 2]];
        CHECK_MESSAGE(!(a.z == 0.0F && b.z == 0.0F && c.z == 0.0F), "[pv-surface-open] open to the front");
        if (a.z == -1.0F && b.z == -1.0F && c.z == -1.0F) back += M::Length(M::Cross(b - a, c - a)) * 0.5F;
    }
    CHECK_MESSAGE(back == doctest::Approx(0.9F * 0.9F), "[pv-surface-back] its back whole");
    CHECK_MESSAGE(s.World().Get<R::NotShadowCaster>(surface) != nullptr, "[pv-surface-no-shadow] it casts no shadow");
}

TEST_CASE("portal_view: a portal the viewer does not see through draws nothing: the frame is the one without a portal") {
    const Scene s;
    s.World().Insert(20, MeshOf(Ground(1)));
    s.Place(20, At({0.0F, -0.5F, 0.0F}));
    s.Frames(2);
    REQUIRE(IsOn(s));
    CHECK_MESSAGE(!IsOn(s, kInside), "[pv-off-far] the other portal, seen from its back: off");
    const std::vector<PassShape> through = Shapes(drawn);

    const auto place = [&](const M::Vec3 position, const float yaw) {
        s.Place(kViewer, At(position, yaw));
        s.Frames();
        return IsOn(s);
    };
    const auto without = [&] {
        const Scene none;
        none.World().Insert(20, MeshOf(Ground(1)));
        none.Place(20, At({0.0F, -0.5F, 0.0F}));
        none.World().Remove<PV::PortalViewer>(kViewer);
        none.Place(kViewer, *s.World().Get<T::Transform>(kViewer));
        none.Frames(2);
        return Shapes(drawn);
    };
    CHECK_MESSAGE(!place({0.0F, 1.6F, -2.0F}, 0.0F), "[pv-off-behind] from behind it, looking at its back");
    const std::vector<PassShape> behind = Shapes(drawn);
    CHECK_MESSAGE(behind == without(), "[pv-off-same-passes] the very passes of the frame without a portal");
    CHECK_MESSAGE(!place({0.0F, 1.6F, 3.0F}, 0.0F), "[pv-off-turned] in front of it, looking away");
    const std::vector<PassShape> away = Shapes(drawn);
    CHECK_MESSAGE(away == without(), "[pv-off-same-passes-away] the same looking away");
    CHECK_MESSAGE(!place({0.0F, 1.6F, 3.0F}, M::Pi / 2.0F), "[pv-off-aside] looking along the wall");
    CHECK_MESSAGE(place({0.0F, 1.6F, 0.01F}, M::Pi), "[pv-on-close] 1 cm from it: on, though the near plane is past it");
    CHECK_MESSAGE(place({0.0F, 1.6F, 0.0F}, M::Pi), "[pv-on-plane] and on its plane");

    CHECK_MESSAGE(place({0.0F, 1.6F, 3.0F}, M::Pi), "[pv-on-again]");
    const std::vector<PassShape> again = Shapes(drawn);
    CHECK_MESSAGE(again == through, "[pv-on-same]");
    // One more camera on a picture of its own; on the main target the same passes, the surface among their draws.
    CHECK_MESSAGE(On(through, true) == On(behind, true), "[pv-on-main] no more passes on the viewer's target");
    std::size_t scenes = 0;
    for (const R::RenderPass& pass : drawn) {
        const auto* p3 = std::get_if<R::Pass3D>(&pass);
        if (p3 != nullptr && p3->target.has_value()) ++scenes;
    }
    CHECK_MESSAGE(scenes == 1, "[pv-on-one] one camera more, not one for each portal");
}

TEST_CASE("portal_view: a viewer that does not draw the surfaces, or cannot, has its portals off") {
    const Scene s;
    s.Frames(2);
    REQUIRE(IsOn(s));
    const auto on = [&] {
        s.Frames();
        return IsOn(s);
    };
    const R::RenderLayers all = *s.World().Get<R::RenderLayers>(kViewer);
    s.World().Insert(kViewer, R::RenderLayers{0});
    CHECK_MESSAGE(!on(), "[pv-viewer-layers] it does not draw their layer");
    s.World().Insert(kViewer, all);
    REQUIRE(on());
    s.World().Remove<R::RenderLayers>(kViewer);
    CHECK_MESSAGE(!on(), "[pv-viewer-no-layers] nor without RenderLayers (layer 0)");
    s.World().Insert(kViewer, all);
    REQUIRE(on());
    C::Camera camera = *s.World().Get<C::Camera>(kViewer);
    camera.active = false;
    s.World().Insert(kViewer, camera);
    CHECK_MESSAGE(!on(), "[pv-viewer-inactive] it draws nothing");
    camera.active = true;
    s.World().Insert(kViewer, camera);
    REQUIRE(on());
    s.World().Remove<C::Camera>(kViewer);
    CHECK_MESSAGE(!on(), "[pv-viewer-no-camera] no camera any more");
    s.World().Insert(kViewer, camera);
    REQUIRE(on());
    const C::Projection lens = *s.World().Get<C::Projection>(kViewer);
    s.World().Insert(kViewer, C::Projection{C::OrthographicProjection{}});
    CHECK_MESSAGE(!on(), "[pv-viewer-flat] an orthographic one");
    s.World().Insert(kViewer, lens);
    REQUIRE(on());
    s.World().ResourceMut<C::CameraTargetSizes>()->Remove(C::kMainTarget);
    CHECK_MESSAGE(!on(), "[pv-viewer-no-size] a target of no known size");
    s.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{160, 90}, 1.0F});
    REQUIRE(on());
    s.World().Insert(kInside, P::Portal{kOutside, 5.0F, 2.1F});
    CHECK_MESSAGE(!on(), "[pv-refused] a portal PassageFrom refuses");
    s.DoorAt(kInside, kOutside, At({200.0F, 0.0F, 0.0F}, M::Pi / 2.0F));
    REQUIRE(on());
    // What an author did not fill in.
    PV::PortalViewer viewer;
    s.World().Insert(kViewer, viewer);
    CHECK_MESSAGE(!on(), "[pv-default-surface] no layer named for the surfaces");
    viewer.surfaceLayer = kSurfaceLayer;
    s.World().Insert(kViewer, viewer);
    REQUIRE(on());
    CHECK_MESSAGE(s.World().Get<R::RenderLayers>(ViewOf(kOutside).id)->mask == 1U, "[pv-default-layers] the World's layer alone is seen through it");
}

TEST_CASE("portal_view: a viewer that is another entity's child is where its parents put it") {
    const Scene s;
    s.Place(30, At({5.0F, 0.0F, 3.0F}, M::Pi / 2.0F));
    s.Place(31, At({0.0F, 0.6F, -2.0F}, M::Pi / 2.0F));
    s.World().Insert(31, K::ChildOf{30});
    s.Place(kViewer, At({0.2F, 1.0F, 0.0F}));
    s.World().Insert(kViewer, K::ChildOf{31});
    s.Frames(2);
    // 30 faces +X; 31 is 2 m behind it, at (3, 0.6, 3), turned to -Z. The viewer's 0.2 to its right is to -X.
    REQUIRE(s.World().Get<T::GlobalTransform>(kViewer)->matrix.values[12] == doctest::Approx(2.8F));
    REQUIRE_MESSAGE(IsOn(s), "[pv-parent-on]");
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-parent] through both parents");
    s.World().Remove<T::Transform>(30);
    s.Frames();
    CHECK_MESSAGE(!IsOn(s), "[pv-parent-none] a parent without a place gives it none");
}

TEST_CASE("portal_view: a portal's camera has the viewer's Msaa, clear and letterbox, as they are now") {
    const Scene s;
    s.World().Insert(kViewer, C::Letterbox{4.0F, 3.0F});
    s.World().Insert(kViewer, R::Msaa{R::Msaa::Samples::Sample4});
    s.World().Insert(kViewer, R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, R::Color8{1, 2, 3, 255}});
    s.Frames(2);
    const K::EntityId camera = ViewOf(kOutside).id;
    REQUIRE_MESSAGE(s.World().Get<R::Msaa>(camera) != nullptr, "[pv-msaa]");
    CHECK_MESSAGE(s.World().Get<R::Msaa>(camera)->samples == R::Msaa::Samples::Sample4, "[pv-msaa-value]");
    REQUIRE_MESSAGE(s.World().Get<R::ClearColorConfig>(camera) != nullptr, "[pv-clear]");
    CHECK_MESSAGE(s.World().Get<R::ClearColorConfig>(camera)->color.b == 3, "[pv-clear-value]");
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-letterbox] its picture letterboxed as the viewer's");
    CHECK_MESSAGE(s.World().Get<R::Hdr>(camera) == nullptr, "[pv-no-hdr] its picture is bytes: the viewer's own tonemapping and grading act on it once");

    s.World().Insert(kViewer, R::Msaa{R::Msaa::Samples::Sample8});
    s.World().Insert(kViewer, R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, R::Color8{1, 2, 4, 255}});
    s.World().Insert(kViewer, C::Letterbox{4.0F, 2.0F});
    s.Frames();
    CHECK_MESSAGE(ShowsTheOtherSide(s), "[pv-letterbox-changed] in the frame it changes in");
    CHECK_MESSAGE(s.World().Get<R::Msaa>(camera)->samples == R::Msaa::Samples::Sample8, "[pv-msaa-changed]");
    CHECK_MESSAGE(s.World().Get<R::ClearColorConfig>(camera)->color.b == 4, "[pv-clear-changed]");
    s.World().Insert(kViewer, R::ClearColorConfig{R::ClearColorConfig::Mode::None, {}});
    s.Frames(2);
    CHECK_MESSAGE(s.World().Get<R::ClearColorConfig>(camera) == nullptr, "[pv-clear-none] a viewer that clears nothing: its own picture is cleared all the same");
    s.World().Insert(kViewer, R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, R::Color8{1, 2, 4, 255}});
    s.Frames(2);
    s.World().Remove<R::Msaa>(kViewer);
    s.World().Remove<R::ClearColorConfig>(kViewer);
    s.World().Remove<C::Letterbox>(kViewer);
    s.Frames(2);
    CHECK_MESSAGE((s.World().Get<R::Msaa>(camera) == nullptr && s.World().Get<R::ClearColorConfig>(camera) == nullptr &&
                   s.World().Get<C::Letterbox>(camera) == nullptr),
                  "[pv-mirror-taken] taken off with the viewer's");
}

TEST_CASE("portal_view: a portal or a viewer that goes takes its camera, picture and surface with it") {
    const Scene s;
    s.CameraAt(4, At({0.0F, 1.6F, 5.0F}, M::Pi), 3);
    s.World().Insert(4, R::RenderLayers{1U | (kSurfaceLayer << 1U)});
    s.World().Insert(4, PV::PortalViewer{1U, kSurfaceLayer << 1U, 0.2F});
    s.Frames(2);
    const auto live = [&] { return s.World().Resource<R::RenderTargets>()->Live().size(); };
    CHECK_MESSAGE((views.size() == 4 && live() == 4), "[pv-each] one for each portal and viewer, a picture each");
    s.Frames(3);
    CHECK_MESSAGE((views.size() == 4 && live() == 4), "[pv-once] made once");
    CHECK_MESSAGE((ShowsTheOtherSide(s) && ShowsTheOtherSide(s, kOutside, kInside, 4)), "[pv-each-place] each of its viewer's place");
    CHECK_MESSAGE(s.World().Get<R::RenderLayers>(ViewOf(kOutside, 4).camera.surface)->mask == kSurfaceLayer << 1U, "[pv-each-layer] on its viewer's layer");

    const View kept = ViewOf(kOutside);
    const View gone = ViewOf(kOutside, 4);
    s.World().Remove<PV::PortalViewer>(4);
    s.Frames();
    CHECK_MESSAGE((views.size() == 2 && live() == 2), "[pv-viewer-gone] a viewer's go with it");
    CHECK_MESSAGE((s.World().Get<R::Mesh3d>(gone.camera.surface) == nullptr && s.World().Resource<R::RenderTargets>()->Find({gone.target}) == nullptr),
                  "[pv-surface-gone] their surfaces and pictures too");
    CHECK_MESSAGE(ViewOf(kOutside).id == kept.id, "[pv-others-stay] the others stay");

    s.World().Remove<P::Portal>(kInside);
    s.Frames();
    CHECK_MESSAGE((views.size() == 1 && live() == 1), "[pv-portal-gone] a portal's go with it");
    CHECK_MESSAGE(!IsOn(s), "[pv-other-gone] and the one that led to it is off");

    // A viewer moved to another target: a picture of that one's size.
    const C::CameraTarget screen = s.World().ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 48}});
    s.DoorAt(kInside, kOutside, At({200.0F, 0.0F, 0.0F}, M::Pi / 2.0F));
    s.World().Insert(kViewer, screen);
    s.Frames(3);
    CHECK_MESSAGE((views.size() == 2 && live() == 3), "[pv-target-changed] the old ones let go, new ones made");
    const auto* size = s.World().Resource<C::CameraTargetSizes>()->Find(C::CameraTarget{ViewOf(kOutside).target});
    REQUIRE(size != nullptr);
    CHECK_MESSAGE(size->physicalSize == (M::Vec2i{64, 48}), "[pv-target-size] of the new target's size");
    CHECK_MESSAGE(IsOn(s), "[pv-target-on]");
}

// A game that despawns every camera, a rollback to before they were made.
TEST_CASE("portal_view: what someone else takes away of a view is made again, and nothing of the old one is left") {
    const Scene s;
    s.Frames(2);
    const auto live = [&] { return s.World().Resource<R::RenderTargets>()->Live().size(); };
    const auto surfaces = [&] {
        std::size_t n = 0;
        for (const K::EntityId id : s.World().Entities()) n += s.World().Get<R::Mesh3d>(id) != nullptr ? 1 : 0;
        return n;
    };
    REQUIRE((live() == 2 && surfaces() == 2 && IsOn(s)));
    const auto whole = [&](const View& old) {
        s.Frames(2);
        return live() == 2 && surfaces() == 2 && views.size() == 2 && IsOn(s) && ShowsTheOtherSide(s) && ViewOf(kOutside).id != old.id &&
               s.World().Resource<R::RenderTargets>()->Find({old.target}) == nullptr;
    };
    const View first = ViewOf(kOutside);
    s.World().Despawn(first.id);
    CHECK_MESSAGE(whole(first), "[pv-taken-camera] the camera");
    const View second = ViewOf(kOutside);
    s.World().Despawn(second.camera.surface);
    CHECK_MESSAGE(whole(second), "[pv-taken-surface] the surface");
    const View third = ViewOf(kOutside);
    s.World().ResourceMut<R::RenderTargets>()->Release({third.target});
    CHECK_MESSAGE(whole(third), "[pv-taken-picture] the picture");
    // An allotter that is rolled back gives an id out again: the entity that has it now is someone else's.
    const View fourth = ViewOf(kOutside);
    for (const K::EntityId id : {fourth.id, fourth.camera.surface}) {
        s.World().Despawn(id);
        s.Place(id, At({0.0F, 0.0F, 0.0F}));
    }
    CHECK_MESSAGE(whole(fourth), "[pv-taken-again] the view is made again");
    CHECK_MESSAGE((s.World().Get<T::Transform>(fourth.id) != nullptr && s.World().Get<T::Transform>(fourth.camera.surface) != nullptr),
                  "[pv-taken-reused] another entity of the id is left alone");
}

TEST_CASE("portal_view: a World put in the place of another has its own cameras and pictures, and the old ones' are let go") {
    const Scene s;
    s.Frames(3);
    REQUIRE(IsOn(s));
    const auto mapped = [&] { return s.RenderedBy().Resource<R::TargetTextures>()->entries.size(); };
    REQUIRE(mapped() == 2);
    s.ReplaceWorld();
    s.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{160, 90}, 1.0F});
    s.Frames();
    CHECK_MESSAGE((mapped() == 0 && views.empty()), "[pv-world-gone] nothing of the old World");
    s.Furnish();
    s.Frames(3);
    CHECK_MESSAGE((mapped() == 2 && IsOn(s) && ShowsTheOtherSide(s)), "[pv-world-new] the new one's own");
}

// How much of a map a portal's camera draws (portal-view.zh-Hant.md, the section on cost): a repeatable count, with no window and
// no clock. The map is 8 by 8 regions of 32 m around the far opening, each 32 by 32 quads; seen through the opening from
// 3 m, what counts is what the camera's frustum keeps, beside what the opening's own outline would.
TEST_CASE("portal_view: the regions and vertices a portal's camera draws") {
    const Scene s;
    constexpr std::uint32_t kCells = 32;
    const auto region = Ground(kCells);
    const std::size_t vertices = region->meshes[0].indices.size();
    for (std::uint32_t i = 0; i < 64; ++i) {
        const K::EntityId id = 100 + i;
        T::Transform at = At({200.0F + (static_cast<float>(i % 8) - 3.5F) * 32.0F, -0.1F, (static_cast<float>(i / 8) - 3.5F) * 32.0F});
        at.scale = {32.0F, 1.0F, 32.0F};
        s.World().Insert(id, MeshOf(region));
        s.World().Insert(id, R::Aabb{{{-0.5F, 0.0F, -0.5F}, {0.5F, 0.0F, 0.5F}}});
        s.Place(id, at);
    }
    s.Frames(2);
    REQUIRE(IsOn(s));
    // What the frame's passes on the camera's picture draw.
    std::size_t regionsDrawn = 0;
    for (const R::RenderPass& pass : drawn) {
        const auto* p3 = std::get_if<R::Pass3D>(&pass);
        if (p3 == nullptr || !p3->target) continue;
        for (const R::Draw3D& draw : p3->draws) regionsDrawn += draw.instanceCount;
    }
    // The opening's outline on the screen, as the planes it would narrow the frustum to: from the camera through its sides.
    const K::EntityId camera = ViewOf(kOutside).id;
    const M::Vec3 eye = s.World().Get<T::Transform>(camera)->translation;
    std::size_t narrowed = 0;
    for (std::uint32_t i = 0; i < 64; ++i) {
        const T::Transform& at = *s.World().Get<T::Transform>(100 + i);
        // Seen from above: the opening is 0.9 wide on the line x = 200; a region is reached when its span at some x in front
        // of the opening meets the wedge from the eye through the opening's two sides.
        const float far = at.translation.x + 16.0F;
        if (far <= 200.0F) continue;
        const float reach = 0.45F * (far - eye.x) / (200.0F - eye.x);
        if (at.translation.z - 16.0F <= reach && at.translation.z + 16.0F >= -reach) ++narrowed;
    }
    MESSAGE("a portal's camera draws " << regionsDrawn << " of 64 regions, " << regionsDrawn * vertices << " vertices; within the opening's outline: "
                                       << narrowed << " regions, " << narrowed * vertices << " vertices");
    CHECK_MESSAGE((regionsDrawn > 0 && regionsDrawn <= 32), "[pv-cost-behind] nothing behind the far opening");
    CHECK_MESSAGE(narrowed <= regionsDrawn, "[pv-cost-narrowed] the outline is within the view");
}
