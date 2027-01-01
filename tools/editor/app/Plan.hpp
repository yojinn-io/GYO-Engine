#pragma once

#include "editor/assets/Soundings.hpp"
#include "editor/data/SaveAll.hpp"

namespace editor::app {

// As every save of the editor goes: what the workspaces know that is wrong is said with the game's answer.
[[nodiscard]] inline SavePlan PlanChecked(const std::shared_ptr<const Project>& project, const Workspace& workspace, const std::vector<SaveRequest>& requests,
                                          const PendingSave::Ask& ask) {
    return data::PlanSave(project, workspace, requests, assets::Checking(project, ask));
}

} // namespace editor::app
