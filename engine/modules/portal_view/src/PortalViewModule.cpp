#include "engine/portal_view/PortalViewModule.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/geometry/Frustum.hpp"
#include "engine/math/geometry/Plane.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"

namespace GYO::Engine::PortalView {

namespace {

using Kernel::EntityId;
using Kernel::SystemResult;

// The surface's shape for an opening of 1 by 1, 1 deep behind it (kSurfaceBox): the back and the four sides, open to the
// front. The back is smaller by kSurfaceTaper on every side, so that only the front edge lies where the floor and the
// jambs do: a side in one plane with the floor would be drawn through by it. What it shows is read by place on the
// screen, so neither its normals nor its shape are seen.
constexpr Math::Aabb kSurfaceBox{{-0.5F, 0.0F, -1.0F}, {0.5F, 1.0F, 0.0F}};
constexpr float kSurfaceTaper = 0.05F;

std::shared_ptr<const Model::ModelData> MakeSurfaceModel() {
    Model::Mesh mesh;
    for (const auto& [z, in] : {std::pair{kSurfaceBox.maximum.z, 0.0F}, std::pair{kSurfaceBox.minimum.z, kSurfaceTaper}}) {
        const Math::Vec3 low{kSurfaceBox.minimum.x + in, kSurfaceBox.minimum.y + in, z};
        const Math::Vec3 high{kSurfaceBox.maximum.x - in, kSurfaceBox.maximum.y - in, z};
        mesh.positions.push_back(low);
        mesh.positions.push_back({high.x, low.y, z});
        mesh.positions.push_back(high);
        mesh.positions.push_back({low.x, high.y, z});
    }
    mesh.normals.assign(mesh.positions.size(), {0.0F, 0.0F, 1.0F});
    mesh.indices = {4, 5, 6, 4, 6, 7};
    for (std::uint32_t i = 0; i < 4; ++i) {
        const std::uint32_t next = (i + 1) % 4;
        for (const std::uint32_t corner : {i, next, next + 4, i, next + 4, i + 4}) mesh.indices.push_back(corner);
    }
    Model::ModelData model;
    model.nodes.emplace_back();
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const Model::ModelData>(std::move(model));
}

// On each surface: whose it is. An id alone does not say so: an allotter that is rolled back gives it out again.
struct PortalSurface final {
    static constexpr bool kInSummary = false;
    EntityId viewer = 0;
    EntityId portal = 0;
};

// What the Module made for a viewer and a portal.
struct View final {
    EntityId viewer = 0;
    EntityId portal = 0;
    EntityId camera = 0;
    EntityId surface = 0;
    Camera::CameraTarget picture;
};

// The Module's own record of what it made. Others can take a camera or a surface away (a game that despawns every camera,
// a rollback to before they were made): what is left of the three is found by this, and by nothing on an entity.
struct Views final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const Model::ModelData> surfaceModel = MakeSurfaceModel();
    std::vector<View> made;
};

// Where the viewer is this frame. Its GlobalTransform is still the last frame's here (transform writes it after this).
struct Pose final {
    Math::Vec3 position{};
    Math::Quaternion rotation{};
};

using Transforms = Kernel::Query<Kernel::Write<Transform::Transform>>;
using Parents = Kernel::Query<Kernel::Read<Kernel::ChildOf>>;

// nullopt: a parent without a Transform or a circle of parents, neither of which transform gives a place to.
std::optional<Pose> PoseOf(const EntityId entity, const Transforms& transforms, const Parents& parents) {
    const Transform::Transform* own = transforms.Get<Transform::Transform>(entity);
    if (own == nullptr) return std::nullopt;
    Pose pose{own->translation, own->rotation};
    std::vector<EntityId> seen{entity};
    for (const Kernel::ChildOf* link = parents.Get<Kernel::ChildOf>(entity); link != nullptr; link = parents.Get<Kernel::ChildOf>(seen.back())) {
        const Transform::Transform* parent = transforms.Get<Transform::Transform>(link->parent);
        if (parent == nullptr || std::find(seen.begin(), seen.end(), link->parent) != seen.end()) return std::nullopt;
        pose = {parent->translation + Math::Rotate(parent->rotation, pose.position), Math::Multiply(parent->rotation, pose.rotation)};
        seen.push_back(link->parent);
    }
    return pose;
}

// A viewer that can see something this frame.
struct Viewer final {
    PortalViewer settings;
    Pose pose;
    Camera::Camera camera;
    Camera::PerspectiveProjection projection;
    Math::Frustum frustum;
};

// Where the surface lies.
Transform::Transform SurfaceAt(const Portal::Opening& opening, const float depth) {
    return {opening.position, opening.rotation, {opening.width, opening.height, depth}};
}

// From in front of the opening, with any of the surface in the view. The box and not the opening's sheet: the sheet of an
// opening nearer than the near plane is not in the view, though what is behind it is.
bool SeesThrough(const Viewer& viewer, const Portal::Opening& opening) {
    return Portal::InFrontOf(opening, viewer.pose.position) >= 0.0F &&
           Math::Intersects(viewer.frustum, Math::TransformBox(Transform::ToMatrix(SurfaceAt(opening, viewer.settings.surfaceDepth)), kSurfaceBox));
}

// From the point to the opening itself, not to its plane: from beside it, the wall the far opening is in stands between.
float DistanceTo(const Portal::Opening& opening, const Math::Vec3 point) {
    const Math::Vec3 local = Math::Rotate(Math::Conjugate(opening.rotation), point - opening.position);
    return Math::Length(Math::Vec3{std::max(std::abs(local.x) - opening.width * 0.5F, 0.0F),
                                   std::max({-local.y, local.y - opening.height, 0.0F}), local.z});
}

// The viewer's projection, cutting away what lies between the camera and the opening it looks out of.
Camera::PerspectiveProjection ProjectionThrough(const Viewer& viewer, const Portal::Passage& passage, const Pose& at) {
    Camera::PerspectiveProjection projection = viewer.projection;
    projection.nearClipPlane = std::nullopt;
    if (DistanceTo(passage.from, viewer.pose.position) < kOrdinaryWithin) return projection;
    const Math::Quaternion toView = Math::Conjugate(at.rotation);
    projection.nearClipPlane =
        Math::MakePlane(Math::Rotate(toView, passage.to.position - at.position), Math::Rotate(toView, Portal::OutwardOf(passage.to)));
    return projection;
}

bool SameValue(const Render::Msaa& a, const Render::Msaa& b) { return a.samples == b.samples; }
bool SameValue(const Render::ClearColorConfig& a, const Render::ClearColorConfig& b) { return a.mode == b.mode && a.color == b.color; }
bool SameValue(const Camera::Letterbox& a, const Camera::Letterbox& b) { return a.width == b.width && a.height == b.height; }

// The components the update looks up by entity, but its Transform (its place is asked for with the portals').
struct Components final {
    using ParamFields = Kernel::TypeList<
        Kernel::Query<Kernel::Read<PortalViewer>>, Kernel::Query<Kernel::Read<PortalCamera>>, Kernel::Query<Kernel::Read<PortalSurface>>,
        Kernel::Query<Kernel::Write<Camera::Camera>>, Kernel::Query<Kernel::Write<Camera::Projection>>,
        Kernel::Query<Kernel::Write<Render::RenderLayers>>, Kernel::Query<Kernel::Read<Camera::CameraTarget>>, Parents,
        Kernel::Query<Kernel::Write<Render::Msaa>>, Kernel::Query<Kernel::Write<Render::ClearColorConfig>>,
        Kernel::Query<Kernel::Write<Camera::Letterbox>>, Kernel::Res<Camera::CameraTargetSizes>>;
    Kernel::Query<Kernel::Read<PortalViewer>> viewers;
    Kernel::Query<Kernel::Read<PortalCamera>> portalCameras;
    Kernel::Query<Kernel::Read<PortalSurface>> surfaces;
    Kernel::Query<Kernel::Write<Camera::Camera>> cameras;
    Kernel::Query<Kernel::Write<Camera::Projection>> projections;
    Kernel::Query<Kernel::Write<Render::RenderLayers>> layers;
    Kernel::Query<Kernel::Read<Camera::CameraTarget>> cameraTargets;
    Parents parents;
    Kernel::Query<Kernel::Write<Render::Msaa>> msaas;
    Kernel::Query<Kernel::Write<Render::ClearColorConfig>> clears;
    Kernel::Query<Kernel::Write<Camera::Letterbox>> letterboxes;
    Kernel::Res<Camera::CameraTargetSizes> sizes;
};

using Following = Kernel::CommandsFor<Kernel::Inserts<Render::Msaa, Render::ClearColorConfig, Camera::Letterbox>,
                                      Kernel::Removes<Render::Msaa, Render::ClearColorConfig, Camera::Letterbox>>;
using SpawnSurface = Kernel::Spawn<Kernel::Bundle<PortalSurface, Transform::Transform, Render::Mesh3d, Render::MeshMaterial3d, Render::RenderLayers,
                                                  Render::NotShadowCaster>>;
using SpawnCamera = Kernel::Spawn<Kernel::Bundle<PortalCamera, Transform::Transform, Camera::Camera3d, Camera::Camera, Camera::CameraTarget,
                                                 Camera::Projection, Render::RenderLayers>>;

std::optional<Viewer> ViewerNow(const EntityId entity, const PortalViewer& settings, const Components& c, const Transforms& transforms) {
    const Camera::Camera* camera = c.cameras.Get<Camera::Camera>(entity);
    const Camera::Projection* projection = c.projections.Get<Camera::Projection>(entity);
    const Camera::CameraTarget* target = c.cameraTargets.Get<Camera::CameraTarget>(entity);
    if (camera == nullptr || projection == nullptr || target == nullptr || !camera->active) return std::nullopt;
    const Render::RenderLayers* drawn = c.layers.Get<Render::RenderLayers>(entity);
    if (((drawn != nullptr ? *drawn : Render::RenderLayers{}).mask & settings.surfaceLayer) == 0) return std::nullopt;
    const auto* perspective = std::get_if<Camera::PerspectiveProjection>(projection);
    const std::optional<Pose> pose = PoseOf(entity, transforms, c.parents);
    if (perspective == nullptr || !pose) return std::nullopt;
    // What camera and transform will make of it after this.
    const Camera::CameraView view =
        Camera::ViewOf(Camera::Compute(*camera, *projection, c.sizes->Find(*target), c.letterboxes.Get<Camera::Letterbox>(entity)),
                       Transform::GlobalTransform{Transform::ToMatrix(Transform::Transform{pose->position, pose->rotation})});
    if (!view.valid) return std::nullopt;
    return Viewer{settings, *pose, *camera, *perspective, Math::MakeFrustum(view.clipFromWorld)};
}

// Gives the portal's camera this value (the viewer's), or none. One it has is written in place, for this frame; one it gets
// or loses does so at the stage's end.
template <class T>
void Follow(const std::optional<T>& wanted, const EntityId camera, Kernel::Query<Kernel::Write<T>>& values, Following& commands) {
    const T* now = values.template Get<T>(camera);
    if (!wanted) {
        if (now != nullptr) commands.Remove<T>(camera);
    } else if (now == nullptr) {
        commands.Insert(camera, *wanted);
    } else if (!SameValue(*now, *wanted)) {
        values.template GetMut<T>(camera).Get() = *wanted;
    }
}

template <class T>
std::optional<T> Copy(const T* value) {
    return value != nullptr ? std::optional<T>(*value) : std::nullopt;
}

void FollowViewer(const EntityId viewer, const EntityId camera, Components& c, Following& commands) {
    Follow(Copy(c.msaas.Get<Render::Msaa>(viewer)), camera, c.msaas, commands);
    Follow(Copy(c.letterboxes.Get<Camera::Letterbox>(viewer)), camera, c.letterboxes, commands);
    std::optional<Render::ClearColorConfig> clear = Copy(c.clears.Get<Render::ClearColorConfig>(viewer));
    // A viewer that draws over an earlier camera's picture: nothing is drawn on this one's before it, so it would show
    // what is left of its own frames before.
    if (clear && clear->mode == Render::ClearColorConfig::Mode::None) clear.reset();
    Follow(clear, camera, c.clears, commands);
}

void SetLayers(Kernel::Query<Kernel::Write<Render::RenderLayers>>& layers, const EntityId entity, const std::uint32_t mask) {
    if (layers.Get<Render::RenderLayers>(entity)->mask != mask) layers.GetMut<Render::RenderLayers>(entity).Get().mask = mask;
}

void SetPlace(Transforms& transforms, const EntityId entity, const Transform::Transform& at) {
    if (!(*transforms.Get<Transform::Transform>(entity) == at)) transforms.GetMut<Transform::Transform>(entity).Get() = at;
}

bool OwnsCamera(const View& view, const Components& c) {
    const PortalCamera* camera = c.portalCameras.Get<PortalCamera>(view.camera);
    return camera != nullptr && camera->viewer == view.viewer && camera->portal == view.portal;
}
bool OwnsSurface(const View& view, const Components& c) {
    const PortalSurface* surface = c.surfaces.Get<PortalSurface>(view.surface);
    return surface != nullptr && surface->viewer == view.viewer && surface->portal == view.portal;
}

// Whether the view is still wanted, whole, and of its viewer's target's size (a picture is of one size for good).
bool Stands(const View& view, const Components& c, const Portal::Portals& portals, const Transforms& transforms,
            const Render::RenderTargets& targets) {
    const Camera::CameraTarget* shownOn = c.cameraTargets.Get<Camera::CameraTarget>(view.viewer);
    const Render::SourceTargetDesc* picture = targets.Find(view.picture);
    if (!c.viewers.Contains(view.viewer) || !portals.Contains(view.portal) || shownOn == nullptr) return false;
    if (picture == nullptr || picture->size != Render::SourceTargetDesc{*shownOn}.size) return false;
    return OwnsCamera(view, c) && c.cameras.Contains(view.camera) && c.projections.Contains(view.camera) && c.layers.Contains(view.camera) &&
           transforms.Contains(view.camera) && OwnsSurface(view, c) && c.layers.Contains(view.surface) && transforms.Contains(view.surface);
}

void LetGo(const View& view, const Components& c, Render::RenderTargets& targets, Kernel::Despawn& despawn) {
    if (targets.Find(view.picture) != nullptr) targets.Release(view.picture);
    if (OwnsCamera(view, c)) despawn.Entity(view.camera);
    if (OwnsSurface(view, c)) despawn.Entity(view.surface);
}

// Places the view's camera and surface for this frame, or turns both off.
void Place(const View& view, const std::optional<Viewer>& viewer, const Portal::PortalResult<Portal::Passage>& passage, Components& c,
           Transforms& transforms) {
    const bool seen = viewer && passage && SeesThrough(*viewer, passage->from);
    if (c.cameras.Get<Camera::Camera>(view.camera)->active != seen) c.cameras.GetMut<Camera::Camera>(view.camera).Get().active = seen;
    // Off, the surface goes with the camera: from behind the opening it would show the last picture.
    SetLayers(c.layers, view.surface, seen ? viewer->settings.surfaceLayer : 0);
    if (!seen) return;
    const Pose at{passage->Point(viewer->pose.position), passage->Rotation(viewer->pose.rotation)};
    SetPlace(transforms, view.camera, Transform::Transform{at.position, at.rotation});
    SetPlace(transforms, view.surface, SurfaceAt(passage->from, viewer->settings.surfaceDepth));
    c.projections.GetMut<Camera::Projection>(view.camera).Get() = ProjectionThrough(*viewer, *passage, at);
    Camera::Camera& camera = c.cameras.GetMut<Camera::Camera>(view.camera).Get();
    // A picture is shown once it is drawn (RP-3): before the camera that looks at it.
    camera.order = viewer->camera.order - 1;
    camera.viewport = viewer->camera.viewport;
    // Never the surfaces, whatever the viewer asked for: they are made for the viewer's place, one of them to show this very
    // picture.
    SetLayers(c.layers, view.camera, viewer->settings.layers & ~viewer->settings.surfaceLayer);
}

// The camera, the picture and the surface for a viewer and a portal, off: there from the stage's end. An error (no id left)
// leaves none of the three behind: the System may run again in the next frame, and would add to them each time.
Base::Result<View, Kernel::KernelError> Make(const EntityId viewer, const EntityId portal, const Camera::CameraTarget shownOn,
                                          const std::shared_ptr<const Model::ModelData>& surfaceModel, Render::RenderTargets& targets,
                                          SpawnSurface& spawnSurface, SpawnCamera& spawnCamera, Kernel::Despawn& despawn) {
    const Camera::CameraTarget picture = targets.Create(Render::SourceTargetDesc{shownOn});
    Render::Mesh3d mesh;
    mesh.model = surfaceModel;
    Render::MeshMaterial3d material;
    material.material = std::make_shared<const Render::Material3d>(Render::ScreenTextureMaterial(picture));
    auto surface = spawnSurface.New(PortalSurface{viewer, portal}, Transform::Transform{}, std::move(mesh), std::move(material),
                                    Render::RenderLayers{0}, {});
    if (!surface) {
        targets.Release(picture);
        return Base::Err(std::move(surface).error());
    }
    Camera::Camera off;
    off.active = false;
    auto camera = spawnCamera.New(PortalCamera{viewer, portal, *surface}, Transform::Transform{}, {}, std::move(off), picture,
                                  Camera::PerspectiveProjection{}, Render::RenderLayers{0});
    if (!camera) {
        despawn.Entity(*surface);
        targets.Release(picture);
        return Base::Err(std::move(camera).error());
    }
    return View{viewer, portal, *camera, *surface, picture};
}

// Makes, places, switches and lets go the views: one is made in one frame, and first placed and drawn in the next.
SystemResult UpdatePortalViews(Components c, Kernel::ParamSet<Portal::Portals, Transforms> places, Kernel::ResMut<Render::RenderTargets> targets,
                               Kernel::ResMut<Views> views, SpawnSurface spawnSurface, SpawnCamera spawnCamera, Following following,
                               Kernel::Despawn despawn) {
    auto& portals = places.Get<0>();
    auto& transforms = places.Get<1>();
    std::vector<View>& made = views.Get().made;
    const auto gone = std::stable_partition(made.begin(), made.end(),
                                            [&](const View& view) { return Stands(view, c, portals, transforms, *targets); });
    for (auto view = gone; view != made.end(); ++view) LetGo(*view, c, targets.Get(), despawn);
    made.erase(gone, made.end());

    for (const EntityId entity : c.viewers.Entities()) {
        const Camera::CameraTarget* shownOn = c.cameraTargets.Get<Camera::CameraTarget>(entity);
        if (shownOn == nullptr) continue;
        const std::optional<Viewer> viewer = ViewerNow(entity, *c.viewers.Get<PortalViewer>(entity), c, transforms);
        for (const EntityId portal : portals.Entities()) {
            const auto view = std::find_if(made.begin(), made.end(), [&](const View& v) { return v.viewer == entity && v.portal == portal; });
            if (view != made.end()) {
                FollowViewer(entity, view->camera, c, following);
                Place(*view, viewer, Portal::PassageFrom(portals, portal), c, transforms);
                continue;
            }
            auto fresh = Make(entity, portal, *shownOn, views->surfaceModel, targets.Get(), spawnSurface, spawnCamera, despawn);
            if (!fresh) return Base::Err(std::move(fresh).error());
            FollowViewer(entity, fresh->camera, c, following);
            made.push_back(*fresh);
        }
    }
    return {};
}

} // namespace

