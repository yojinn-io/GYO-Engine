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

// A changed file on its way to the game: a record or a scene. No text: it is to go.
struct Part final {
    std::string path;
    std::optional<std::string> text;
    Phrase held{}; // it stays a draft for this, whatever the game would say; empty: it may go
};

// What became of an index since base, which is what it was when its changing began. What others have put in it or taken
// out meanwhile is theirs, and stays.
struct IndexEdit final {
    std::string kind;
    std::string text; // the index's file as it is now
    std::vector<std::string> base; // as the index writes them
    std::vector<std::string> mine;
};

// A part that stays a draft, and why.
struct HeldPart final {
    std::string path;
    Phrase why;
    Problems problems; // its own, or those it would make in files that are not in the batch
};

// Every file the records are made of that no catalog has: the game's build would leave it out.
[[nodiscard]] Problems Unregistered(const Records& all, const GYO::Engine::Asset::Content& catalogs);

// Which of the files saved together may go into the game's, so that the game reads all of its data after it. One with
// something wrong stays, and so does what needs it and what would make a file outside of the batch wrong; the others go.
// What was wrong before holds nothing back. It reads and writes no file and asks no game: whoever has it does.
class Batch final {
public:
    // now, catalogs: as the disk has them.
    Batch(Records now, GYO::Engine::Asset::Content catalogs, std::vector<Part> parts, std::vector<IndexEdit> indexes);

    // The files as they are to be, the indexes with them; those to go are not here. Empty: nothing is left to write.
    [[nodiscard]] std::vector<Candidate> Going() const;
    // What to write, one file after the other, and those to go (no text) at the end. Wherever it stops the game reads its
    // data, but for one case: two files it already reads, changed so that neither reads with what the other was. First
    // everything is added, what is referred to before what refers to it; then what goes is taken out.
    [[nodiscard]] std::vector<Part> Writes() const;
    [[nodiscard]] const std::vector<HeldPart>& Held() const noexcept { return held_; }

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
    [[nodiscard]] const Entry* ListedIn(const Records& all, const std::string& path) const;
    // How the going ones that no catalog has are to be in one.
    [[nodiscard]] std::vector<asset_builder::RegistrationRequest> Requests() const;
    // Holds those a catalog cannot take.
    void CheckRegistrations(Reasons& reasons) const;
    // The held one that has what every one of the errors misses; none when there is another error.
    [[nodiscard]] std::optional<std::string> WaitsFor(const Problems& errors) const;
    // The errors of the editor in a file, those of a scene's values too.
    [[nodiscard]] static Problems ErrorsIn(const Records& all, const Moving& moving);
    // Those of the batch that a problem outside of it comes from: what its place refers to, and what that refers to.
    [[nodiscard]] std::set<std::string> Blamed(const Problem& problem) const;
    void Outside(const Problems& problems, const std::set<Place>& before, Reasons& reasons) const;
    bool Hold(Reasons reasons);

    Records now_;
    Records with_;  // with what still goes
    Records whole_; // with everything that was given
    GYO::Engine::Asset::Content catalogs_;
    std::vector<Moving> moving_; // what still goes
    std::vector<IndexEdit> indexes_;
    std::vector<HeldPart> held_;
};

} // namespace editor::data
