#include "editor/foundation/gui/CameraPicture.hpp"

#include "editor/foundation/gui/FlyView.hpp"

#include <utility>

namespace editor::gui {

namespace Base = GYO::Engine::Base;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

namespace {

constexpr R::Color8 kSky{176, 196, 212, 255};
// For what is lit: enough for the side the light does not reach.
constexpr R::AmbientLight kAmbient{.brightness = 2500.0F};

} // namespace

K::SystemResult CameraPicture::Place(R::RenderTargets& targets, Spawn& spawn, Cameras& cameras, const R::RenderLayers& layers) {
    if (const auto old = std::exchange(oldTarget_, std::nullopt)) targets.Release(*old);
    if (eye && (!target_ || targetSize_ != eye->size.physicalSize)) {
        oldTarget_ = target_;
        targetSize_ = eye->size.physicalSize;
        target_ = targets.Create(R::SourceTargetDesc{R::TargetSize{static_cast<std::uint32_t>(targetSize_.x), static_cast<std::uint32_t>(targetSize_.y)}});
    }
    if (!target_) return {};
    C::Camera camera;
    camera.active = eye.has_value();
    if (!camera_) {
        const T::Transform at = eye ? eye->at : T::Transform{};
        auto id = spawn.New(camera, C::Camera3d{}, *target_, C::Projection{Projection()}, C::ComputedCamera{}, C::CameraView{}, at, T::GlobalTransform{T::ToMatrix(at)},
                            R::ClearColorConfig{R::ClearColorConfig::Mode::Custom, kSky}, layers, kAmbient);
        if (!id) return Base::Err(std::move(id).error());
        camera_ = *id;
        return {};
    }
    if (!cameras.Contains(*camera_)) return {}; // spawned this frame
    cameras.GetMut<C::Camera>(*camera_)->active = camera.active;
    *cameras.GetMut<C::CameraTarget>(*camera_) = *target_;
    if (eye) *cameras.GetMut<T::Transform>(*camera_) = eye->at;
    return {};
}

} // namespace editor::gui