void PortalViewModule::Build(Orchestration::WorldSetup& setup) {
    const PortalViewOptions* given = setup.Options<PortalViewOptions>();
    const PortalViewOptions options = given != nullptr ? *given : PortalViewOptions{};
    Kernel::Registrar& r = setup.Registrar();
    r.Component<PortalViewer>({.name = "PortalViewer"});
    r.Component<PortalCamera>({.name = "PortalCamera"});
    r.Component<PortalSurface>({.name = "PortalSurface"});
    r.Resource<Views>({.name = "PortalViews"});
    r.Set({.name = std::string(UpdateSet::kName), .schedule = options.schedule});
    Kernel::SystemOptions update;
    update.name = "UpdatePortalViews";
    Kernel::Mount mount;
    mount.schedule = options.schedule;
    mount.stage = options.stage;
    mount.sets.push_back(UpdateSet{});
    mount.before.push_back(Transform::PropagateSet{});
    mount.before.push_back(Camera::UpdateSet{});
    update.mounts.push_back(std::move(mount));
    r.AddSystem<&UpdatePortalViews>(std::move(update));
    setup.Prepare([](Kernel::World& world) -> Base::Result<void, Orchestration::OrchestrationError> {
        if (world.Resource<Views>() == nullptr) world.SetResource(Views{});
        return {};
    });
}

} // namespace GYO::Engine::PortalView
