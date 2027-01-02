#pragma once

#include "editor/data/Records.hpp"
#include "editor/foundation/GameProgram.hpp"

#include "asset_builder/CatalogEdits.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace editor::data {

// A changed file on its way to the game: a record, a scene, or one a clip sounds by. No text: it is to go.
struct Part final {
    std::string path;
    std::optional<std::string> text;
    bool changedOutside = false; // others' version is there: it stays a draft, whatever the game would say
    std::optional<std::string> there{}; // the file as it is; only of one that says what sounds at its clips (SoundingFiles::from)
};

// What an index is to name, as it writes them.
struct IndexEdit final {
    std::string kind;
    std::string text; // the index's file as it is now
    std::vector<std::string> names;
    bool changedOutside = false; // as Part's
};

enum class HeldFor : std::uint8_t {
    Itself = 1, // also what it waits for
    Others,     // what it would make wrong in files that are not in the batch
    ChangedOutside,
};

// A part that stays a draft, and why.
struct HeldPart final {
    std::string path;
    Phrase why;
    Problems problems; // its own or the others', as reason says
    HeldFor reason = HeldFor::Itself;
};

[[nodiscard]] bool IsRegistered(const GYO::Engine::Asset::Content& catalogs, const std::string& path);
// Every file the records are made of that no catalog has: the game's build would leave it out.
[[nodiscard]] Problems Unregistered(const Records& all, const GYO::Engine::Asset::Content& catalogs);

// Which of the files saved together may go into the game's, so that the game reads all of its data after it. One with
// something wrong stays, and so does what needs it and what would make a file outside of the batch wrong; the others go.
// What was wrong before in the others holds nothing back. It reads and writes no file and asks no game: whoever has it does.
class Batch final {
public:
    // now, catalogs: as the disk has them; none: they cannot be read, and nothing new can go.
    // indexes: also one nothing was put in or taken out of, when its order may have to follow what the parts refer to.
    Batch(Records now, std::optional<GYO::Engine::Asset::Content> catalogs, std::vector<Part> parts, std::vector<IndexEdit> indexes);

    // The files as they are to be, the indexes with them; those to go are not here. Empty: nothing is left to write.
    [[nodiscard]] std::vector<Candidate> Going() const;
    // What to write, one file after the other, and those to go (no text) at the end. Wherever it stops the game reads its
    // data, but for one case: two files it already reads, changed so that one of them does not read with what the other
    // was, as when two tables change which has the other. Writing the rest makes it right. First
    // everything is added, what is referred to before what refers to it; then what goes is taken out.
    [[nodiscard]] std::vector<Part> Writes() const;
    // Also an index that stays as it is, and what an index was to have without there being a file.
    [[nodiscard]] const std::vector<HeldPart>& Held() const noexcept { return held_; }
    // An index once the batch is written, by its content path; none for one that is not among the indexes, or cannot be read.
    [[nodiscard]] std::optional<std::string> AfterOf(const std::string& index) const;

    // What the game said of the disk's files, and of Going. False when it held none back: Going may be written. Ask it
    // again otherwise, about fewer.
    [[nodiscard]] bool Judge(const CheckAnswer& disk, const CheckAnswer& going);
    // The game could not be asked.
    void HoldAll(const Phrase& why);

private:
    using Place = std::pair<std::string, std::optional<std::uint64_t>>; // a file, or a thing of a scene
    using Reasons = std::map<std::string, HeldPart>;

    struct Moving final {
        Part part;
        std::shared_ptr<const FileContent> content; // none: it is to go
    };

    // Works out the files without those held, and holds more until the editor itself finds nothing new.
    void Settle();
    [[nodiscard]] std::set<std::string> HeldPaths() const;
    [[nodiscard]] Records::Changes ChangesOf(const std::vector<Candidate>& indexes) const;
    // Those that change, with what this batch adds, and takes out unless it is only to add, but for the files of without.
    [[nodiscard]] std::vector<Candidate> Indexes(const std::set<std::string>& without, bool onlyAdds = false) const;
    [[nodiscard]] bool Moves(const std::string& path) const;
    [[nodiscard]] const Entry* ListedIn(const Records& all, const std::string& path) const;
    // How the going ones that no catalog has are to be in one.
    [[nodiscard]] std::vector<asset_builder::RegistrationRequest> Requests() const;
    // Holds what is to go while a file that refers to it on the disk still will. It asks for that and not for what is wrong
    // then: a place where something was wrong before would not tell, and the game does not say all of it.
    void CheckRemovals(Reasons& reasons) const;
    // Holds what the indexes do not go with: one that cannot be read, a name without a file, a part that is not in one.
    void CheckIndexes(Reasons& reasons) const;
    // The game does not check the file that names a set's markers and sounds, so nothing else in it may change with them.
    void CheckSounding(Reasons& reasons) const;
    // What the set's markers or sounds are registered as; none for another file.
    [[nodiscard]] std::optional<std::string> SoundingId(const std::string& path) const;
    // Holds those a catalog cannot take.
    void CheckRegistrations(Reasons& reasons) const;
    // The held one that has what every one of the errors misses; none when there is another error.
    [[nodiscard]] std::optional<std::string> WaitsFor(const Problems& errors) const;
    // The errors of the editor in a file, those of a scene's values too.
    [[nodiscard]] static Problems ErrorsIn(const Records& all, const Moving& moving);
    // Those of the batch that a problem outside of it comes from: what its place refers to, and what that refers to.
    [[nodiscard]] std::set<std::string> Blamed(const Problem& problem) const;
    void Outside(const Problems& problems, const std::set<Place>& before, Reasons& reasons) const;
    void DropHeld(Reasons& reasons) const;
    bool Hold(Reasons reasons);

    Records now_;
    Records with_;  // with what still goes
    Records whole_; // with everything that was given
    std::optional<GYO::Engine::Asset::Content> catalogs_;
    std::vector<Moving> moving_; // what still goes
    std::vector<IndexEdit> indexes_;
    std::vector<HeldPart> held_;
};

} // namespace editor::data
