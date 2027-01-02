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

// What was done to the index of a kind; none when nothing was, or it cannot be told. Nothing, but its order may have to
// follow, when one of its files has a request.
std::optional<IndexEdit> EditOf(const Requests& requests, const RecordKind& kind, const Records& now) {
    auto text = ReadText(now.Game().PathOf(kind.index));
    if (const auto request = requests.find(kind.index); request != requests.end()) {
        const Kept& mine = request->second.document;
        auto names = NamesIn(mine.text, kind);
        if (!names) return std::nullopt;
        // One that names the same already was written by a save that did not get to drop its draft.
        const auto there = text ? NamesIn(*text, kind) : std::nullopt;
        const bool changed = text && VersionOf(*text) != mine.base && !(there && std::ranges::is_permutation(*there, *names));
        return IndexEdit{kind.name, text ? std::move(*text) : std::string(), std::move(*names), changed};
    }
    const auto* const entries = now.Of(kind.name);
    if (!kind.referencedFirst || entries == nullptr || !text) return std::nullopt;
    if (std::ranges::none_of(*entries, [&](const Entry& entry) { return requests.contains(entry.path); })) return std::nullopt;
    std::vector<std::string> names;
    for (const Entry& entry : *entries) names.push_back(entry.name);
    return IndexEdit{kind.name, std::move(*text), std::move(names)};
}

// Reads the draft there, unless there is a request for the file already.
void AddDraft(Requests& requests, const Workspace& workspace, const std::string& path, Problems* const unread) {
    if (requests.contains(path)) return;
    auto draft = workspace.Read(KeptKind::Draft, path);
    if (draft && *draft) requests.emplace(path, SaveRequest{path, std::move(**draft)});
    if (!draft && unread != nullptr) {
        unread->push_back({.path = path, .message = Phrase{"save.unread_draft", {{"file", workspace.PathOf(KeptKind::Draft, path)}}},
                           .detail = Base::Describe(draft.error())});
    }
}

