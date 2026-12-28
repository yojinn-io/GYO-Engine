#pragma once

#include "editor/foundation/Background.hpp"
#include "editor/foundation/Error.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Watch.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Saving a content file the game reads. One rule: what the game has checked and found nothing wrong with goes into the
// file; everything else is a draft, kept in the user's folder, and the game's file is not touched
// (docs/architecture/target/v2/tools-level-objects-declaration.zh-Hant.md, section 8).
namespace editor {

enum class KeptKind : std::uint8_t {
    Draft = 1, // saved, but not fit for the game yet
    Backup,    // not saved yet; each window has its own
    SetAside,  // the version not chosen when the file had changed outside, and the draft of a file that went
};

// A document's text and the version of the game's file it was made from. Without the second, saving a draft taken up
// again would drop what others changed in the file since.
struct Kept final {
    std::string text;
    FileVersion base;
    // For a list that others add to as well: what the file said then, to tell what was added and taken out here.
    std::optional<std::string> was{};
    // The files taken out of such a list here, which go from the game with it, and what they were then.
    std::map<std::string, std::uint64_t, std::less<>> gone{};
};

// A folder as the system spells it, so that a link or another case is the same folder; as given when the system does not
// say.
[[nodiscard]] std::string OneSpelling(const std::string& folder);

// The editor's own files for one project: <user folder>/projects/<product>-<hash of the project's path>, so that two
// checkouts of a game keep their drafts apart. The game and the repository see none of it.
class Workspace final {
public:
    Workspace(const std::string& userFolder, const std::string& product, const std::string& projectFolder);

    [[nodiscard]] const std::string& Folder() const noexcept { return folder_; }
    // Files of a question to the game.
    [[nodiscard]] std::string WorkFolder() const { return folder_ + "/work"; }
    // Where the kept version of a content file is.
    [[nodiscard]] std::string PathOf(KeptKind kind, const std::string& contentPath) const;

    // In the place of what was kept before, also of what Read could not read.
    [[nodiscard]] Result<void> Keep(KeptKind kind, const std::string& contentPath, const Kept& kept) const;
    // None when there is none.
    [[nodiscard]] Result<std::optional<Kept>> Read(KeptKind kind, const std::string& contentPath) const;
    [[nodiscard]] Result<void> Drop(KeptKind kind, const std::string& contentPath) const;

    // For more than one of a content file: to be given above in the place of its path.
    [[nodiscard]] static std::string OneMoreOf(const std::string& contentPath);
    [[nodiscard]] std::vector<std::string> AllOf(KeptKind kind, const std::string& contentPath) const;

private:
    std::string folder_;
};

enum class SaveState : std::uint8_t {
    Saved = 1,      // in the game's file
    Draft,          // kept as a draft; why says what to do
    ChangedOutside, // the game's file is not the version the document was made from; kept as a draft
};

struct SaveOutcome final {
    SaveState state = SaveState::Saved;
    Phrase why;
    // The version the document is now made from: the new file's when saved.
    FileVersion base;
    // What the game answered when it was last asked about this one, about any file; none when it was not.
    std::optional<Result<CheckAnswer>> answer{};
    // Why it stays a draft: its own, or what it would make wrong in other files.
    Problems problems{};
    // The draft it is by now, for a list that went into the game's file in part: made from the file as it is after that.
    std::optional<Kept> left{};
};

// A document on its way to its file.
struct SaveRequest final {
    std::string contentPath;
    Kept document;
    // Open, and as the game's file has it: nothing to save, and a draft of it that is there is another's.
    bool isInFile = false;
};

// What goes into the game's files, and what stays a draft.
struct SavePlan final {
    struct Write final {
        std::string path;
        std::optional<std::string> text; // none: the file goes
    };
    std::vector<Write> writes; // one after the other; a file may be there twice
    // What is to be there still when the writing begins: of the files written, and of all that was read to decide it.
    std::map<std::string, FileVersion, std::less<>> there;
    std::vector<SeenFile> seen{};
    // How each one ends once all of it is written, by its content path: those asked for, and drafts that go with them.
    std::map<std::string, SaveOutcome, std::less<>> files;
    std::vector<SaveRequest> drafts; // those not asked for
};

// A save from its beginning to its end, of documents that go into the game's files together. It holds their texts: what
// the game is asked about is what is written, whatever becomes of the documents meanwhile.
class PendingSave final {
public:
    using Clock = std::chrono::steady_clock;
    // By content path. An error is one of writing: not all that was to be done to that file is, and every draft is there.
    // A file nobody asked for, as a catalog, is here only then. One that isInFile is here when the others had no answer.
    using Outcomes = std::map<std::string, Result<SaveOutcome>, std::less<>>;
    // CheckGame with the build and the project; on a thread of its own.
    using Ask = std::function<Result<CheckAnswer>(const std::vector<Candidate>&)>;
    // Which of them the game takes; on that thread too.
    using Plan = SavePlan (*)(const std::shared_ptr<const Project>&, const Workspace&, const std::vector<SaveRequest>&, const Ask&);

    // The texts are drafts before the game is asked.
    [[nodiscard]] static Result<PendingSave> Begin(std::shared_ptr<const Project> project, Workspace workspace, std::vector<SaveRequest> requests,
                                                   Plan plan, Ask ask, Clock::time_point now);

    // None while the game is asked; how it ended, once. The drafts go only when all of the game's files have been
    // written, so a failure on the way loses nothing; a list that went in part is then not told from one that did not, and
    // what others took out of it since comes back with the next save. A file that changes after the game was asked begins it again, a few
    // times.
    [[nodiscard]] std::optional<Outcomes> Poll(Clock::time_point now);

private:
    [[nodiscard]] Outcomes Write(const SavePlan& plan);
    // Nothing was written.
    [[nodiscard]] Outcomes Unanswered(const Phrase& why, const Error& error, const std::vector<SaveRequest>& drafts) const;

    PendingSave(std::shared_ptr<const Project> project, Workspace workspace, std::vector<SaveRequest> requests, std::function<Result<SavePlan>()> work,
                Clock::time_point now);

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    std::vector<SaveRequest> requests_;
    std::function<Result<SavePlan>()> work_;
    Background<SavePlan> planning_;
    int again_ = 0;
};

} // namespace editor
