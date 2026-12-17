#pragma once

// timeline_render (docs/architecture/target/v2/render-pipeline-g-declaration.zh-Hant.md section 3; timeline.zh-Hant.md
// section 4.2): the glue between world_timeline and render, as timeline_model is between world_timeline and model.
// Curve tracks of float that write the bound camera's DepthOfField (render's Drawables.hpp): kFocalDistanceKind its
// focalDistance (a pull of focus), kApertureFStopsKind its apertureFStops. A bound entity without a DepthOfField is
// that track's NoTarget, as camera.fov on an orthographic camera. They write on the frames world_timeline's
// TimelineStatus::writing says (its kinds' Systems, RegisterTimelineKind). The gyo.timeline format does not change: a
// kind is a name. The World needs world_timeline and world_render (which registers DepthOfField).

#include <string_view>

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::TimelineRender {

// The kind names of the float curves that write a DepthOfField's focal distance and aperture.
inline constexpr std::string_view kFocalDistanceKind = "depthOfField.focalDistance";
inline constexpr std::string_view kApertureFStopsKind = "depthOfField.apertureFStops";

class TimelineRenderModule final : public Orchestration::Module {
public:
    TimelineRenderModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::TimelineRender
