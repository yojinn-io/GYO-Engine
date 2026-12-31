#include "editor/level/MapChange.hpp"

#include "editor/foundation/Files.hpp"

#include "asset_builder/CatalogEdits.hpp"

#include "engine/asset/Catalog.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string_view>
#include <utility>

namespace editor::level {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

template <class E>
auto NotRegistered(const E& cause) {
    return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the asset catalog cannot take it", Base::Describe(cause)));
}

} // namespace

std::vector<std::string> DraftsOf(const Workspace& workspace, const std::span<const std::string> paths) {
    std::vector<std::string> drafts;
    // One that cannot be read is one.
    std::ranges::copy_if(paths, std::back_inserter(drafts), [&](const std::string& path) {
        const auto draft = VersionOfFile(workspace.PathOf(KeptKind::Draft, path));
        return !draft || *draft;
    });
    return drafts;
}

Problem SaveFirst(const std::vector<std::string>& files) { return {.message = Phrase{"maps.save_first", {{"files", Listed(files)}}}}; }

Result<Problems> WrongWith(const MapChange& change, const PendingSave::Ask& ask) {
    std::vector<Candidate> candidates;
    for (const std::vector<SavePlan::Write>* const writes : {&change.files, &change.lists, &change.unlisted}) {
        for (const SavePlan::Write& write : *writes) {
            if (write.text) candidates.push_back({write.path, *write.text});
        }
    }
    if (candidates.empty()) return Problems{};
    const auto said = ask(candidates);
    if (!said) return Base::Err(said.error());
    Problems wrong = said->problems;
    std::erase_if(wrong, [](const Problem& problem) { return problem.severity != Severity::Error; });
    const auto missed = std::ranges::find_if(candidates, [&](const Candidate& one) { return !said->Checked(one.path); });
    if (missed != candidates.end()) {
        // The game stopped at something wrong before it, which is told with it.
        wrong.insert(wrong.begin(), Problem{.message = Phrase{"maps.not_reached", {{"file", missed->path}}}});
    } else {
        const auto isElsewhere = [&](const Problem& problem) { return std::ranges::find(candidates, problem.path, &Candidate::path) == candidates.end(); };
        if (std::ranges::none_of(wrong, isElsewhere)) return wrong;
        // The game stops at the first of a folder that is wrong: nobody knows what is wrong after it, with a list of that
        // folder changed.
        const auto folderOf = [](const std::string_view path) { return path.substr(0, path.rfind('/') + 1); };
        const auto hidesMore = [&](const Problem& problem) {
            return std::ranges::any_of(change.unlisted, [&](const SavePlan::Write& list) { return folderOf(list.path) == folderOf(problem.path); });
        };
        const auto before = ask({});
        if (!before) return Base::Err(before.error());
        std::erase_if(wrong, [&](const Problem& problem) {
            const auto isIt = [&](const Problem& one) {
                return one.severity == Severity::Error && one.path == problem.path && one.object == problem.object && one.member == problem.member && one.detail == problem.detail;
            };
            return isElsewhere(problem) && !hidesMore(problem) && std::ranges::any_of(before->problems, isIt);
        });
    }
    return wrong;
}

Result<std::vector<FileStep>> StepsOf(const MapChange& change, const Project& project, const Workspace& workspace, const std::span<const Candidate> open) {
    for (const auto& [path, version] : change.there) {
        const auto now = VersionOfFile(project.PathOf(path));
        if (!now) return Base::Err(now.error());
        if (*now != version) return Base::Err(Error::Make(ErrorCode::ChangedOutside, "it has changed meanwhile", path));
    }
    const auto catalogs = Asset::ReadContent(project.content);
    if (!catalogs) return NotRegistered(catalogs.error());
    const auto without = asset_builder::PlanCatalogEdits(*catalogs, {}, change.deregistered);
    if (!without) return NotRegistered(without.error());
    const auto with = asset_builder::PlanCatalogEdits(without->planned, change.registrations);
    if (!with) return NotRegistered(with.error());
    const auto after = asset_builder::PlanCatalogEdits(with->planned, {}, change.outdated);
    if (!after) return NotRegistered(after.error());
    for (std::size_t at = 0; at < with->registrations.size(); ++at) {
        const auto& before = with->registrations[at].previousPath;
        if (before) return Base::Err(Error::Make(ErrorCode::ChangedOutside, "the id is of another file by now", change.registrations[at].id + " " + *before));
    }

    std::vector<FileStep> steps;
    const auto registered = [&](const asset_builder::CatalogPlan& plan) {
        for (const asset_builder::CatalogEdit& edit : plan.edits) steps.push_back({project.PathOf(edit.contentPath), edit.text});
    };
    const auto write = [&](const std::vector<SavePlan::Write>& writes) {
        for (const SavePlan::Write& one : writes) steps.push_back({project.PathOf(one.path), one.text});
    };
    const auto keptIn = [&](const char* const folder, const std::string& name) { return change.removed + "/_editor/" + folder + "/" + name; };
    const auto moveKept = [&](const KeptKind kind, const char* const folder, const std::string& name) {
        const std::string from = workspace.PathOf(kind, name);
        const auto there = VersionOfFile(from);
        if (!there || *there) steps.push_back({keptIn(folder, name), {}, from});
    };
    for (const std::string& path : change.gone) {
        const auto unsaved = std::ranges::find(open, path, &Candidate::path);
        if (unsaved != open.end() && VersionOf(unsaved->text) != change.there.at(path)) steps.push_back({keptIn("unsaved", path), unsaved->text});
    }
    write(change.unlisted);
    registered(*without);
    for (const std::string& path : change.gone) {
        moveKept(KeptKind::Draft, "drafts", path);
        for (const std::string& backup : workspace.AllOf(KeptKind::Backup, path)) moveKept(KeptKind::Backup, "backups", backup);
    }
    for (const MapChange::Move& move : change.aside) steps.push_back({move.to, {}, move.from});
    write(change.files);
    registered(*with);
    write(change.lists);
    registered(*after);
    write(change.last);
    return steps;
}

Result<void> Do(const std::span<const FileStep> steps) {
    for (const FileStep& step : steps) {
        auto done = !step.from.empty() ? MoveReplacing(step.from, step.path) : step.text ? WriteTextReplacing(step.path, *step.text) : RemoveIfPresent(step.path);
        if (!done) return done;
    }
    return {};
}

} // namespace editor::level
