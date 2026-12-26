#pragma once

// Cameras (docs/architecture/target/v2/transform-camera-declaration.zh-Hant.md, section 4.2; Design Invariants in
// docs/architecture/target/v2/camera.zh-Hant.md). After Bevy's bevy_camera: Camera, the target, Projection
// (perspective or orthographic), the Camera2d and Camera3d markers. The derived values (ComputedCamera) are their own
// component, written only by the camera Module (Bevy keeps them inside Camera and writes Projection back). The view
// point is the camera entity's GlobalTransform: the author puts a Transform on it (the kernel lets only a
// component's owner declare its initial value, so Camera cannot bring Transform as Bevy's does).
//
// Conventions (CM-4): projections follow docs/architecture/math.md (left-handed, +Z forward, clip depth 0 at near
// and 1 at far). Viewport positions in the conversions are logical pixels of the target, origin top-left, +Y down,
// including the viewport's offset (as Bevy's).

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/kernel/Hash.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/math/geometry/Plane.hpp"
#include "engine/math/geometry/Ray.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/linear/VecInt.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/transform/Transform.hpp"

namespace GYO::Engine::Camera {

// A rectangle of the target in physical pixels, origin top-left (Bevy's uses UVec2; a negative position counts as
// 0 when it is clamped into the target).
struct Viewport final {
    Math::Vec2i position{};
    Math::Vec2i size{};
    float minDepth = 0.0F;
    float maxDepth = 1.0F;
};

// The author's settings.
struct Camera final {
    // A larger order is drawn later (Bevy's isize; a fixed width so the hash does not depend on the platform).
    std::int32_t order = 0;
    bool active = true;
    // None: the whole target.
    std::optional<Viewport> viewport;
};

// Where the camera draws: a neutral id. kMainTarget (0) is the main target (the main window when there is one); every
// other id belongs to render's RenderTargets, which hands them out in the source World (render-pipeline declaration
// section 13): nothing else gives a camera target id or writes its size. The camera Module knows nothing of what an id
// names, only its size (CameraTargetSizes).
struct CameraTarget final {
    std::uint32_t id = 0;

    friend bool operator==(const CameraTarget&, const CameraTarget&) = default;
};

// The main target: the main window (window_camera writes its size).
inline constexpr CameraTarget kMainTarget{0};

struct PerspectiveProjection final {
    float verticalFov = Math::Pi / 4.0F;
    float nearClip = 0.1F;
    float farClip = 1000.0F;
    // A near plane of the author's, in view space, in place of the one at nearClip: only what lies on the side its
    // normal points to (Math::SignedDistance above 0) is drawn (Bevy's near_clip_plane, bevy_camera/src/projection.rs:
    // 312-334; a mirror's or a second view's camera stands behind the surface it looks through, and what is between
    // the two must not hide the view). nearClip is then not used. The eye lies behind the plane (its signed distance
    // below 0); with the eye on the plane or past it the plane separates nothing the camera could look through, and
    // the projection is the ordinary one: an author whose camera reaches the plane keeps it a little in front of the eye
    // or takes it away, as an eye just behind it has its depths as coarse as a nearClip as small. A plane not finite, or with everything the camera sees behind it, leaves the
    // camera not valid.
    // The far plane tilts with it and cuts nothing nearer than farClip that is in front of the plane, so a depth no
    // longer tells a view-space z by itself: depth of field, whose shader reads it so, is not drawn on such a camera
    // (ExtractedCamera::depthOfFieldSkipped). Motion blur and temporal anti-aliasing compare the depths of neighbouring
    // pixels to tell which is in front, and may tell it wrongly where they are nearly alike.
    std::optional<Math::Plane> nearClipPlane = std::nullopt;
};

// One world unit is one logical pixel (times OrthographicProjection::scale).
struct ScalingWindowSize final {};
// The area shown, in world units, whatever the target's size (it stretches).
struct ScalingFixed final {
    float width = 1.0F;
    float height = 1.0F;
};
using ScalingMode = std::variant<ScalingWindowSize, ScalingFixed>;

struct OrthographicProjection final {
    float nearClip = 0.0F;
    float farClip = 1000.0F;
    // Where the camera sits in the area: (0.5, 0.5) its centre, (0, 0) its bottom-left corner.
    Math::Vec2 viewportOrigin{0.5F, 0.5F};
    ScalingMode scalingMode = ScalingWindowSize{};
    float scale = 1.0F;

