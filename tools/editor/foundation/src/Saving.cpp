#include "editor/foundation/Saving.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Fnv1a.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

constexpr std::string_view kSchema = "gyo.editor_kept";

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

Workspace::Workspace(const std::string& userFolder, const std::string& product, const std::string& projectFolder)
    : folder_(userFolder + "/projects/" + product + "-" + Hex(Base::Fnv1a64(projectFolder))) {}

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

Result<SaveOutcome> FinishSave(const Workspace& workspace, const SaveRequest& request, const Problems& own,
                               const Result<CheckAnswer>& answer) {
    if (auto kept = workspace.Keep(KeptKind::Draft, request.contentPath, request.document); !kept) {
        return Base::Err(std::move(kept).error());
    }
    const FileVersion base = request.document.base;
    if (auto why = Withheld(request.contentPath, own, answer)) return SaveOutcome{SaveState::Draft, std::move(*why), base};
    const auto now = VersionOfFile(request.file);
    if (!now) return Base::Err(now.error());
    if (*now != base) return SaveOutcome{SaveState::ChangedOutside, {"save.changed_outside", {}}, base};
    if (auto written = WriteTextReplacing(request.file, request.document.text); !written) {
        return Base::Err(std::move(written).error());
    }
    // The file is saved whatever becomes of the draft; one left behind says it was made from an older version.
    static_cast<void>(workspace.Drop(KeptKind::Draft, request.contentPath));
    return SaveOutcome{SaveState::Saved, {"save.done", {}}, VersionOf(request.document.text)};
}

} // namespace editor
