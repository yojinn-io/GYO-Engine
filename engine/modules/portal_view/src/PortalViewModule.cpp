#include "engine/portal_view/PortalViewModule.hpp"

#include <algorithm>
#include <cstddef>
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

// The surface's shape for an opening of 1 by 1, 1 deep behind it: the back and the four sides, open to the front. What
// it shows is read by place on the screen, so neither its normals nor its shape are seen.
std::shared_ptr<const Model::ModelData> MakeSurfaceModel() {
    Model::Mesh mesh;
    for (const float z : {0.0F, -1.0F}) {
        mesh.positions.push_back({-0.5F, 0.0F, z});
        mesh.positions.push_back({0.5F, 0.0F, z});
        mesh.positions.push_back({0.5F, 1.0F, z});
        mesh.positions.push_back({-0.5F, 1.0F, z});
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

// The box the surface fills, in the World.
Math::Aabb SurfaceBounds(const Portal::Opening& opening, const float depth) {
    std::optional<Math::Aabb> bounds;
    for (const float x : {-opening.width * 0.5F, opening.width * 0.5F}) {
        for (const float y : {0.0F, opening.height}) {
            for (const float z : {0.0F, -depth}) {
                const Math::Vec3 at = opening.position + Math::Rotate(opening.rotation, {x, y, z});
                if (!bounds) bounds = Math::Aabb{at, at};
                bounds->minimum = {std::min(bounds->minimum.x, at.x), std::min(bounds->minimum.y, at.y), std::min(bounds->minimum.z, at.z)};
                bounds->maximum = {std::max(bounds->maximum.x, at.x), std::max(bounds->maximum.y, at.y), std::max(bounds->maximum.z, at.z)};
            }
        }
    }
    return *bounds;
}

// From in front of the opening, with any of the surface in the view. The box and not the opening's sheet: the sheet of an
// opening nearer than the near plane is not in the view, though what is behind it is.
bool SeesThrough(const Viewer& viewer, const Portal::Opening& opening) {
    return Portal::InFrontOf(opening, viewer.pose.position) >= 0.0F &&
           Math::Intersects(viewer.frustum, SurfaceBounds(opening, viewer.settings.surfaceDepth));
}

// The viewer's projection, cutting away what lies between the camera and the opening it looks out of.
Camera::PerspectiveProjection ProjectionThrough(const Viewer& viewer, const Portal::Passage& passage, const Pose& at) {
    Camera::PerspectiveProjection projection = viewer.projection;
    projection.nearClipPlane = std::nullopt;
    if (Portal::InFrontOf(passage.from, viewer.pose.position) < kOrdinaryWithin) return projection;
    const Math::Quaternion toView = Math::Conjugate(at.rotation);
    projection.nearClipPlane =
        Math::MakePlane(Math::Rotate(toView, passage.to.position - at.position), Math::Rotate(toView, Portal::OutwardOf(passage.to)));
    return projection;
}

bool SameValue(const Render::Msaa& a, const Render::Msaa& b) { return a.samples == b.samples; }
bool SameValue(const Render::ClearColorConfig& a, const Render::ClearColorConfig& b) {
    return a.mode == b.mode && a.color.r == b.color.r && a.color.g == b.color.g && a.color.b == b.color.b && a.color.a == b.color.a;
}
bool SameValue(const Camera::Letterbox& a, const Camera::Letterbox& b) { return a.width == b.width && a.height == b.height; }

// Everything the update takes that is not a place.
struct ViewParams final {
    using ParamFields =
        Kernel::TypeList<Kernel::Query<Kernel::Read<PortalViewer>>, Kernel::Query<Kernel::Read<PortalCamera>, Kernel::Read<Camera::CameraTarget>>,
                         Kernel::Query<Kernel::Write<Camera::Camera>>, Kernel::Query<Kernel::Write<Camera::Projection>>,
                         Kernel::Query<Kernel::Write<Render::RenderLayers>>, Kernel::Query<Kernel::Read<Camera::CameraTarget>>, Parents,
                         Kernel::Query<Kernel::Read<Render::Msaa>>, Kernel::Query<Kernel::Read<Render::ClearColorConfig>>,
                         Kernel::Query<Kernel::Read<Camera::Letterbox>>, Kernel::Res<Camera::CameraTargetSizes>>;
    Kernel::Query<Kernel::Read<PortalViewer>> viewers;
    Kernel::Query<Kernel::Read<PortalCamera>, Kernel::Read<Camera::CameraTarget>> views;
    Kernel::Query<Kernel::Write<Camera::Camera>> cameras;
    Kernel::Query<Kernel::Write<Camera::Projection>> projections;
    Kernel::Query<Kernel::Write<Render::RenderLayers>> layers;
    Kernel::Query<Kernel::Read<Camera::CameraTarget>> targets;
    Parents parents;
    Kernel::Query<Kernel::Read<Render::Msaa>> msaas;
    Kernel::Query<Kernel::Read<Render::ClearColorConfig>> clears;
    Kernel::Query<Kernel::Read<Camera::Letterbox>> letterboxes;
    Kernel::Res<Camera::CameraTargetSizes> sizes;
};

using Mirrored = Kernel::CommandsFor<Kernel::Inserts<Render::Msaa, Render::ClearColorConfig, Camera::Letterbox>,
                                     Kernel::Removes<Render::Msaa, Render::ClearColorConfig, Camera::Letterbox>>;
using SpawnSurface = Kernel::Spawn<Kernel::Bundle<Transform::Transform, Render::Mesh3d, Render::MeshMaterial3d, Render::RenderLayers,
                                                  Render::NotShadowCaster>>;
using SpawnCamera = Kernel::Spawn<Kernel::Bundle<PortalCamera, Transform::Transform, Camera::Camera3d, Camera::Camera, Camera::CameraTarget,
                                                 Camera::Projection, Render::RenderLayers>>;

std::optional<Viewer> ViewerNow(const EntityId entity, const PortalViewer& settings, const ViewParams& p, const Transforms& transforms) {
    const Camera::Camera* camera = p.cameras.Get<Camera::Camera>(entity);
    const Camera::Projection* projection = p.projections.Get<Camera::Projection>(entity);
    const Camera::CameraTarget* target = p.targets.Get<Camera::CameraTarget>(entity);
    if (camera == nullptr || projection == nullptr || target == nullptr || !camera->active) return std::nullopt;
    // No RenderLayers: layer 0, which is never a surface's.
    const Render::RenderLayers* drawn = p.layers.Get<Render::RenderLayers>(entity);
    if (drawn == nullptr || (drawn->mask & settings.surfaceLayer) == 0) return std::nullopt;
    const auto* perspective = std::get_if<Camera::PerspectiveProjection>(projection);
    const std::optional<Pose> pose = PoseOf(entity, transforms, p.parents);
    if (perspective == nullptr || !pose) return std::nullopt;
    // What camera and transform will make of it after this.
    const Camera::CameraView view =
        Camera::ViewOf(Camera::Compute(*camera, *projection, p.sizes->Find(*target), p.letterboxes.Get<Camera::Letterbox>(entity)),
                       Transform::GlobalTransform{Transform::ToMatrix(Transform::Transform{pose->position, pose->rotation})});
    if (!view.valid) return std::nullopt;
    return Viewer{settings, *pose, *camera, *perspective, Math::MakeFrustum(view.clipFromWorld)};
}

// Gives the portal's camera the viewer's component of this type, or takes it away with the viewer's.
template <class T>
void Mirror(const Kernel::Query<Kernel::Read<T>>& values, const EntityId viewer, const EntityId camera, Mirrored& commands) {
    const T* wanted = values.template Get<T>(viewer);
    const T* has = values.template Get<T>(camera);
    if (wanted == nullptr) {
        if (has != nullptr) commands.Remove<T>(camera);
    } else if (has == nullptr || !SameValue(*has, *wanted)) {
        commands.Insert(camera, *wanted);
    }
}

void SetLayers(Kernel::Query<Kernel::Write<Render::RenderLayers>>& layers, const EntityId entity, const std::uint32_t mask) {
    const Render::RenderLayers* now = layers.Get<Render::RenderLayers>(entity);
    if (now != nullptr && now->mask != mask) layers.GetMut<Render::RenderLayers>(entity).Get().mask = mask;
}

void SetActive(Kernel::Query<Kernel::Write<Camera::Camera>>& cameras, const EntityId entity, const bool active) {
    const Camera::Camera* now = cameras.Get<Camera::Camera>(entity);
    if (now != nullptr && now->active != active) cameras.GetMut<Camera::Camera>(entity).Get().active = active;
}

// Makes, places, switches and lets go the portals' cameras, their pictures and their surfaces. What it makes is there from
// the stage's end, so it is first placed and drawn in the next frame.
SystemResult UpdatePortalViews(ViewParams p, Kernel::ParamSet<Portal::Portals, Transforms> places, Kernel::ResMut<Render::RenderTargets> targets,
                               SpawnSurface spawnSurface, SpawnCamera spawnCamera, Mirrored mirrored, Kernel::Despawn despawn) {
    static const std::shared_ptr<const Model::ModelData> kSurfaceModel = MakeSurfaceModel();
    auto& portals = places.Get<0>();
    auto& transforms = places.Get<1>();

    const auto mirror = [&](const EntityId viewer, const EntityId camera) {
        Mirror(p.msaas, viewer, camera, mirrored);
        Mirror(p.clears, viewer, camera, mirrored);
        Mirror(p.letterboxes, viewer, camera, mirrored);
    };

    std::vector<std::pair<EntityId, EntityId>> made;
    for (const EntityId id : p.views.Entities()) {
        const PortalCamera view = *p.views.Get<PortalCamera>(id);
        const Camera::CameraTarget picture = *p.views.Get<Camera::CameraTarget>(id);
        const PortalViewer* settings = p.viewers.Get<PortalViewer>(view.viewer);
        const Camera::CameraTarget* shownOn = p.targets.Get<Camera::CameraTarget>(view.viewer);
        // A picture is of its viewer's target's size for good, so a viewer on another target has new ones.
        const bool stale = settings == nullptr || !portals.Contains(view.portal) || shownOn == nullptr ||
                           targets->Find(picture) == nullptr || targets->Find(picture)->size != Render::SourceTargetDesc{*shownOn}.size;
        if (stale) {
            if (targets->Find(picture) != nullptr) targets.Get().Release(picture);
            despawn.Entity(id);
            despawn.Entity(view.surface);
            continue;
        }
        made.emplace_back(view.viewer, view.portal);
        mirror(view.viewer, id);

        const std::optional<Viewer> viewer = ViewerNow(view.viewer, *settings, p, transforms);
        const auto passage = Portal::PassageFrom(portals, view.portal);
        const bool seen = viewer && passage && SeesThrough(*viewer, passage->from);
        SetActive(p.cameras, id, seen);
        // Off, the surface goes with the camera: from behind the opening it would show the last picture.
        SetLayers(p.layers, view.surface, seen ? settings->surfaceLayer : 0);
        if (!seen) continue;

        const Pose at{passage->Point(viewer->pose.position), passage->Rotation(viewer->pose.rotation)};
        transforms.GetMut<Transform::Transform>(id).Get() = Transform::Transform{at.position, at.rotation};
        p.projections.GetMut<Camera::Projection>(id).Get() = ProjectionThrough(*viewer, *passage, at);
        Camera::Camera& camera = p.cameras.GetMut<Camera::Camera>(id).Get();
        // A picture is shown once it is drawn (RP-3): before the camera that looks at it.
        camera.order = viewer->camera.order - 1;
        camera.viewport = viewer->camera.viewport;
        SetLayers(p.layers, id, settings->layers);
        const Transform::Transform surface{passage->from.position, passage->from.rotation,
                                           {passage->from.width, passage->from.height, settings->surfaceDepth}};
        if (const Transform::Transform* now = transforms.Get<Transform::Transform>(view.surface); now != nullptr && !(*now == surface)) {
            transforms.GetMut<Transform::Transform>(view.surface).Get() = surface;
        }
    }

    for (const EntityId viewer : p.viewers.Entities()) {
        const Camera::CameraTarget* shownOn = p.targets.Get<Camera::CameraTarget>(viewer);
        if (shownOn == nullptr) continue;
        for (const EntityId portal : portals.Entities()) {
            if (std::find(made.begin(), made.end(), std::pair{viewer, portal}) != made.end()) continue;
            const Camera::CameraTarget picture = targets.Get().Create(Render::SourceTargetDesc{*shownOn});
            Render::Mesh3d mesh;
            mesh.model = kSurfaceModel;
            Render::MeshMaterial3d material;
            material.material = std::make_shared<const Render::Material3d>(Render::ScreenTextureMaterial(picture));
            auto surface = spawnSurface.New(Transform::Transform{}, std::move(mesh), std::move(material), Render::RenderLayers{0}, {});
            if (!surface) return Base::Err(std::move(surface).error());
            Camera::Camera off;
            off.active = false;
            auto camera = spawnCamera.New(PortalCamera{viewer, portal, *surface}, Transform::Transform{}, {}, std::move(off), picture,
                                          Camera::PerspectiveProjection{}, Render::RenderLayers{0});
            if (!camera) return Base::Err(std::move(camera).error());
            mirror(viewer, *camera);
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
}

} // namespace GYO::Engine::PortalView
