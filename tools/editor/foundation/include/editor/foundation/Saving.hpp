#pragma once

#include "editor/foundation/Background.hpp"
#include "editor/foundation/Error.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Project.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Saving a content file the game reads. One rule: what the game has checked and found nothing wrong with goes into the
// file; everything else is a draft, kept beside the content where the game does not read, and the game's file is not
// touched (docs/architecture/target/v2/tools-level-objects-declaration.zh-Hant.md, section 8).
namespace editor {

enum class KeptKind : std::uint8_t {
    Draft = 1, // saved, but not fit for the game yet
    Backup,    // not saved yet; each window has its own
    SetAside,  // the version not chosen when the file had changed outside
};

// A document's text and the version of the game's file it was made from. Without the second, saving a draft taken up
// again would drop what others changed in the file since.
struct Kept final {
    std::string text;
    FileVersion base;
};

// A folder as the system spells it, so that a link or another case is the same folder; as given when the system does not
// say.
[[nodiscard]] std::string OneSpelling(const std::string& folder);

// The editor's own files for one project, in two places. What someone made and the game does not have yet, drafts and
// versions set aside, is in <content folder>/_editor: who is handed the content has all of the work. What is of use on
// this computer only is in <user folder>/projects/<product>-<hash of the project's path>, so that two checkouts of a game
// keep theirs apart. The game and the repository see none of it.
class Workspace final {
public:
    Workspace(const std::string& userFolder, const std::string& product, const std::string& projectFolder, const std::string& contentFolder);

    // The one in the user's folder.
    [[nodiscard]] const std::string& Folder() const noexcept { return folder_; }
    // Files of a question to the game.
    [[nodiscard]] std::string WorkFolder() const { return folder_ + "/work"; }
    // What was taken out of the game goes into folders in this one. Nobody has it to do still.
    [[nodiscard]] std::string RemovedFolder() const { return inContent_ + "/removed_maps"; }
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
    // Everything kept of a kind, by what it was kept under.
    [[nodiscard]] std::vector<std::string> AllOf(KeptKind kind) const;

private:
    std::string folder_;
    std::string inContent_; // the folder there
};

enum class SaveState : std::uint8_t {
    Saved = 1,      // in the game's file
    Draft,          // kept as a draft; why says what to do
    ChangedOutside, // the game's file is not the version the document was made from; kept as a draft
};

struct SaveOutcome final {
    SaveState state = SaveState::Saved;
    Phrase why;
    // The version the document is now made from: the new file's when saved, also when it went in in part, as a list may.
    FileVersion base;
    // What the game answered when it was last asked about this one, about any file; none when it was not.
    std::optional<Result<CheckAnswer>> answer{};
    // Why it stays a draft: its own, or what it would make wrong in other files.
    Problems problems{};
};

// A document on its way to its file.
struct SaveRequest final {
    std::string contentPath;
    Kept document;
    // Open, and as the game's file has it: nothing to save, and a draft of it that is there is another's.
    bool isInFile = false;
    // The file is to go; its text is none. There is no draft of that: a file that nothing names is no harm to the game.
    bool goes = false;
};

// What goes into the game's files, and what stays a draft.
struct SavePlan final {
    struct Write final {
        std::string path;
        std::optional<std::string> text; // none: the file goes
    };
    std::vector<Write> writes; // one after the other; a file may be there twice
    // What is to be there still when the writing begins.
    std::map<std::string, FileVersion, std::less<>> there;
    // How each one ends once all of it is written, by its content path: those asked for, drafts that go with them, and
    // the lists put in another order for them.
    std::map<std::string, SaveOutcome, std::less<>> files;
    std::vector<SaveRequest> drafts; // those not asked for
};

// A save from its beginning to its end, of documents that go into the game's files together. It holds their texts: what
// the game is asked about is what is written, whatever becomes of the documents meanwhile.
class PendingSave final {
public:
    using Clock = std::chrono::steady_clock;
    // By content path. An error is one of writing: not all that was to be done to that file is, and every draft is there.
    // A catalog is here only then. One that isInFile is here when the others had no answer.
    using Outcomes = std::map<std::string, Result<SaveOutcome>, std::less<>>;
    // CheckGame with the build and the project; on a thread of its own.
    using Ask = std::function<Result<CheckAnswer>(const std::vector<Candidate>&)>;
    // Which of them the game takes; on that thread too.
    using Plan = SavePlan (*)(const std::shared_ptr<const Project>&, const Workspace&, const std::vector<SaveRequest>&, const Ask&);

