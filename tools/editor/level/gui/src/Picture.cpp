#include "editor/level/gui/Picture.hpp"

#include "Models.hpp"

#include "editor/foundation/gui/FlyView.hpp"

#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/RenderTargets.hpp"

#include <string>
#include <utility>

namespace editor::level::gui {

namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

namespace {

constexpr R::Color8 kSky{176, 196, 212, 255};

R::Mesh3d MeshOf(const Piece& piece) {
    R::Mesh3d mesh;
    mesh.model = piece.model;
    mesh.image = piece.image;
    mesh.color = piece.color;
    mesh.filter = R::TextureFilter::Nearest;
    return mesh;
}

} // namespace

void Picture::Show(const PieceKey key, Piece piece) {
    pieces_.insert_or_assign(key, std::move(piece));
    changed_.insert(key);
}

void Picture::Hide(const PieceKey key) {
    if (pieces_.erase(key) > 0) changed_.insert(key);
}

void Picture::HideAll(const PieceKind kind) {
    for (auto piece = pieces_.begin(); piece != pieces_.end();) {
        if (piece->first.kind != kind) {
            ++piece;
            continue;
        }
        changed_.insert(piece->first);
        piece = pieces_.erase(piece);
    }
}

void Picture::Clear() {
    for (const auto& [key, piece] : pieces_) changed_.insert(key);
    pieces_.clear();
}

struct PictureSystems final {
    // An entity a piece; only those that changed are touched.
    static K::SystemResult ShowPieces(K::ResMut<Picture> resource, K::Spawn<K::Bundle<T::Transform, R::Mesh3d, R::Aabb>> spawn,
                                      K::Query<K::Write<T::Transform>, K::Write<R::Mesh3d>, K::Write<R::Aabb>> shown,
                                      K::Despawn despawn) {
        Picture& picture = resource.Get();
        for (const PieceKey key : std::exchange(picture.changed_, {})) {
            const auto piece = picture.pieces_.find(key);
            const auto entity = picture.entities_.find(key);
            if (entity != picture.entities_.end()) {
                // One that was spawned this frame is not there yet: it is made again.
                if (piece != picture.pieces_.end() && shown.Contains(entity->second)) {
                    *shown.GetMut<T::Transform>(entity->second) = piece->second.at;
                    *shown.GetMut<R::Mesh3d>(entity->second) = MeshOf(piece->second);
                    shown.GetMut<R::Aabb>(entity->second)->local = BoundsOf(*piece->second.model);
                    continue;
                }
                despawn.Entity(entity->second);
                picture.entities_.erase(entity);
            }
            if (piece == picture.pieces_.end()) continue;
            auto id = spawn.New(piece->second.at, MeshOf(piece->second), R::Aabb{BoundsOf(*piece->second.model)});
            if (!id) return Base::Err(std::move(id).error());
            picture.entities_.emplace(key, *id);
        }
        return {};
    }

    // The camera, on a render target of the view's size: made anew when that changes.
    static K::SystemResult PlaceCamera(
        K::ResMut<Picture> resource, K::ResMut<R::RenderTargets> targets,
        K::Spawn<K::Bundle<C::Camera, C::Camera3d, C::CameraTarget, C::Projection, C::ComputedCamera, C::CameraView, T::Transform,
                           T::GlobalTransform, R::ClearColorConfig>>
            spawn,
        K::Query<K::Write<C::Camera>, K::Write<C::CameraTarget>, K::Write<T::Transform>> cameras) {
        Picture& picture = resource.Get();
        const auto& eye = picture.eye;
        if (const auto old = std::exchange(picture.oldTarget_, std::nullopt)) targets.Get().Release(*old);
        if (eye && (!picture.target_ || picture.targetSize_ != eye->size.physicalSize)) {
            picture.oldTarget_ = picture.target_;
            picture.targetSize_ = eye->size.physicalSize;
            picture.target_ = targets.Get().Create(R::SourceTargetDesc{
                R::TargetSize{static_cast<std::uint32_t>(picture.targetSize_.x), static_cast<std::uint32_t>(picture.targetSize_.y)}});
        }
        if (!picture.target_) return {};
        C::Camera camera;
        camera.active = eye.has_value();
        if (!picture.camera_) {
            const T::Transform at = eye ? eye->at : T::Transform{};
            auto id = spawn.New(camera, C::Camera3d{}, *picture.target_, C::Projection{editor::gui::Projection()}, C::ComputedCamera{},
                                C::CameraView{}, at, T::GlobalTransform{T::ToMatrix(at)},
                                R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, kSky});
            if (!id) return Base::Err(std::move(id).error());
            picture.camera_ = *id;
            return {};
        }
        if (!cameras.Contains(*picture.camera_)) return {}; // spawned this frame
        cameras.GetMut<C::Camera>(*picture.camera_)->active = camera.active;
        *cameras.GetMut<C::CameraTarget>(*picture.camera_) = *picture.target_;
        if (eye) *cameras.GetMut<T::Transform>(*picture.camera_) = eye->at;
        return {};
    }
};

void AddPicture(O::WorldSetup& setup) {
    K::Registrar& registrar = setup.Registrar();
    registrar.Resource<Picture>({.name = "editor.Picture"});
    const auto after = [](std::string name) {
        K::SystemOptions options;
        options.name = std::move(name);
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        mount.after = {WindowSystem{}};
        options.mounts.push_back(std::move(mount));
        return options;
    };
    registrar.AddSystem<&PictureSystems::ShowPieces>(after("editor.ShowPieces"));
    registrar.AddSystem<&PictureSystems::PlaceCamera>(after("editor.PlaceCamera"));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(Picture{});
        return {};
    });
}

} // namespace editor::level::gui
