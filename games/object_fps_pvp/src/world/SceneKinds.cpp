#include "object_fps_pvp/world/SceneKinds.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/Targets.hpp"

#include <utility>

namespace object_fps_pvp::world {

const std::vector<SceneKind>& SceneKinds() {
    static const std::vector<SceneKind> kinds{DoorsKind(), TargetsKind(), PickupsKind(), MerchantsKind(), StashKind(), DeployKind()};
    return kinds;
}

TimelineSeconds KnownTimelines(std::vector<TimelineLength> timelines) {
    return [timelines = std::move(timelines)](const std::string_view id, std::string& error) -> std::optional<float> {
        for (const TimelineLength& timeline : timelines) {
            if (timeline.id == id) return timeline.seconds;
        }
        error = "the content has no timeline '" + std::string(id) + "'";
        return std::nullopt;
    };
}

} // namespace object_fps_pvp::world
