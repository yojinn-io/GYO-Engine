#pragma once

#include "editor/data/Chances.hpp"
#include "editor/data/DataFile.hpp"
#include "editor/data/Records.hpp"
#include "editor/foundation/Saving.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace editor::data {

// A game's data open for changing: every record and index that was changed, each with its own steps back, over the files
// as the disk has them. The drafts there are taken up when it opens. A place in a file is written as a problem names it,
// "pools[0].entries[2].weight".
class Documents final {
public:
    [[nodiscard]] static Documents Open(std::shared_ptr<const Project> project, Workspace workspace);

    // As they are here. A change says ChangedOutside, and is not made, when others have changed what it is about since it
    // was read; it is read again then.
    [[nodiscard]] const Records& All() const noexcept { return all_; }
    // What the editor itself finds in them, a file no catalog has too.
    [[nodiscard]] Problems Check() const;
    // The drafts that cannot be read; they stay as they are.
    [[nodiscard]] const Problems& UnreadDrafts() const noexcept { return unread_; }
    // By its id, or by its file as the index writes it. Unknown when the kind or the record is not there.
    [[nodiscard]] Result<Entry> Find(std::string_view kind, std::string_view record) const;

    // value: JSON, null to take the member out. Any value is taken, and Check says what is wrong with it: what an author
    // types is not lost. Unknown for a field the editor only shows as written, and for the id: others refer to it.
    [[nodiscard]] Result<void> Set(const std::string& path, std::string_view member, std::string_view value);
    // One more at the end of a list: this value, or what a new one starts with. Where one is picked by chance it has the
    // chance asked for, and the others keep theirs to one another; the first has all of it. The place of the new one.
    static constexpr double kFirstChance = 0.1;
    [[nodiscard]] Result<std::string> AddRow(const std::string& path, std::string_view list, std::optional<std::string> value = {},
                                             std::optional<double> chance = {});
    // Its chance goes to the others in proportion, or to the payer alone: one of the same list, by its number.
    [[nodiscard]] Result<void> RemoveRow(const std::string& path, std::string_view row, std::optional<std::size_t> payer = {});
    // 0 to 1; what the others have changes in proportion, or the payer's alone.
    [[nodiscard]] Result<void> SetChance(const std::string& path, std::string_view row, double chance, std::optional<std::size_t> payer = {});
    // Of each row; an error for a list none is picked from by chance, or with a weight that is not one.
    [[nodiscard]] Result<std::vector<double>> ChancesOf(const std::string& path, std::string_view list) const;
    // A new record that says what this one does, under an id of its own. It is a step of its kind's index: Undo there takes
    // it back, and Redo brings it again with what was changed in it since. Its content path.
    [[nodiscard]] Result<std::string> Copy(const Entry& from, std::string_view id);

    // Of a record or an index, by its content path.
    [[nodiscard]] bool CanUndo(const std::string& path) const;
    [[nodiscard]] bool CanRedo(const std::string& path) const;
    bool Undo(const std::string& path);
    bool Redo(const std::string& path);

    // The files with something that is kept nowhere yet, neither in the game's file nor as a draft.
    [[nodiscard]] std::vector<std::string> Unkept() const;
    // Those that are drafts, as they are here or as they were at some step.
    [[nodiscard]] std::vector<std::string> Drafted() const;
    // The files that are not as the disk has them, for asking the game about.
    [[nodiscard]] std::vector<Candidate> Changed() const;
    // Begins to save the last step of every file; the other drafts there go along. Busy while the save before it goes on.
    // One whose draft there is another's by now is left out, and ends as ChangedOutside.
    [[nodiscard]] Result<void> Save(PendingSave::Plan plan, PendingSave::Ask ask, PendingSave::Clock::time_point now);
    [[nodiscard]] bool Saving() const noexcept { return saving_.has_value(); }
    // How it ended, once.
    [[nodiscard]] std::optional<PendingSave::Outcomes> PollSave(PendingSave::Clock::time_point now);

private:
    // The draft from here that is there: its text's version, and the step it is; none: of no step here any more.
    struct Draft final {
        std::optional<std::uint64_t> step;
        FileVersion version;
    };
    struct Document final {
        DataFile file;
        FileVersion base; // the version of the game's file it was made from
        // An index's: Kept::was and Kept::gone.
        std::optional<std::string> was{};
        std::map<std::string, std::uint64_t, std::less<>> gone{};
        std::vector<std::string> sent{}; // what the last draft of it names: that may be in the game's file by now
        std::optional<Draft> draft{};
        bool isCopy = false; // made here, by a step of its index
    };
    struct Taken final {
        std::uint64_t step;
        std::string text;
    };
    struct List final {
        std::string place;
        const Field* field;
        std::size_t size = 0;
        bool isThere = false;    // one that need not be there
        Chances chances{};       // no weights: none is picked by chance, or there is no row
        std::uint64_t most = 0;  // a weight can be; 0: none is picked by chance
        std::string notWeight{}; // the place of what should be a weight and is not

        [[nodiscard]] std::string WeightAt(std::size_t row) const { return place + "[" + std::to_string(row) + "]." + field->chances; }
        // Whether the chances can be reckoned with, and the payer is another row.
        [[nodiscard]] Result<void> CanShare(std::optional<std::size_t> row = {}, std::optional<std::size_t> payer = {}) const;
    };

    Documents(std::shared_ptr<const Project> project, Workspace workspace);
    // Everything as it is there and here: what others changed is taken in where nothing is changed here, what of here is
    // in the game's files by now is no change any more, and the drafts nobody has here are taken up, each time as they
    // are by then. While a save goes on, what it took stays as it is.
    void Look();
    void Derive(); // all_, from the disk's and the documents
    void LookAt(const std::string& path, Document& document);
    void LookAtIndex(const RecordKind& kind, Document& index);
    void TakeUp(SaveRequest draft);
    [[nodiscard]] Error LookedAgain(const std::string& path);
    [[nodiscard]] const RecordKind* IndexOf(std::string_view path) const;
    [[nodiscard]] std::vector<std::string> NamesOf(const RecordKind& kind, const Document& index) const;
    // It says what the game's file said; an index names the same.
    [[nodiscard]] bool IsInFile(const std::string& path, const Document& document) const;
    // A copy its index does not name here at this step.
    [[nodiscard]] bool IsTakenBack(const std::string& path, const Document& document) const;
    [[nodiscard]] Result<Document*> OpenOne(const std::string& path);
    [[nodiscard]] Result<List> ListAt(const std::string& path, std::string_view place) const;
    [[nodiscard]] Result<std::pair<List, std::size_t>> RowAt(const std::string& path, std::string_view row) const;
    // As one step, the list's new chances with them.
    [[nodiscard]] Result<void> Commit(const std::string& path, std::vector<Change> changes);
    [[nodiscard]] Result<void> Commit(const std::string& path, std::vector<Change> changes, const List& list, const Chances& chances);

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    Records disk_;
    Records all_;
    std::optional<GYO::Engine::Asset::Content> catalogs_;
    std::map<std::string, Document, std::less<>> documents_;
    Problems unread_;
    std::optional<PendingSave> saving_;
    std::map<std::string, Taken, std::less<>> taken_;
    PendingSave::Outcomes leftOut_;
};

} // namespace editor::data
