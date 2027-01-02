#pragma once

#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Saving.hpp"

#include "asset_builder/Registration.hpp"

#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A change of which maps the game has, or of what one is made of. It goes into the game's files at once: it is never a
// draft, and no step leads back. It is worked out and the game is asked first, on a thread of its own, and nothing is
// written; what it comes to is then written in one go, so that nothing is saved or played in between.
namespace editor::level {

struct MapChange final {
    // Native paths.
    struct Move final {
        std::string from;
        std::string to;
    };

    // What goes, of a map that is removed or of one that was stopped on its way: first out of the lists, so that wherever
    // this stops the game reads nothing of it, then out of the catalogs, then its files, the one it is known by last.
    std::vector<SavePlan::Write> unlisted;
    std::vector<std::string> deregistered; // ids
    std::vector<Move> aside;
    // Content paths, those among them that there may be drafts, backups and unsaved changes of. Left, they would be taken
    // up by the next map of that id.
    std::vector<std::string> gone;
    std::string removed; // the folder all of it goes to
    // Then these are written in this order, what they are registered as, and the lists that name them. Stopped anywhere,
    // the game has the maps it had.
    std::vector<SavePlan::Write> files;
    std::vector<asset_builder::RegistrationRequest> registrations;
    std::vector<SavePlan::Write> lists;
    // Last what these are no longer made of, out of the catalogs and then the files, and what is only the editor's.
    std::vector<std::string> outdated; // ids
    std::vector<SavePlan::Write> last;
    // Every one of them as it was when this was worked out.
    std::map<std::string, FileVersion, std::less<>> there;
    // For the author, once it is done.
    Phrase done;
    std::vector<Phrase> notes; // and what there is to look at
};

// A change, or why there is none.
struct MapPlan final {
    std::optional<MapChange> change;
    Problems problems;
    bool isGames = false; // the game said so
};

// The files that have a draft: a change would be written past what somebody made.
[[nodiscard]] std::vector<std::string> DraftsOf(const Workspace& workspace, std::span<const std::string> paths);
[[nodiscard]] Problem SaveFirst(const std::vector<std::string>& files);

// Whether the game takes it: what is wrong with its files, or with another's that was not so before, or why the game did
// not get to them. Empty: it does.
[[nodiscard]] Result<Problems> WrongWith(const MapChange& change, const PendingSave::Ask& ask);

// One file that is written, taken away or moved.
struct FileStep final {
    std::string path; // native
    std::optional<std::string> text;
    std::string from{}; // moved from there; empty: written, or without a text taken away
};
// What is to be done, over the catalogs as they are now: others register things meanwhile. ChangedOutside, naming the file,
// when one is not as it was. open: the files as they are in the window, which may be in none yet.
[[nodiscard]] Result<std::vector<FileStep>> StepsOf(const MapChange& change, const Project& project, const Workspace& workspace,
                                                    std::span<const Candidate> open = {});
// One after the other. An error is one of the file it stopped at.
[[nodiscard]] Result<void> Do(std::span<const FileStep> steps);

} // namespace editor::level