    // A 2D camera's default: near and far swapped (nearClip 1000, farClip -1000), so a larger z is nearer and is
    // drawn in front, as in Bevy 2D (the user's choice (b), declaration section 13).
    [[nodiscard]] static OrthographicProjection Default2d() noexcept {
        OrthographicProjection projection;
        projection.nearClip = 1000.0F;
        projection.farClip = -1000.0F;
        return projection;
    }
};

// The camera shows a picture of this aspect (width : height) whatever the target's shape: the viewport used
// (ComputedCamera::viewport) is the largest rectangle of this aspect centred in the camera's area (its viewport, or
// the whole target); the rest of the target is left to the clear (black bars above and below, or left and right).
// With ScalingFixed of the same size, a fixed-resolution game (1280 x 720, say) is scaled without
// stretching. The author's Camera::viewport is not changed: it is hashed, and the window's size differs between
// machines. Optional; Bevy has none (an author sets Camera::viewport), Godot's stretch aspect "keep" is the same
// rule. A width or height that is not positive and finite leaves the camera not valid.
struct Letterbox final {
    float width = 16.0F;
    float height = 9.0F;
};

// Bevy's Projection::default is the perspective one.
using Projection = std::variant<PerspectiveProjection, OrthographicProjection>;

// Markers: their initial values give Camera and the Projection of a 2D (orthographic, Default2d) or a 3D
// (perspective) camera. Put one of them, not both.
struct Camera2d final {
    static constexpr bool kInSummary = false;
};
struct Camera3d final {
    static constexpr bool kInSummary = false;
};

// Derived, written only by the camera Module (CM-3).
struct ComputedCamera final {
    // Not in the World summary: derived (CM-3, CM-7).
    static constexpr bool kInSummary = false;
    // The target size is known and the viewport size is not zero.
    bool valid = false;
    Math::Vec2i targetPhysicalSize{};
    // Physical pixels per logical pixel.
    float scaleFactor = 1.0F;
    // The viewport used (the whole target when Camera has none), clamped into the target.
    Viewport viewport{};
    Math::Matrix4 clipFromView{};
    // clipFromView as it is without PerspectiveProjection::nearClipPlane (the same one when there is none): for what
    // needs the shape of the view alone (the shadow cascades' slices, the sky's directions), as Bevy's
    // get_frustum_corners does not look at its near_clip_plane.
    Math::Matrix4 ordinaryClipFromView{};
};

// Derived from ComputedCamera and the camera entity's GlobalTransform, written only by the camera Module after the
// transform propagation (CM-7; Bevy's Frustum, which update_frusta writes after TransformSystems::Propagate,
// bevy_camera/src/visibility/mod.rs:503-507,627). World to clip space is made here once: visibility's frustum and the
// render pipelines' passes take clipFromWorld, the 3D pipeline's distances viewFromWorld. ComputedCamera stays the
// projection and the target alone (as Bevy's Camera::computed).
struct CameraView final {
    static constexpr bool kInSummary = false;
    // The camera is valid (ComputedCamera::valid) and its view point has an inverse.
    bool valid = false;
    Math::Matrix4 viewFromWorld{};
    Math::Matrix4 clipFromWorld{};
};

// The CameraView of a camera with these derived values at this view point: valid only when computed is valid and the
// view point has an inverse (else every matrix is the identity). A pure function, as Compute.
[[nodiscard]] CameraView ViewOf(const ComputedCamera& computed, const Transform::GlobalTransform& view);

struct TargetSize final {
    Math::Vec2i physicalSize{};
    float scaleFactor = 1.0F;
};

// Bit by bit (a NaN does not make two sizes differ every frame).
[[nodiscard]] bool SameTargetSize(const TargetSize& a, const TargetSize& b) noexcept;

// Resource: target id -> its size. A copy of what the window (and render, for textures) own, kept to compute the
// projections and nothing else (CM-5). Written by authors, tests and, later, the glue batch W decides on.
class CameraTargetSizes final {
public:
    // Not in the World summary: a copy of the window's size, which differs between machines; not state two runs must
    // agree on (as net's Peer and AssetView; CM-5).
    static constexpr bool kInSummary = false;
    void Set(CameraTarget target, TargetSize size);
    void Remove(CameraTarget target);
    [[nodiscard]] const TargetSize* Find(CameraTarget target) const;

private:
    // Ordered by id.
    std::vector<std::pair<std::uint32_t, TargetSize>> sizes_;
};

// The one way an owner's glue writes a size (window_camera for the main target, world_render for render targets;
// CM-5): only when it differs bit by bit, so CameraTargetSizes is marked changed only when a size changed.
void WriteTargetSize(Kernel::ResMut<CameraTargetSizes>& sizes, CameraTarget target, const TargetSize& size);
// The same for taking a size away: only when there is one.
void RemoveTargetSize(Kernel::ResMut<CameraTargetSizes>& sizes, CameraTarget target);

enum class ViewportConversionFailureCode : std::uint8_t {
    NoViewportSize = 1,
    PastNearPlane,
    PastFarPlane,
    InvalidData,
};

[[nodiscard]] constexpr std::string_view ToString(const ViewportConversionFailureCode code) noexcept {
    switch (code) {
    case ViewportConversionFailureCode::NoViewportSize: return "NoViewportSize";
    case ViewportConversionFailureCode::PastNearPlane: return "PastNearPlane";
    case ViewportConversionFailureCode::PastFarPlane: return "PastFarPlane";
    case ViewportConversionFailureCode::InvalidData: return "InvalidData";
    }
    return "Unknown";
}

// E2: this conversion was not made; everything else is healthy (N25). The message is empty: the code says
// why, and a conversion made every frame (a name tag over a player behind the camera) allocates nothing.
using ViewportConversionFailure = Base::Error<ViewportConversionFailureCode>;
static_assert(Base::CodedError<ViewportConversionFailure>);

// The derived values of one camera, the function UpdateCameras writes ComputedCamera with: the viewport clamped
// into the target, the projection (perspective: the viewport's aspect; orthographic: Bevy's ScalingMode on the
// logical viewport size, scale and viewportOrigin). valid is false when size is null, its scale factor is not
// positive, the viewport size is zero or its nearClipPlane leaves nothing to see. A pure function: a caller that needs the values of a camera that is not
// in a World (a tool's preview, a test) calls it; it writes nothing.
// letterbox: the camera's Letterbox, or null.
[[nodiscard]] ComputedCamera Compute(const Camera& camera, const Projection& projection, const TargetSize* size,
                                     const Letterbox* letterbox = nullptr);

// Bevy's world_to_viewport: the point's position in the target's logical pixels. NDC depth below 0 is PastNearPlane,
// above 1 PastFarPlane; a point behind a perspective camera is PastFarPlane (as in Bevy).
[[nodiscard]] Base::Result<Math::Vec2, ViewportConversionFailure> WorldToViewport(
    const ComputedCamera& camera, const Transform::GlobalTransform& view, Math::Vec3 world);
// Bevy's viewport_to_world: the ray from the near plane through the position (direction as far as the plane at farClip,
// not normalized). PastNearPlane: a nearClipPlane leaves nothing to see there (its near plane, behind the eye or beyond
// farClip on that line).
[[nodiscard]] Base::Result<Math::Ray, ViewportConversionFailure> ViewportToWorld(
    const ComputedCamera& camera, const Transform::GlobalTransform& view, Math::Vec2 position);
// Bevy's viewport_to_world_2d: the position on the near plane, x and y.
[[nodiscard]] Base::Result<Math::Vec2, ViewportConversionFailure> ViewportToWorld2d(
    const ComputedCamera& camera, const Transform::GlobalTransform& view, Math::Vec2 position);

// The author's values, field by field.
inline void HashValue(Kernel::Hasher& h, const Viewport& v) {
    Kernel::HashValue(h, v.position.x);
    Kernel::HashValue(h, v.position.y);
    Kernel::HashValue(h, v.size.x);
    Kernel::HashValue(h, v.size.y);
    Kernel::HashValue(h, v.minDepth);
    Kernel::HashValue(h, v.maxDepth);
}
inline void HashValue(Kernel::Hasher& h, const Camera& v) {
    Kernel::HashValue(h, v.order);
    Kernel::HashValue(h, v.active);
    Kernel::HashValue(h, v.viewport.has_value());
    if (v.viewport) HashValue(h, *v.viewport);
}
inline void HashValue(Kernel::Hasher& h, const CameraTarget& v) { Kernel::HashValue(h, v.id); }
inline void HashValue(Kernel::Hasher& h, const Projection& v) {
    Kernel::HashValue(h, static_cast<std::uint64_t>(v.index()));
    if (const auto* p = std::get_if<PerspectiveProjection>(&v)) {
        Kernel::HashValue(h, p->verticalFov);
        Kernel::HashValue(h, p->nearClip);
        Kernel::HashValue(h, p->farClip);
        Kernel::HashValue(h, p->nearClipPlane.has_value());
        if (p->nearClipPlane) {
            Kernel::HashValue(h, p->nearClipPlane->normal.x);
            Kernel::HashValue(h, p->nearClipPlane->normal.y);
            Kernel::HashValue(h, p->nearClipPlane->normal.z);
            Kernel::HashValue(h, p->nearClipPlane->distance);
        }
    } else if (const auto* o = std::get_if<OrthographicProjection>(&v)) {
        Kernel::HashValue(h, o->nearClip);
        Kernel::HashValue(h, o->farClip);
        Kernel::HashValue(h, o->viewportOrigin.x);
        Kernel::HashValue(h, o->viewportOrigin.y);
        Kernel::HashValue(h, static_cast<std::uint64_t>(o->scalingMode.index()));
        if (const auto* f = std::get_if<ScalingFixed>(&o->scalingMode)) {
            Kernel::HashValue(h, f->width);
            Kernel::HashValue(h, f->height);
        }
        Kernel::HashValue(h, o->scale);
    }
}
inline void HashValue(Kernel::Hasher& h, const Letterbox& v) {
    Kernel::HashValue(h, v.width);
    Kernel::HashValue(h, v.height);
}

} // namespace GYO::Engine::Camera
