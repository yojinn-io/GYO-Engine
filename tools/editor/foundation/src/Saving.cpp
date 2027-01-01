#include "editor/foundation/Saving.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Fnv1a.hpp"
#include "engine/json/Writer.hpp"
#include "engine/os/Files.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <iterator>
#include <thread>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Os = GYO::Engine::OS;

constexpr std::string_view kSchema = "gyo.editor_kept";
constexpr std::string_view kOneMore = ".json"; // what is still being written has another end

std::string Hex(const std::uint64_t value) {
    char text[16];
    const auto end = std::to_chars(std::begin(text), std::end(text), value, 16);
    return {text, end.ptr};
}

std::string_view FolderOf(const KeptKind kind) {
    switch (kind) {
    case KeptKind::Draft: return "drafts";
    case KeptKind::Backup: return "backups";
    case KeptKind::SetAside: return "set_aside";
    }
    return "";
}

// Each question has a time of its own, and there are no more of them than files: this is for what nobody thought of.
constexpr std::chrono::minutes kPlanLimit{10};

// All that can be: one that cannot be written takes no other along. The first error.
Result<void> WriteDrafts(const Workspace& workspace, const std::vector<SaveRequest>& requests) {
    Result<void> all;
    for (const SaveRequest& request : requests) {
        if (request.isInFile || request.goes) continue;
        if (auto kept = workspace.Keep(KeptKind::Draft, request.contentPath, request.document); !kept && all) all = std::move(kept);
    }
    return all;
}

PendingSave::Ask EachInItsTime(PendingSave::Ask ask) {
    return [ask = std::move(ask)](const std::vector<Candidate>& candidates) {
        using Clock = PendingSave::Clock;
        Background<CheckAnswer> question([ask, candidates] { return ask(candidates); }, kCheckLimit, Clock::now());
        for (;;) {
            if (auto answer = question.Poll(Clock::now())) return std::move(*answer);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    };
}

} // namespace

std::string OneSpelling(const std::string& folder) {
    const auto resolved = Os::Files::ResolvedPath(folder);
    const auto stored = Os::Files::PathAsStored(resolved ? *resolved : folder);
    return stored ? *stored : folder;
}

Workspace::Workspace(const std::string& userFolder, const std::string& product, const std::string& projectFolder, const std::string& contentFolder)
    : folder_(userFolder + "/projects/" + product + "-" + Hex(Base::Fnv1a64(OneSpelling(projectFolder)))), inContent_(contentFolder + "/_editor") {}

std::string Workspace::PathOf(const KeptKind kind, const std::string& contentPath) const {
    // A backup is one window's, and asked about on the computer it stopped on.
    return (kind == KeptKind::Backup ? folder_ : inContent_) + "/" + std::string(FolderOf(kind)) + "/" + contentPath;
}

Result<void> Workspace::Keep(const KeptKind kind, const std::string& contentPath, const Kept& kept) const {
    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 1});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kSchema);
    writer.Key("version");
    writer.Int(1);
    writer.Key("base");
    if (kept.base) {
        writer.Uint(*kept.base);
    } else {
        writer.Null();
    }
    writer.Key("text");
    writer.String(kept.text);
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "cannot keep the document", Base::CauseDetail(finished.error(), contentPath)));
    }
    return WriteTextReplacing(PathOf(kind, contentPath), text += '\n');
}

Result<std::optional<Kept>> Workspace::Read(const KeptKind kind, const std::string& contentPath) const {
    const std::string path = PathOf(kind, contentPath);
    const auto text = ReadTextIfPresent(path);
    if (!text) return Base::Err(text.error());
    if (!*text) return std::optional<Kept>{};
    const auto document = detail::ReadFormat(**text, kSchema, path);
    if (!document) return Base::Err(document.error());
    const Json::ObjectView root = *document->Root().AsObject();
    std::optional<std::string> kept;
    if (auto read = detail::Optional(root, "text", path, kept); !read) return Base::Err(std::move(read).error());
    const auto base = root.Find("base");
    const bool none = base && base->GetKind() == Json::Kind::Null;
    if (!kept || !base || (!none && !base->AsUint64())) return Base::Err(detail::Invalid("not a kept document", path));
    return std::optional<Kept>(Kept{*kept, none ? FileVersion{} : FileVersion{*base->AsUint64()}});
}

Result<void> Workspace::Drop(const KeptKind kind, const std::string& contentPath) const {
    return RemoveIfPresent(PathOf(kind, contentPath));
}

std::string Workspace::OneMoreOf(const std::string& contentPath) {
    return contentPath + "." + UniqueName() + std::string(kOneMore);
}

std::vector<std::string> Workspace::AllOf(const KeptKind kind, const std::string& contentPath) const {
    const std::string folder = contentPath.substr(0, contentPath.find_last_of('/') + 1); // empty without one
    const std::string start = contentPath.substr(folder.size()) + ".";
    const std::string path = PathOf(kind, contentPath);
    const auto names = Os::Files::ListDirectory(path.substr(0, path.find_last_of('/')));
    std::vector<std::string> all;
    if (!names) return all; // nothing was kept yet
    for (const std::string& name : *names) {
        if (name.starts_with(start) && name.ends_with(kOneMore)) all.push_back(folder + name);
    }
    std::ranges::sort(all);
    return all;
}

std::vector<std::string> Workspace::AllOf(const KeptKind kind) const {
    std::string folder = PathOf(kind, {});
    folder.pop_back(); // its last '/'
    return FilesUnder(folder);
}

Result<void> KeepDrafts(Savable& part, const Workspace& workspace) {
    const auto requests = part.BeginSave();
    return requests ? WriteDrafts(workspace, *requests) : Result<void>(Base::Err(requests.error()));
}

