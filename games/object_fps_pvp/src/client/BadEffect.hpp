#pragma once

// The bad effect the own player just got, for what tells it: the line under the crosshair (HudView) and its sound
// (PlaySounds). Judged in one place, so that both tell the same.

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace object_fps_pvp::client {

// Frame World. Just got is one its body did not have in the frame before: got again while it is there is none, nor what it
// has when it is first seen (it entered, or its connection came back).
struct BadEffect final {
    static constexpr bool kInSummary = false;
    // One since the last frame: true for that frame alone.
    bool now = false;
    // The last one got, as long as the body has it: which (an index into GameRules::effects), and when it was seen.
    struct Got final {
        std::uint16_t effect = 0;
        GYO::Engine::WorldTime::Nanoseconds at = 0;
    };
    std::optional<Got> last;
};

// The System that follows it, as an order target: what reads it runs after.
struct FollowBadEffectSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.FollowBadEffect";
};

// The game screen: the resource and its System (Main/Update).
void BuildBadEffect(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::client
