#pragma once

// The portal_view Module (docs/architecture/target/v2/portal-view.zh-Hant.md, Design Invariants PV-1 to PV-4): what a camera
// sees through the World's portals. For each PortalViewer and each portal it keeps
// - a camera at the other end, where the viewer's would be had it gone through (Portal::Passage), drawing before the viewer
//   on a render target of the viewer's size; what lies between it and the opening it looks out of is cut away
//   (PerspectiveProjection::nearClipPlane);
// - a surface in the opening that shows the picture where it lies on the screen (Render::ScreenTextureMaterial): a shallow
//   box, not a sheet, as a sheet is not seen from its own plane, where the viewer is just before it goes through.
// After Bevy's mirror example (examples/3d/mirror.rs), which does it by hand for one mirror.
//
// The author:
// - puts PortalViewer on a perspective Camera3d that is no PortalCamera, no scale on it nor on its parents, and moves it
//   and the portals before UpdateSet;
// - gives it a layer no other camera draws (surfaceLayer);
// - leaves the space behind each opening empty, as deep as kOrdinaryWithin and as surfaceDepth;
// - puts something plain behind the surface, which is what is seen of a portal by every other camera, by a portal's camera
//   (a portal seen through a portal is not followed further) and by the viewer itself in the frame a view is made in;
// - finds a portal that leads nowhere by Portal::PassageFrom when it loads it: here such a portal is off, and says nothing;
// - in a World that is rolled back, puts Rollback::KeepThroughRollback on each PortalCamera and its surface: a rollback to
//   before they were made takes them away, and they are made again, with the plain thing seen for that frame.

#include <cstdint>
#include <string>
#include <string_view>

#include "engine/kernel/Declarations.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::PortalView {

// On a camera: it sees through the portals.
struct PortalViewer final {
    static constexpr bool kInSummary = false;
    // What is seen on the other side (Render::RenderLayers of the portals' cameras): the World, without what belongs to the
    // viewer alone, such as the weapon in its hands.
    std::uint32_t layers = 1;
    // The layer (one bit) the surfaces are on: in the viewer's own RenderLayers and in no other camera's, since a surface
    // shows a picture made for this viewer's place. While the viewer does not draw it, no portal is drawn. The portals'
    // cameras never draw it, in layers or not.
    std::uint32_t surfaceLayer = 0;
    // How far behind the opening's plane the surface goes: more than the viewer's near plane reaches at its corners. Nearer
    // than that plane every depth is the same, and what is behind the surface could be drawn over it.
    float surfaceDepth = 0.2F;
};

// On each camera the Module made, for an author that dresses its cameras (a sky, a fog, how light becomes colour: Exposure,
// Tonemapping, ColorGrading). The Module writes its Camera, CameraTarget, Projection, Transform and RenderLayers, and gives
// it the viewer's Msaa, Letterbox and ClearColorConfig (the World's ClearColor where the viewer clears nothing); the rest
// of it is the author's.
struct PortalCamera final {
    static constexpr bool kInSummary = false;
    Kernel::EntityId viewer = 0;
    Kernel::EntityId portal = 0;
    // The surface that shows its picture.
    Kernel::EntityId surface = 0;
};

// Within this distance of an opening (not of its plane) its camera looks through an ordinary near plane: one through an
// opening this near the eye leaves the depths behind it too coarse (as Sebastian Lague's portals do). Nothing may then
// stand between the two.
inline constexpr float kOrdinaryWithin = 0.2F;

// Where UpdatePortalViews runs (WorldDescription::options; none given: the default skeleton): transform's and camera's
// schedule and stage, as it is ordered before both.
struct PortalViewOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::postUpdate);
};

// The public set of the update, before transform's PropagateSet and camera's UpdateSet: the picture is of the viewer's
// place in this frame, not the last one's.
struct UpdateSet final : Kernel::SetLabel {
    static constexpr std::string_view kName = "PortalViewUpdate";
};

class PortalViewModule final : public Orchestration::Module {
public:
    PortalViewModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::PortalView