Result<PendingSave> PendingSave::Begin(std::shared_ptr<const Project> project, Workspace workspace, std::vector<SaveRequest> requests,
                                       const Plan plan, Ask ask, const Clock::time_point now) {
    if (auto kept = WriteDrafts(workspace, requests); !kept) return Base::Err(std::move(kept).error());
    auto work = [=, ask = EachInItsTime(std::move(ask))]() -> Result<SavePlan> { return plan(project, workspace, requests, ask); };
    return PendingSave(std::move(project), std::move(workspace), std::move(requests), Background<SavePlan>(std::move(work), kPlanLimit, now));
}

PendingSave::Outcomes PendingSave::Unanswered(const Phrase& why, const Error& error, const std::vector<SaveRequest>& drafts) const {
    Outcomes outcomes;
    for (const std::vector<SaveRequest>* const documents : {&requests_, &drafts}) {
        for (const auto& [path, document, isInFile, goes] : *documents) {
            outcomes.emplace(path, SaveOutcome{isInFile ? SaveState::Saved : SaveState::Draft, isInFile ? Phrase{"save.others_no_answer", {}} : why,
                                               document.base, Base::Err(error)});
        }
    }
    return outcomes;
}

std::optional<PendingSave::Outcomes> PendingSave::Poll(const Clock::time_point now) {
    const auto plan = planning_.Poll(now);
    if (!plan) return std::nullopt;
    if (!*plan) return Unanswered({"save.draft_no_answer", {}}, plan->error(), {});
    const auto isAsRead = [&](const auto& one) {
        const auto there = VersionOfFile(project_->PathOf(one.first));
        return there && *there == one.second;
    };
    if (std::ranges::all_of((*plan)->there, isAsRead)) return Write(**plan);
    auto outcomes = Unanswered({"save.draft_changing", {}}, Error::Make(ErrorCode::ChangedOutside, "the game's files have changed meanwhile"), (*plan)->drafts);
    for (const auto& one : (*plan)->there) {
        const auto outcome = outcomes.find(one.first);
        if (outcome == outcomes.end() || isAsRead(one)) continue;
        outcome->second = SaveOutcome{SaveState::ChangedOutside, {"save.open_again", {}}, outcome->second->base};
    }
    return outcomes;
}

PendingSave::Outcomes PendingSave::Write(const SavePlan& plan) {
    Outcomes outcomes;
    for (const auto& [path, outcome] : plan.files) outcomes.emplace(path, outcome);
    for (auto write = plan.writes.begin(); write != plan.writes.end(); ++write) {
        const std::string file = project_->PathOf(write->path);
        const auto done = write->text ? WriteTextReplacing(file, *write->text) : RemoveIfPresent(file);
        if (done) continue;
        for (; write != plan.writes.end(); ++write) {
            outcomes.insert_or_assign(write->path, Base::Err(done.error())); // also one nobody asked for
        }
        return outcomes;
    }
    for (const std::vector<SaveRequest>* const documents : {&std::as_const(requests_), &plan.drafts}) {
        for (const auto& [path, document, isInFile, goes] : *documents) {
            const auto outcome = plan.files.find(path);
            if (isInFile || goes || outcome == plan.files.end()) continue;
            // The draft may be a later save's by now. The file is saved whatever becomes of it.
            const auto draft = workspace_.Read(KeptKind::Draft, path);
            if (!draft || !*draft || (*draft)->text != document.text) continue;
            if (outcome->second.state == SaveState::Saved) static_cast<void>(workspace_.Drop(KeptKind::Draft, path));
            else if (outcome->second.base != document.base) static_cast<void>(workspace_.Keep(KeptKind::Draft, path, {document.text, outcome->second.base}));
        }
    }
    return outcomes;
}

Result<void> SharedSave::Begin(const std::span<Savable* const> parts, PendingSave::Ask ask, const Clock::time_point now) {
    if (save_) return Base::Err(Error::Make(ErrorCode::Busy, "the save before this one goes on"));
    std::vector<SaveRequest> requests;
    const auto stop = [](const std::span<Savable* const> begun, Error error) -> Result<void> {
        for (Savable* const part : begun) part->EndSave(nullptr);
        return Base::Err(std::move(error));
    };
    for (std::size_t at = 0; at < parts.size(); ++at) {
        auto taken = parts[at]->BeginSave();
        if (!taken) return stop(parts.first(at), std::move(taken).error());
        std::ranges::move(*taken, std::back_inserter(requests));
    }
    auto save = PendingSave::Begin(project_, workspace_, std::move(requests), plan_, std::move(ask), now);
    if (!save) return stop(parts, std::move(save).error());
    save_ = std::move(*save);
    return {};
}

std::optional<PendingSave::Outcomes> SharedSave::Poll(const std::span<Savable* const> parts, const Clock::time_point now) {
    auto outcomes = save_ ? save_->Poll(now) : std::nullopt;
    if (!outcomes) return std::nullopt;
    save_.reset();
    for (Savable* const part : parts) part->EndSave(&*outcomes);
    return outcomes;
}

Result<void> GameCheck::Begin(PendingSave::Ask ask, std::vector<Candidate> candidates, const Clock::time_point now) {
    if (check_) return Base::Err(Error::Make(ErrorCode::Busy, "the check before this one goes on"));
    check_.emplace([ask = std::move(ask), candidates = std::move(candidates)] { return ask(candidates); }, kCheckLimit, now);
    return {};
}

std::optional<Result<CheckAnswer>> GameCheck::Poll(const Clock::time_point now) {
    auto answer = check_ ? check_->Poll(now) : std::nullopt;
    if (!answer) return std::nullopt;
    if (check_->Running()) GiveUp();
    check_.reset();
    return answer;
}

} // namespace editor
