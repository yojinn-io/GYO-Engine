// Ported from Bevy (bevy_camera/src/camera.rs, projection.rs; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt. Only the viewport's and the projection's arithmetic is.
#include "engine/camera/Camera.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "engine/math/linear/Vec4.hpp"

namespace GYO::Engine::Camera {

namespace {

using Code = ViewportConversionFailureCode;

ViewportConversionFailure Fail(const Code code) { return ViewportConversionFailure::Make(code, {}); }

// Bevy's Viewport::clamp_to_size, per axis, after a negative position is taken as 0.
void ClampAxis(std::int32_t& position, std::int32_t& size, const std::int32_t target) {
    position = std::max(position, 0);
    size = std::max(size, 0);
    if (size + position > target) {
        if (position < target) {
            size = target - position;
        } else if (target > 0) {
            position = target - 1;
            size = 1;
        } else {
            position = 0;
            size = 0;
        }
    }
}

// The largest rectangle of this aspect (width / height) centred in viewport, in whole pixels: the side that fits is
// kept, the other is rounded to the nearest pixel; the bars split the rest, the extra pixel of an odd rest on the
// right or bottom.
void FitAspect(Viewport& viewport, const double aspect) {
    const double width = viewport.size.x;
    const double height = viewport.size.y;
    if (width <= 0.0 || height <= 0.0) return;
    std::int32_t fitWidth = viewport.size.x;
    std::int32_t fitHeight = viewport.size.y;
    if (width > height * aspect) {
        fitWidth = std::clamp(static_cast<std::int32_t>(std::lround(height * aspect)), 1, viewport.size.x);
    } else {
        fitHeight = std::clamp(static_cast<std::int32_t>(std::lround(width / aspect)), 1, viewport.size.y);
    }
    viewport.position.x += (viewport.size.x - fitWidth) / 2;
    viewport.position.y += (viewport.size.y - fitHeight) / 2;
    viewport.size = {fitWidth, fitHeight};
}

Math::Matrix4 ProjectionMatrix(const Projection& projection, const float logicalWidth, const float logicalHeight) {
    if (const auto* perspective = std::get_if<PerspectiveProjection>(&projection)) {
        return Math::MakePerspective(perspective->verticalFov, logicalWidth / logicalHeight, perspective->nearClip,
                                     perspective->farClip);
    }
    const auto& orthographic = std::get<OrthographicProjection>(projection);
    // Bevy's OrthographicProjection::update.
    float width = logicalWidth;
    float height = logicalHeight;
    if (const auto* fixed = std::get_if<ScalingFixed>(&orthographic.scalingMode)) {
        width = fixed->width;
        height = fixed->height;
    }
    const float originX = width * orthographic.viewportOrigin.x;
    const float originY = height * orthographic.viewportOrigin.y;
    return Math::MakeOrthographic(orthographic.scale * -originX, orthographic.scale * (width - originX),
                                  orthographic.scale * -originY, orthographic.scale * (height - originY),
                                  orthographic.nearClip, orthographic.farClip);
}

// ordinary (MakePerspective's, of this farClip) with plane in place of its near plane (Lengyel, "Oblique View Frustum
// Depth Projection and Clipping", as Bevy's adjust_perspective_matrix_for_clip_plane, projection.rs:437-500, derived
// again for GYO's clip space: depth 0 near to 1 far, a finite far plane, +Z forward). Clip z is 0 on the near plane, so
// its row becomes a multiple of the plane: scale * (normal, -distance). The far plane is where clip z is w (w the view
// z): the scale is the largest at which it still cuts nothing in front of the plane, the one that puts it through the
// corner of the ordinary far plane furthest along the normal. nullopt: that corner lies behind the plane too, and with
// it all of the view.
std::optional<Math::Matrix4> WithNearPlane(const Math::Matrix4& ordinary, const float farClip, const Math::Plane& plane) {
    if (!std::isfinite(plane.distance) || !std::isfinite(Math::Dot(plane.normal, plane.normal))) return std::nullopt;
    if (plane.distance <= 0.0F) return ordinary;  // the eye is not behind it
    const Math::Vec3 corner{std::copysign(farClip / ordinary.values[0], plane.normal.x),
                            std::copysign(farClip / ordinary.values[5], plane.normal.y), farClip};
    const float ahead = Math::SignedDistance(plane, corner);
    if (!(ahead > 0.0F) || !std::isfinite(ahead)) return std::nullopt;
    const float scale = farClip / ahead;
    Math::Matrix4 out = ordinary;
    out.values[2] = scale * plane.normal.x;
    out.values[6] = scale * plane.normal.y;
    out.values[10] = scale * plane.normal.z;
    out.values[14] = -scale * plane.distance;
    return out;
}

struct LogicalRect {
    Math::Vec2 minimum;
    Math::Vec2 size;
};

LogicalRect LogicalViewport(const ComputedCamera& camera) {
    const float s = camera.scaleFactor;
    return {{static_cast<float>(camera.viewport.position.x) / s, static_cast<float>(camera.viewport.position.y) / s},
            {static_cast<float>(camera.viewport.size.x) / s, static_cast<float>(camera.viewport.size.y) / s}};
}

// Bevy's viewport_to_ndc: the position relative to the viewport, y flipped (NDC has +Y up).
Math::Vec2 ToNdc(const LogicalRect& rect, const Math::Vec2 position) {
    const float x = (position.x - rect.minimum.x) / rect.size.x * 2.0F - 1.0F;
    const float y = (position.y - rect.minimum.y) / rect.size.y * 2.0F - 1.0F;
    return {x, -y};
}

// The homogeneous product divided by w (Bevy's project_point3a).
Math::Vec3 Project(const Math::Matrix4& matrix, const Math::Vec3 point) {
    const Math::Vec4 clip = Math::Multiply(matrix, Math::MakePoint4(point));
    return {clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
}

bool Finite(const Math::Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// The view-space point of an NDC position in clipFromView: near plane at depth 0, far plane at 1 (math.md; Bevy's
// reversed depth takes the near plane at 1).
Base::Result<Math::Vec3, ViewportConversionFailure> NdcToView(const Math::Matrix4& clipFromView, const Math::Vec2 ndc,
                                                             const float depth) {
    const std::optional<Math::Matrix4> viewFromClip = Math::Inverse(clipFromView);
    if (!viewFromClip) return Base::Err(Fail(Code::InvalidData));
    const Math::Vec3 point = Project(*viewFromClip, {ndc.x, ndc.y, depth});
    if (!Finite(point)) return Base::Err(Fail(Code::InvalidData));
    return point;
}

// Where the line of sight through an NDC position meets the camera's near plane, in view space. A nearClipPlane may
// meet it behind the eye, or beyond the far plane: nothing is seen through that position then (PastNearPlane).
Base::Result<Math::Vec3, ViewportConversionFailure> NearPoint(const ComputedCamera& camera, const Math::Vec2 ndc) {
    auto point = NdcToView(camera.clipFromView, ndc, 0.0F);
    if (!point) return point;
    const Math::Vec4 clip = Math::Multiply(camera.ordinaryClipFromView, Math::MakePoint4(*point));
    if (!(clip.w > 0.0F) || clip.z >= clip.w) return Base::Err(Fail(Code::PastNearPlane));
    return point;
}

} // namespace

bool SameTargetSize(const TargetSize& a, const TargetSize& b) noexcept {
    return a.physicalSize == b.physicalSize &&
           std::bit_cast<std::uint32_t>(a.scaleFactor) == std::bit_cast<std::uint32_t>(b.scaleFactor);
}

CameraView ViewOf(const ComputedCamera& computed, const Transform::GlobalTransform& view) {
    CameraView out;
    if (!computed.valid) return out;
    const std::optional<Math::Matrix4> viewFromWorld = Math::Inverse(view.matrix);
    if (!viewFromWorld) return out;
    // Bevy's compute_frustum (bevy_camera/src/projection.rs:72) and prepare_view_uniforms
    // (bevy_render/src/view/mod.rs:1230-1239) each make it from clip_from_view and the view; here once.
    out.viewFromWorld = *viewFromWorld;
    out.clipFromWorld = Math::Multiply(computed.clipFromView, *viewFromWorld);
    out.valid = true;
    return out;
}

void CameraTargetSizes::Set(const CameraTarget target, const TargetSize size) {
    auto at = std::lower_bound(sizes_.begin(), sizes_.end(), target.id,
                               [](const auto& entry, std::uint32_t id) { return entry.first < id; });
    if (at != sizes_.end() && at->first == target.id) {
        at->second = size;
    } else {
        sizes_.insert(at, {target.id, size});
    }
}

void CameraTargetSizes::Remove(const CameraTarget target) {
    auto at = std::lower_bound(sizes_.begin(), sizes_.end(), target.id,
                               [](const auto& entry, std::uint32_t id) { return entry.first < id; });
    if (at != sizes_.end() && at->first == target.id) sizes_.erase(at);
}

const TargetSize* CameraTargetSizes::Find(const CameraTarget target) const {
    auto at = std::lower_bound(sizes_.begin(), sizes_.end(), target.id,
                               [](const auto& entry, std::uint32_t id) { return entry.first < id; });
    return at != sizes_.end() && at->first == target.id ? &at->second : nullptr;
}

void WriteTargetSize(Kernel::ResMut<CameraTargetSizes>& sizes, const CameraTarget target, const TargetSize& size) {
    const TargetSize* current = sizes.Read().Find(target);
    if (current != nullptr && SameTargetSize(*current, size)) return;
    sizes.Get().Set(target, size);
}

void RemoveTargetSize(Kernel::ResMut<CameraTargetSizes>& sizes, const CameraTarget target) {
    if (sizes.Read().Find(target) != nullptr) sizes.Get().Remove(target);
}

ComputedCamera Compute(const Camera& camera, const Projection& projection, const TargetSize* size, const Letterbox* letterbox) {
    ComputedCamera out;
    if (size == nullptr) return out;
    out.targetPhysicalSize = size->physicalSize;
    out.scaleFactor = size->scaleFactor;
    Viewport viewport = camera.viewport.value_or(Viewport{{0, 0}, size->physicalSize, 0.0F, 1.0F});
    ClampAxis(viewport.position.x, viewport.size.x, size->physicalSize.x);
    ClampAxis(viewport.position.y, viewport.size.y, size->physicalSize.y);
    if (letterbox != nullptr) {
        if (!(std::isfinite(letterbox->width) && std::isfinite(letterbox->height) && letterbox->width > 0.0F &&
              letterbox->height > 0.0F)) {
            out.viewport = viewport;
            return out;
        }
        FitAspect(viewport, static_cast<double>(letterbox->width) / letterbox->height);
    }
    out.viewport = viewport;
    if (viewport.size.x <= 0 || viewport.size.y <= 0 || !(size->scaleFactor > 0.0F)) return out;
    const float logicalWidth = static_cast<float>(viewport.size.x) / size->scaleFactor;
    const float logicalHeight = static_cast<float>(viewport.size.y) / size->scaleFactor;
    out.ordinaryClipFromView = ProjectionMatrix(projection, logicalWidth, logicalHeight);
    out.clipFromView = out.ordinaryClipFromView;
    if (const auto* perspective = std::get_if<PerspectiveProjection>(&projection); perspective != nullptr && perspective->nearClipPlane) {
        const std::optional<Math::Matrix4> cut = WithNearPlane(out.ordinaryClipFromView, perspective->farClip, *perspective->nearClipPlane);
        if (!cut) return out;
        out.clipFromView = *cut;
    }
    out.valid = true;
    return out;
}

Base::Result<Math::Vec2, ViewportConversionFailure> WorldToViewport(const ComputedCamera& camera,
                                                                   const Transform::GlobalTransform& view,
                                                                   const Math::Vec3 world) {
    if (!camera.valid) return Base::Err(Fail(Code::NoViewportSize));
    const std::optional<Math::Matrix4> viewFromWorld = Math::Inverse(view.matrix);
    if (!viewFromWorld) return Base::Err(Fail(Code::InvalidData));
    const Math::Vec4 clip = Math::Multiply(camera.clipFromView, Math::MakePoint4(Math::TransformPoint(*viewFromWorld, world)));
    const Math::Vec3 ndc{clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
    if (std::isnan(ndc.x) || std::isnan(ndc.y) || std::isnan(ndc.z)) {
        return Base::Err(Fail(Code::InvalidData));
    }
    // Behind the eye: its depth is above 1 in the ordinary projection, but anything with a nearClipPlane.
    if (clip.w < 0.0F) return Base::Err(Fail(Code::PastFarPlane));
    if (ndc.z < 0.0F) return Base::Err(Fail(Code::PastNearPlane));
    if (ndc.z > 1.0F) return Base::Err(Fail(Code::PastFarPlane));
    const LogicalRect rect = LogicalViewport(camera);
    return Math::Vec2{(ndc.x + 1.0F) / 2.0F * rect.size.x + rect.minimum.x,
                      (-ndc.y + 1.0F) / 2.0F * rect.size.y + rect.minimum.y};
}

Base::Result<Math::Ray, ViewportConversionFailure> ViewportToWorld(const ComputedCamera& camera,
                                                                  const Transform::GlobalTransform& view,
                                                                  const Math::Vec2 position) {
    if (!camera.valid) return Base::Err(Fail(Code::NoViewportSize));
    const Math::Vec2 ndc = ToNdc(LogicalViewport(camera), position);
    auto nearPoint = NearPoint(camera, ndc);
    if (!nearPoint) return Base::Err(std::move(nearPoint).error());
    // The ordinary far plane: a nearClipPlane tilts its own far plane, which many lines of sight meet behind the eye.
    auto farPoint = NdcToView(camera.ordinaryClipFromView, ndc, 1.0F);
    if (!farPoint) return Base::Err(std::move(farPoint).error());
    const Math::Vec3 origin = Math::TransformPoint(view.matrix, *nearPoint);
    const Math::Vec3 direction = Math::TransformVector(view.matrix, *farPoint - *nearPoint);
    if (!Finite(origin) || !Finite(direction) || (direction.x == 0.0F && direction.y == 0.0F && direction.z == 0.0F)) {
        return Base::Err(Fail(Code::InvalidData));
    }
    return Math::Ray{origin, direction};
}

Base::Result<Math::Vec2, ViewportConversionFailure> ViewportToWorld2d(const ComputedCamera& camera,
                                                                     const Transform::GlobalTransform& view,
                                                                     const Math::Vec2 position) {
    if (!camera.valid) return Base::Err(Fail(Code::NoViewportSize));
    auto nearPoint = NearPoint(camera, ToNdc(LogicalViewport(camera), position));
    if (!nearPoint) return Base::Err(std::move(nearPoint).error());
    const Math::Vec3 world = Math::TransformPoint(view.matrix, *nearPoint);
    if (!Finite(world)) return Base::Err(Fail(Code::InvalidData));
    return Math::Vec2{world.x, world.y};
}

} // namespace GYO::Engine::Camera
