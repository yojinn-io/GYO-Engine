#pragma once

#include "editor/foundation/Background.hpp"
#include "editor/foundation/Error.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Problems.hpp"

#include <cstdint>
#include <functional>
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
    // What the game answered, about any file; none when it was not asked.
    std::optional<Result<CheckAnswer>> answer;
};

// A document on its way to its file; contentPath and file name the same one.
struct SaveRequest final {
    std::string contentPath;
    std::string file; // the native path
    Kept document;
};

// A save from its beginning to its end. It holds the text: what the game is asked about is what is written, whatever
// becomes of the document meanwhile.
class PendingSave final {
public:
    using Clock = std::chrono::steady_clock;
    // CheckGame with the build and the project; on a thread of its own.
    using Ask = std::function<Result<CheckAnswer>(const Candidate&)>;

    // The text is a draft before the game is asked. own: the editor's problems with that text, not with a later one.
    [[nodiscard]] static Result<PendingSave> Begin(Workspace workspace, SaveRequest request, Problems own, Ask ask,
                                                   Clock::time_point now);

    // None while the game is asked; how it ended, once. The draft goes only when the game's file has been replaced, so a
    // failure on the way loses nothing. An error is one of writing; the game's file is then as it was.
    [[nodiscard]] std::optional<Result<SaveOutcome>> Poll(Clock::time_point now);
    // As Background::Running.
    [[nodiscard]] bool Running() const { return check_.Running(); }

private:
    PendingSave(Workspace workspace, SaveRequest request, Problems own, Background<CheckAnswer> check)
        : workspace_(std::move(workspace)), request_(std::move(request)), own_(std::move(own)), check_(std::move(check)) {}

    Workspace workspace_;
    SaveRequest request_;
    Problems own_;
    Background<CheckAnswer> check_;
};

} // namespace editor
