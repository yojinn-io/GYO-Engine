#include "editor/foundation/Saving.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Fnv1a.hpp"
#include "engine/json/Writer.hpp"
#include "engine/os/Files.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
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

// Why the text may not go into the game's file; none when the game has read it and nothing is wrong with it.
std::optional<Phrase> Withheld(const std::string& path, const Problems& own, const Result<CheckAnswer>& answer) {
    if (HasErrorIn(own, path)) return Phrase{"save.draft_errors", {}};
    if (!answer) {
        return Phrase{answer.error().code == ErrorCode::NotBuilt ? "save.draft_not_built" : "save.draft_no_answer", {}};
    }
    if (HasErrorIn(answer->problems, path)) return Phrase{"save.draft_errors", {}};
    if (answer->Checked(path)) return std::nullopt;
    const auto other = std::ranges::find_if(answer->problems, [](const Problem& problem) { return !problem.path.empty(); });
    if (other == answer->problems.end()) return Phrase{"save.draft_not_reached_unknown", {}};
    return Phrase{"save.draft_not_reached", {{"path", other->path}}};
}

} // namespace

std::string OneSpelling(const std::string& folder) {
    const auto resolved = Os::Files::ResolvedPath(folder);
    const auto stored = Os::Files::PathAsStored(resolved ? *resolved : folder);
    return stored ? *stored : folder;
}

Workspace::Workspace(const std::string& userFolder, const std::string& product, const std::string& projectFolder)
    : folder_(userFolder + "/projects/" + product + "-" + Hex(Base::Fnv1a64(OneSpelling(projectFolder)))) {}

std::string Workspace::PathOf(const KeptKind kind, const std::string& contentPath) const {
    return folder_ + "/" + std::string(FolderOf(kind)) + "/" + contentPath;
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

Result<PendingSave> PendingSave::Begin(Workspace workspace, SaveRequest request, Problems own, Ask ask,
                                       const Clock::time_point now) {
    if (auto kept = workspace.Keep(KeptKind::Draft, request.contentPath, request.document); !kept) {
        return Base::Err(std::move(kept).error());
    }
    Background<CheckAnswer> check([ask = std::move(ask), candidate = Candidate{request.contentPath, request.document.text}] {
        return ask(candidate);
    }, kCheckLimit, now);
    return PendingSave(std::move(workspace), std::move(request), std::move(own), std::move(check));
}

std::optional<Result<SaveOutcome>> PendingSave::Poll(const Clock::time_point now) {
    const auto answer = check_.Poll(now);
    if (!answer) return std::nullopt;
    const auto& [text, base] = request_.document;
    SaveOutcome outcome{SaveState::Draft, {}, base, answer};
    if (auto why = Withheld(request_.contentPath, own_, *answer)) {
        outcome.why = std::move(*why);
        return outcome;
    }
    const auto there = VersionOfFile(request_.file);
    if (!there) return Base::Err(there.error());
    // One that already says the same was written by a save that did not get to drop its draft.
    if (*there != base && *there != VersionOf(text)) {
        outcome.state = SaveState::ChangedOutside;
        outcome.why = {"save.changed_outside", {}};
        return outcome;
    }
    if (auto written = WriteTextReplacing(request_.file, text); !written) return Base::Err(std::move(written).error());
    // The draft may be a later save's by now. The file is saved whatever becomes of it.
    const auto draft = workspace_.Read(KeptKind::Draft, request_.contentPath);
    if (draft && *draft && (*draft)->text == text) static_cast<void>(workspace_.Drop(KeptKind::Draft, request_.contentPath));
    outcome.state = SaveState::Saved;
    outcome.why = {"save.done", {}};
    outcome.base = VersionOf(text);
    return outcome;
}

} // namespace editor