void AddDrafts(Requests& requests, const Records& records, const Workspace& workspace, Problems* const unread) {
    for (const RecordKind& kind : records.Kinds().records) {
        if (!kind.IsOneFile()) AddDraft(requests, workspace, kind.index, unread);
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
    // The file that names the two others is always registered; those are perhaps only drafts yet.
    const auto content = Asset::ReadContent(records.Game().content);
    for (const Asset::Catalog& catalog : content ? content->catalogs : std::vector<Asset::Catalog>()) {
        for (const Asset::CatalogEntry& asset : catalog.assets) {
            const auto files = records.Kinds().SoundingWith(asset.path);
            if (!files) continue;
            for (const std::string& path : {files->from, files->markers.path, files->sounds.path}) AddDraft(requests, workspace, path, unread);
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
        // Only what is wrong in other files needs to be told from what was before.
        const auto isOther = [&](const std::string& path) { return !path.empty() && std::ranges::find(going, path, &Candidate::path) == going.end(); };
        const bool isWrong = std::ranges::any_of(said->problems, [&](const Problem& one) { return one.severity == Severity::Error && isOther(one.path); }) ||
                             std::ranges::any_of(said->unread, isOther, &CheckAnswer::Unread::path);
        if (isWrong && !disk) {
            auto now = ask({});
            if (!now) return unanswered(now.error());
            disk = std::move(*now);
        }
        if (!batch.Judge(disk.value_or(CheckAnswer{}), *said)) return;
    }
}

// Saved once everything that was put in it or taken out is in the game's files.
SaveOutcome OutcomeOfIndex(const Batch& batch, const IndexEdit& edit, const RecordKind& kind, const SaveRequest& request) {
    if (edit.changedOutside) return {SaveState::ChangedOutside, {"save.open_again", {}}, request.document.base};
    const auto after = batch.AfterOf(kind.index);
    const auto isIn = [&](const std::string& text, const std::string& path) {
        return std::ranges::any_of(NamesIn(text, kind).value_or(std::vector<std::string>()),
                                   [&](const std::string& name) { return Asset::ResolveReferencePath(kind.index, name) == path; });
    };
    SaveOutcome outcome{SaveState::Draft, {}, request.document.base};
    for (const HeldPart& held : batch.Held()) {
        const bool added = after && !isIn(*after, held.path) && isIn(request.document.text, held.path);
        const bool taken = after && isIn(*after, held.path) && !isIn(request.document.text, held.path);
        if (held.path != kind.index && !added && !taken) continue;
        outcome.why = added ? Phrase{"save.draft_waits", {{"file", held.path}}} : held.why;
        outcome.problems = held.problems;
        if (held.path == kind.index) break; // it says it best
    }
    if (after) outcome.base = VersionOf(edit.text);
    if (!outcome.why.word.empty()) return outcome;
    return {SaveState::Saved, {"save.done", {}}, outcome.base};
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
    // The versions before what is read by them: a change between the two is found before anything is written.
    const auto version = [&](const std::string& path) {
        auto there = VersionOfFile(project->PathOf(path));
        if (there) plan.there.insert_or_assign(path, *there);
        return there;
    };
    if (const auto listed = Asset::ReadContent(project->content)) {
        static_cast<void>(version(std::string(Asset::kContentManifestName)));
        for (const std::string& catalog : listed->manifest.catalogs) static_cast<void>(version(catalog));
    }
    for (const RecordKind& kind : project->description.records) static_cast<void>(version(kind.Page()));
    auto catalogs = Asset::ReadContent(project->content);
    Records now = Records::Read(project);

    Problems unread;
    AddDrafts(requests, now, workspace, &unread);
    for (const Problem& one : unread) plan.files.emplace(one.path, SaveOutcome{SaveState::Draft, std::get<Phrase>(one.message), {}});
    for (const auto& [path, request] : requests) {
        if (std::ranges::find(given, path, &SaveRequest::contentPath) == given.end()) plan.drafts.push_back(request);
    }

    std::vector<IndexEdit> indexes;
    std::vector<Part> parts;
    std::set<std::string> isIndex;
    std::set<std::string> goes;
    for (const RecordKind& kind : project->description.records) {
        if (kind.IsOneFile()) continue;
        isIndex.insert(kind.index);
        auto edit = EditOf(requests, kind, now);
        if (!edit) continue;
        const auto* const entries = edit->changedOutside ? nullptr : now.Of(kind.name);
        for (const Entry& entry : entries != nullptr ? *entries : std::vector<Entry>()) {
            if (std::ranges::find(edit->names, entry.name) != edit->names.end()) continue;
            if (const auto there = version(entry.path); there && *there && goes.insert(entry.path).second) parts.push_back({entry.path, {}});
        }
        indexes.push_back(std::move(*edit));
    }
    for (const auto& [path, request] : requests) {
        // A draft of one that goes is of no use to it.
        if (request.isInFile || isIndex.contains(path) || goes.contains(path)) continue;
        const auto there = version(path);
        if (request.goes) {
            goes.insert(path);
            if (!there || *there) parts.push_back({path, {}, !there || *there != request.document.base});
            continue;
        }
        // One that already says the same was written by a save that did not get to drop its draft.
        const bool changed = !there || (*there != request.document.base && *there != VersionOf(request.document.text));
        Part& part = parts.emplace_back(path, request.document.text, changed);
        const auto files = project->description.SoundingWith(path);
        if (!files || files->from != path) continue;
        if (auto text = ReadText(project->PathOf(path))) part.there = std::move(*text);
        for (const AssetPlace& place : {files->markers, files->sounds}) {
            // Written by a save that did not get to register it: it is no request any more, and nothing may name it yet.
            const bool isNamed = request.document.text.find(detail::Quoted(place.id)) != std::string::npos;
            if (!isNamed || requests.contains(place.path) || !catalogs || IsRegistered(*catalogs, place.path)) continue;
            static_cast<void>(version(place.path));
            if (auto text = ReadText(project->PathOf(place.path))) parts.push_back({place.path, std::move(*text)});
        }
    }

    Batch batch(std::move(now), catalogs ? std::optional(std::move(*catalogs)) : std::nullopt, std::move(parts), indexes);
    std::map<std::string, Result<CheckAnswer>> answers;
    AskAbout(batch, ask, answers);

    for (Part& part : batch.Writes()) plan.writes.push_back({std::move(part.path), std::move(part.text)});
    for (const auto& [path, request] : requests) {
        if (request.isInFile || goes.contains(path)) continue; // see below for those that go
        SaveOutcome outcome{SaveState::Saved, {"save.done", {}}, VersionOf(request.document.text)};
        const auto held = std::ranges::find(batch.Held(), path, &HeldPart::path);
        if (isIndex.contains(path)) {
            const RecordKind& kind = *std::ranges::find(project->description.records, path, &RecordKind::index);
            const auto edit = std::ranges::find(indexes, kind.name, &IndexEdit::kind);
            outcome = edit != indexes.end()
                          ? OutcomeOfIndex(batch, *edit, kind, request)
                          : SaveOutcome{SaveState::Draft, {"save.unread_draft", {{"file", workspace.PathOf(KeptKind::Draft, path)}}}, request.document.base};
        } else if (held != batch.Held().end()) {
            outcome = {held->reason == HeldFor::ChangedOutside ? SaveState::ChangedOutside : SaveState::Draft, held->why, request.document.base, {},
                       held->problems};
        }
        if (const auto answer = answers.find(path); answer != answers.end()) outcome.answer = answer->second;
        plan.files.insert_or_assign(path, std::move(outcome));
    }
    // Also an index only put in another order: whoever has it open is to know that this was the editor.
    for (const SavePlan::Write& write : plan.writes) {
        if (write.text && isIndex.contains(write.path)) {
            plan.files.try_emplace(write.path, SaveOutcome{SaveState::Saved, {"save.done", {}}, {}}).first->second.base = VersionOf(*write.text);
        }
    }
    for (const std::string& path : goes) {
        const auto held = std::ranges::find(batch.Held(), path, &HeldPart::path);
        const bool stays = held != batch.Held().end();
        const auto request = requests.find(path);
        const FileVersion base = request != requests.end() ? request->second.document.base : plan.there.at(path);
        plan.files.insert_or_assign(path, stays ? SaveOutcome{SaveState::Draft, held->why, base, {}, held->problems}
                                                : SaveOutcome{SaveState::Saved, {"save.removed", {}}, {}});
    }
    return plan;
}

} // namespace editor::data
