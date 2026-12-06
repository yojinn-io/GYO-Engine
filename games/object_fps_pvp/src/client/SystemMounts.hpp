#pragma once

// Where a System of the Client's game screen runs: one mount of the default skeleton's frame schedule, with its order
// and run conditions, or a state's enter or exit schedule.

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/state_machine/Names.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

// Adds a mount of a schedule's stage to the options.
inline void Mount(GYO::Kernel::SystemOptions& options, const std::string_view schedule, const std::string_view stage) {
    GYO::Kernel::Mount mount;
    mount.schedule = std::string(schedule);
    mount.stage = std::string(stage);
    options.mounts.push_back(std::move(mount));
}

// A System in a stage of the frame schedule, after the given Systems, on the given run conditions.
[[nodiscard]] inline GYO::Kernel::SystemOptions InFrame(std::string name, const std::string_view stage,
                                                        std::vector<GYO::Kernel::OrderTarget> after = {},
                                                        std::vector<GYO::Kernel::ConditionRef> conditions = {}) {
    GYO::Kernel::SystemOptions options;
    options.name = std::move(name);
    Mount(options, GYO::Engine::Orchestration::DefaultSchedules::frame, stage);
    options.mounts.front().after = std::move(after);
    options.mounts.front().conditions = std::move(conditions);
    return options;
}

// A System in Main/Update.
[[nodiscard]] inline GYO::Kernel::SystemOptions InUpdate(std::string name, std::vector<GYO::Kernel::OrderTarget> after = {},
                                                         std::vector<GYO::Kernel::ConditionRef> conditions = {}) {
    return InFrame(std::move(name), GYO::Engine::Orchestration::DefaultSchedules::update, std::move(after), std::move(conditions));
}

// A System of a state's enter or exit schedule (StateMachine's EnterScheduleName, ExitScheduleName).
[[nodiscard]] inline GYO::Kernel::SystemOptions OnState(std::string name, const std::string_view schedule) {
    GYO::Kernel::SystemOptions options;
    options.name = std::move(name);
    Mount(options, schedule, GYO::Engine::StateMachine::kEnterExitStage);
    return options;
}

} // namespace object_fps_pvp::client
