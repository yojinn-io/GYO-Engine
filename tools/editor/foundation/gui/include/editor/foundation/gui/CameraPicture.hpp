#pragma once

#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <optional>

// What one camera sees, drawn into a render target of a view's size, which the window shows as a picture. For a World's
// Resource: a System of whoever has it calls Place once a frame, after the window has said from where it looks.
namespace editor::gui {

class CameraPicture {
public:
    struct Eye final {
        GYO::Engine::Camera::TargetSize size;
        GYO::Engine::Transform::Transform at;
    };

    // None: nothing is drawn this frame.
    std::optional<Eye> eye;
    // What was drawn into, from the second frame with an eye on.
    [[nodiscard]] const std::optional<GYO::Engine::Camera::CameraTarget>& Target() const noexcept { return target_; }

    using Spawn = GYO::Kernel::Spawn<GYO::Kernel::Bundle<GYO::Engine::Camera::Camera, GYO::Engine::Camera::Camera3d, GYO::Engine::Camera::CameraTarget,
                                                         GYO::Engine::Camera::Projection, GYO::Engine::Camera::ComputedCamera, GYO::Engine::Camera::CameraView,
                                                         GYO::Engine::Transform::Transform, GYO::Engine::Transform::GlobalTransform,
                                                         GYO::Engine::Render::ClearColorConfig, GYO::Engine::Render::RenderLayers, GYO::Engine::Render::AmbientLight>>;
    using Cameras = GYO::Kernel::Query<GYO::Kernel::Write<GYO::Engine::Camera::Camera>, GYO::Kernel::Write<GYO::Engine::Camera::CameraTarget>,
                                       GYO::Kernel::Write<GYO::Engine::Transform::Transform>>;
    // The camera, which sees those layers; its target is made anew when the view's size changes.
    [[nodiscard]] GYO::Kernel::SystemResult Place(GYO::Engine::Render::RenderTargets& targets, Spawn& spawn, Cameras& cameras,
                                                  const GYO::Engine::Render::RenderLayers& layers = {});

private:
    std::optional<GYO::Kernel::EntityId> camera_;
    std::optional<GYO::Engine::Camera::CameraTarget> target_;
    // The one before, which the window of the frame that changed it still shows.
    std::optional<GYO::Engine::Camera::CameraTarget> oldTarget_;
    GYO::Engine::Math::Vec2i targetSize_{};
};

} // namespace editor::gui
