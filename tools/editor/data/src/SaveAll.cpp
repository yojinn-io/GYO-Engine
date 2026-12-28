#include "editor/data/SaveAll.hpp"

#include "editor/data/Batch.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace editor::data {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

using Requests = std::map<std::string, SaveRequest, std::less<>>;

// The files an index of the kind names, as it writes them; none when it is not one.
std::optional<std::vector<std::string>> NamesIn(const std::string& text, const RecordKind& kind) {
    const auto file = FileContent::Read(text, kind.index);
    if (!file) return std::nullopt;
    const auto listed = detail::RequireArray((*file)->Data(), kind.member, kind.index);
    if (!listed) return std::nullopt;
    std::vector<std::string> names;
    for (const auto value : *listed) {
        if (const auto name = value.AsString()) names.emplace_back(*name);
    }
    return names;
}

// What was done to the index of a kind; none when nothing was, or it cannot be told.
std::optional<IndexEdit> EditOf(const Requests& requests, const RecordKind& kind, const Project& project) {
    const auto request = requests.find(kind.index);
    if (request == requests.end() || !request->second.document.was) return std::nullopt;
    auto base = NamesIn(*request->second.document.was, kind);
    auto mine = NamesIn(request->second.document.text, kind);
    auto text = ReadText(project.PathOf(kind.index));
    if (!base || !mine || !text) return std::nullopt;
    return IndexEdit{kind.name, std::move(*text), std::move(*base), std::move(*mine)};
}

// Reads the draft there, unless there is a request for the file already.
void AddDraft(Requests& requests, const Workspace& workspace, const std::string& path, Problems* const unread) {
    if (requests.contains(path)) return;
    auto draft = workspace.Read(KeptKind::Draft, path);
    if (draft && *draft) requests.emplace(path, SaveRequest{path, std::move(**draft)});
    if (!draft && unread != nullptr) {
        unread->push_back({.path = path, .message = Phrase{"save.unread_backup", {{"file", workspace.PathOf(KeptKind::Draft, path)}}},
                           .detail = Base::Describe(draft.error())});
    }
}

void AddDrafts(Requests& requests, const Records& records, const Workspace& workspace, Problems* const unread) {
    for (const RecordKind& kind : records.Kinds().records) {
        AddDraft(requests, workspace, kind.index, unread);
        if (const auto* const entries = records.Of(kind.name)) {
            for (const Entry& entry : *entries) AddDraft(requests, workspace, entry.path, unread);
        }
        const auto index = requests.find(kind.index);
        const auto mine = index == requests.end() ? std::nullopt : NamesIn(index->second.document.text, kind);
        if (!mine) continue;
        for (const std::string& name : *mine) {
            if (const auto path = Asset::ResolveReferencePath(kind.index, name)) AddDraft(requests, workspace, *path, unread);
        }
    }
    for (const MapEntry& map : records.Game().maps) {
        if (map.scene) AddDraft(requests, workspace, *map.scene, unread);
    }
}

// Asks until what is left may go. Which answer was the last with each file in it goes into answers.
void AskAbout(Batch& batch, const PendingSave::Ask& ask, std::map<std::string, Result<CheckAnswer>>& answers) {
    std::optional<CheckAnswer> disk;
    const auto unanswered = [&](const Error& error) {
        batch.HoldAll({error.code == ErrorCode::NotBuilt ? "save.draft_not_built" : "save.draft_no_answer", {}});
    };
    for (auto going = batch.Going(); !going.empty(); going = batch.Going()) {
        const auto said = ask(going);
        for (const Candidate& one : going) answers.insert_or_assign(one.path, said);
        if (!said) return unanswered(said.error());
        // Only what is wrong needs to be told from what was before.
        const bool wrong = std::ranges::any_of(said->problems, [](const Problem& one) { return one.severity == Severity::Error; });
        if (wrong && !disk) {
            auto now = ask({});
            if (!now) return unanswered(now.error());
            disk = std::move(*now);
        }
        if (!batch.Judge(disk.value_or(CheckAnswer{}), *said)) return;
    }
}

} // namespace

std::vector<SaveRequest> Drafts(const Records& records, const Workspace& workspace, Problems* const unread) {
    Requests requests;
    AddDrafts(requests, records, workspace, unread);
    std::vector<SaveRequest> drafts;
    for (auto& [path, request] : requests) drafts.push_back(std::move(request));
    return drafts;
}

