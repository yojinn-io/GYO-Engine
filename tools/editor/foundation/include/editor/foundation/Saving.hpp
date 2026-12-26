#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/Files.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Problems.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Saving a content file the game reads. One rule: what the game has checked and found nothing wrong with goes into the
// file; everything else is a draft, kept in the user's folder, and the game's file is not touched
// (docs/architecture/target/v2/tools-level-objects-declaration.zh-Hant.md, section 8).
namespace editor {

enum class KeptKind : std::uint8_t {
    Draft = 1, // saved, but not fit for the game yet
    Backup,    // not saved yet; one that is there when a project opens is from a crash
    SetAside,  // the version not chosen when the file had changed outside
};

// A document's text and the version of the game's file it was made from. Without the second, saving a draft taken up
// again would drop what others changed in the file since.
struct Kept final {
    std::string text;
    FileVersion base;
};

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

    [[nodiscard]] Result<void> Keep(KeptKind kind, const std::string& contentPath, const Kept& kept) const;
    // None when there is none.
    [[nodiscard]] Result<std::optional<Kept>> Read(KeptKind kind, const std::string& contentPath) const;
    [[nodiscard]] Result<void> Drop(KeptKind kind, const std::string& contentPath) const;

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
};

// A document on its way to its file.
struct SaveRequest final {
    std::string contentPath;
    std::string file; // the native path
    Kept document;
};

// Ends a save whose text the game was asked about: own are the editor's problems with the document, answer the game's.
// The draft is written before anything else and dropped only when the game's file has been replaced, so a failure on
// the way loses nothing. An error is one of writing; the game's file is then as it was.
[[nodiscard]] Result<SaveOutcome> FinishSave(const Workspace& workspace, const SaveRequest& request, const Problems& own,
                                             const Result<CheckAnswer>& answer);

} // namespace editor
