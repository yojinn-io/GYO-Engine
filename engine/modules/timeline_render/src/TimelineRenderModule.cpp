#include "engine/timeline_render/TimelineRenderModule.hpp"

#include "engine/render/Drawables.hpp"
#include "engine/world_timeline/WorldTimelineModule.hpp"

namespace GYO::Engine::TimelineRender {

namespace {

struct FocalDistanceKind final {
    static constexpr std::string_view kName = kFocalDistanceKind;
    using Value = float;
    using Target = Render::DepthOfField;
    static bool Write(Render::DepthOfField& target, const float& distance) {
        target.focalDistance = distance;
        return true;
    }
};

struct ApertureFStopsKind final {
    static constexpr std::string_view kName = kApertureFStopsKind;
    using Value = float;
    using Target = Render::DepthOfField;
    static bool Write(Render::DepthOfField& target, const float& fStops) {
        target.apertureFStops = fStops;
        return true;
    }
};

} // namespace

void TimelineRenderModule::Build(Orchestration::WorldSetup& setup) {
    WorldTimeline::RegisterTimelineKind<FocalDistanceKind>(setup);
    WorldTimeline::RegisterTimelineKind<ApertureFStopsKind>(setup);
}

} // namespace GYO::Engine::TimelineRender
