#pragma once

#include "editor/data/Records.hpp"
#include "editor/foundation/Saving.hpp"

#include <memory>
#include <vector>

namespace editor::data {

// The drafts of the project's files, open somewhere or not; one that cannot be read is in unread. An index that others
// have changed since is no other version of it: Kept::was tells what is to be put in and taken out.
[[nodiscard]] std::vector<SaveRequest> Drafts(const Records& records, const Workspace& workspace, Problems* unread = nullptr);

// PendingSave::Plan: the documents and every other draft, as Batch puts them together.
[[nodiscard]] SavePlan PlanSave(const std::shared_ptr<const Project>& project, const Workspace& workspace, const std::vector<SaveRequest>& requests,
                                const PendingSave::Ask& ask);

} // namespace editor::data