    // The texts are drafts before the game is asked.
    [[nodiscard]] static Result<PendingSave> Begin(std::shared_ptr<const Project> project, Workspace workspace, std::vector<SaveRequest> requests,
                                                   Plan plan, Ask ask, Clock::time_point now);

    // None while the game is asked; how it ended, once. The drafts go only when all of the game's files have been
    // written, so a failure on the way loses nothing. When a file changed after the game was asked, nothing is written.
    [[nodiscard]] std::optional<Outcomes> Poll(Clock::time_point now);

private:
    [[nodiscard]] Outcomes Write(const SavePlan& plan);
    // Nothing was written.
    [[nodiscard]] Outcomes Unanswered(const Phrase& why, const Error& error, const std::vector<SaveRequest>& drafts) const;

    PendingSave(std::shared_ptr<const Project> project, Workspace workspace, std::vector<SaveRequest> requests, Background<SavePlan> planning)
        : project_(std::move(project)), workspace_(std::move(workspace)), requests_(std::move(requests)), planning_(std::move(planning)) {}

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    std::vector<SaveRequest> requests_;
    Background<SavePlan> planning_;
};

// The same question, given up after kCheckLimit: for work on a thread of its own that asks more than once, or does more
// than ask.
[[nodiscard]] PendingSave::Ask EachInItsTime(PendingSave::Ask ask);

// Where the last step of something open is; the later, the more is to be lost.
enum class KeptIn : std::uint8_t {
    File = 1, // the game's
    Draft,
    Nowhere,
};

// Something open that has changes of its own: a map, the game's data.
class Savable {
public:
    // What the last step has that the game's files do not, and what is open and in them already. From here until EndSave
    // it is being saved; an error takes nothing.
    [[nodiscard]] virtual Result<std::vector<SaveRequest>> BeginSave() = 0;
    // How all of it ended; null when it did not begin after all.
    virtual void EndSave(const PendingSave::Outcomes* outcomes) = 0;

protected:
    Savable() = default;
    Savable(const Savable&) = default;
    Savable& operator=(const Savable&) = default;
    Savable(Savable&&) = default;
    Savable& operator=(Savable&&) = default;
    ~Savable() = default;
};

// Its drafts alone, for an editor that is about to end: the game is not asked, and the part is not to be used after.
[[nodiscard]] Result<void> KeepDrafts(Savable& part, const Workspace& workspace);

// The one save there is at a time. A save takes every draft along, so what is open is saved together whichever part of
// the editor asks: a part that was left out would not know of its own files' new versions.
class SharedSave final {
public:
    using Clock = PendingSave::Clock;

    SharedSave(std::shared_ptr<const Project> project, Workspace workspace, const PendingSave::Plan plan)
        : project_(std::move(project)), workspace_(std::move(workspace)), plan_(plan) {}

    // Busy while the save before it goes on. With an error nothing goes on, and every part knows.
    [[nodiscard]] Result<void> Begin(std::span<Savable* const> parts, PendingSave::Ask ask, Clock::time_point now);
    [[nodiscard]] bool Going() const noexcept { return save_.has_value(); }
    // How it ended, once; the same parts have heard it by then.
    [[nodiscard]] std::optional<PendingSave::Outcomes> Poll(std::span<Savable* const> parts, Clock::time_point now);

private:
    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    PendingSave::Plan plan_;
    std::optional<PendingSave> save_;
};

// Questions to the game that save nothing, one at a time.
class GameCheck final {
public:
    using Clock = PendingSave::Clock;

    // Busy while the one before it goes on.
    [[nodiscard]] Result<void> Begin(PendingSave::Ask ask, std::vector<Candidate> candidates, Clock::time_point now);
    [[nodiscard]] bool Going() const noexcept { return check_.has_value(); }
    // The answer, once; an error when there was none in its time.
    [[nodiscard]] std::optional<Result<CheckAnswer>> Poll(Clock::time_point now);
    // Its answer would say nothing new any more.
    void GiveUp() {
        if (check_) late_ = std::exchange(check_, std::nullopt);
    }
    // A program that was not waited for still runs: not to be begun again and again by one that asks by itself.
    [[nodiscard]] bool Hangs() const { return late_ && late_->Running(); }

private:
    std::optional<Background<CheckAnswer>> check_;
    std::optional<Background<CheckAnswer>> late_;
};

} // namespace editor