SavePlan PlanSave(const std::shared_ptr<const Project>& project, const Workspace& workspace, const std::vector<SaveRequest>& given,
                  const PendingSave::Ask& ask) {
    SavePlan plan;
    Requests requests;
    for (const SaveRequest& one : given) requests.emplace(one.contentPath, one);
    AddDrafts(requests, Records::Read(project), workspace, nullptr);
    for (const auto& [path, request] : requests) {
        if (std::ranges::find(given, path, &SaveRequest::contentPath) == given.end()) plan.drafts.push_back(request);
    }

    // The versions before what is read by them: a change between the two is found before anything is written.
    const auto version = [&](const std::string& path) {
        auto there = VersionOfFile(project->PathOf(path));
        if (there) plan.there.insert_or_assign(path, *there);
        return there;
    };
    if (const auto listed = Asset::ReadContent(project->content)) {
        for (const std::string& catalog : listed->manifest.catalogs) static_cast<void>(version(catalog));
    }
    std::vector<IndexEdit> indexes;
    std::vector<Part> parts;
    for (const RecordKind& kind : project->description.records) {
        if (requests.contains(kind.index)) static_cast<void>(version(kind.index));
        auto edit = EditOf(requests, kind, *project);
        if (!edit) continue;
        for (const std::string& name : edit->base) {
            const auto path = Asset::ResolveReferencePath(kind.index, name);
            if (!path || std::ranges::find(edit->mine, name) != edit->mine.end()) continue;
            if (const auto there = version(*path); there && *there) parts.push_back({*path, {}});
        }
        indexes.push_back(std::move(*edit));
    }
    std::set<std::string> isIndex;
    for (const RecordKind& kind : project->description.records) isIndex.insert(kind.index);
    for (const auto& [path, request] : requests) {
        if (request.isInFile || isIndex.contains(path)) continue;
        const auto there = version(path);
        Part part{path, request.document.text};
        if (!there) part.held = {"save.draft_not_reached", {{"path", path}}};
        // One that already says the same was written by a save that did not get to drop its draft.
        else if (*there != request.document.base && *there != VersionOf(request.document.text)) part.held = {"save.changed_outside", {}};
        parts.push_back(std::move(part));
    }

    auto catalogs = Asset::ReadContent(project->content);
    Batch batch(Records::Read(project), catalogs ? std::move(*catalogs) : Asset::Content{}, std::move(parts), indexes);
    std::map<std::string, Result<CheckAnswer>> answers;
    AskAbout(batch, ask, answers);

    for (Part& part : batch.Writes()) plan.writes.push_back({std::move(part.path), std::move(part.text)});
    for (const auto& [path, request] : requests) {
        if (request.isInFile) continue;
        SaveOutcome outcome{SaveState::Saved, {"save.done", {}}, VersionOf(request.document.text)};
        if (const auto answer = answers.find(path); answer != answers.end()) outcome.answer = answer->second;
        const auto held = std::ranges::find(batch.Held(), path, &HeldPart::path);
        if (held != batch.Held().end()) {
            outcome.state = held->why.word == "save.changed_outside" ? SaveState::ChangedOutside : SaveState::Draft;
            outcome.why = held->why;
            outcome.problems = held->problems;
            outcome.base = request.document.base;
        }
        plan.files.emplace(path, std::move(outcome));
    }
    // An index is in the game's files once everything that was put in it or taken out is.
    for (const RecordKind& kind : project->description.records) {
        const auto outcome = plan.files.find(kind.index);
        if (outcome == plan.files.end()) continue;
        const auto edit = std::ranges::find(indexes, kind.name, &IndexEdit::kind);
        if (edit == indexes.end()) {
            outcome->second = {SaveState::Draft, {"save.draft_not_reached", {{"path", kind.index}}}, requests.at(kind.index).document.base};
            continue;
        }
        std::string text = edit->text;
        for (const SavePlan::Write& write : plan.writes) {
            if (write.path == kind.index && write.text) text = *write.text;
        }
        outcome->second.base = VersionOf(text);
        for (const HeldPart& held : batch.Held()) {
            const auto isIn = [&](const std::vector<std::string>& names) {
                return std::ranges::any_of(names, [&](const std::string& name) { return Asset::ResolveReferencePath(kind.index, name) == held.path; });
            };
            if (isIn(edit->base) == isIn(edit->mine)) continue;
            outcome->second.state = SaveState::Draft;
            outcome->second.why = {"save.draft_waits", {{"file", held.path}}};
            outcome->second.base = requests.at(kind.index).document.base;
        }
    }
    return plan;
}

} // namespace editor::data
