#pragma once

#include "editor/data/Chances.hpp"
#include "editor/data/DataFile.hpp"
#include "editor/data/Records.hpp"
#include "editor/foundation/History.hpp"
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
    // Where one made here is. One of its name that is another's is not it.
    enum class Place : std::uint8_t {
        Nowhere = 1,
        Written,  // its file is there, and its index does not have it: a save stopped
        InGame,
        Leaving,  // taken back, and a save has begun to take it out
        TakenOut, // by others: the step that made it does nothing any more
    };
    struct Made final {
        std::string index;
        std::uint64_t number; // in the steps of its index
        Place place = Place::Nowhere;
    };
    struct Document final {
        DataFile file;
        FileVersion base; // the version of the game's file it was made from
        std::optional<Draft> draft{};
        bool isTakenUp = false; // from the draft, with nothing done to it here
        std::optional<Made> made{};
    };
    // What was done to an index here. What it says is made of the disk's when it is asked for: others change it as well.
    struct Index final {
        std::string text; // as it could last be read
        History<std::vector<std::uint64_t>> made{{}}; // the numbers, and no more: what became of each is its own
        std::optional<Draft> draft{};
        bool isTakenUp = false;
        // Of the draft that was taken up, what is still to be done.
        std::vector<std::string> added{};
        std::vector<std::string> removed{};
        std::map<std::string, std::uint64_t, std::less<>> gone{}; // Kept::gone
    };
    // What the disk's index is still to get and to lose, as it writes them.
    struct ToDo final {
        std::vector<std::string> added;
        std::vector<std::string> removed;
        std::map<std::string, std::uint64_t, std::less<>> gone;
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
    void FindPlace(const std::string& path, Document& document);
    void LookAtIndex(const RecordKind& kind, Index& index);
    void TakeUp(SaveRequest draft);
    void TakeUpIndex(const RecordKind& kind, SaveRequest draft);
    [[nodiscard]] Error LookedAgain(const std::string& path);
    [[nodiscard]] const RecordKind* IndexOf(std::string_view path) const;
    [[nodiscard]] bool Lists(const std::string& index, const std::string& path) const; // on the disk
    [[nodiscard]] ToDo ToDoOf(const std::string& path, const Index& index) const;
    // What the index names there, and with that done.
    [[nodiscard]] std::vector<std::string> TheirNames(const RecordKind& kind, const Index& index) const;
    [[nodiscard]] std::vector<std::string> NamesOf(const RecordKind& kind, const Index& index) const;
    [[nodiscard]] static bool IsInFile(const Document& document); // it says what the game's file said
    // Made here, and not at this step.
    [[nodiscard]] bool IsTakenBack(const Document& document) const;
    [[nodiscard]] std::optional<Draft>& DraftOf(const std::string& path); // of one that is open
    // Those of the index or the record; false when it has none.
    template <class Self, class Do>
    [[nodiscard]] static bool OnSteps(Self& self, const std::string& path, const Do& act);
    // An error when a draft is there that is not taken up.
    [[nodiscard]] Result<void> HasNoDraft(const std::string& path);
    [[nodiscard]] Result<Index*> OpenIndex(const RecordKind& kind);
    // Puts away the draft from here when it is of no use any more. Whether another's is there, which a save would write over.
    [[nodiscard]] Result<bool> IsAnothers(const std::string& path, std::optional<Draft>& draft, const std::string& text, bool isTakenBack, bool isInFile);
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
    std::map<std::string, Index, std::less<>> indexes_; // by their paths
    std::uint64_t lastMade_ = 0;
    Problems unread_;
    std::optional<PendingSave> saving_;
    std::map<std::string, Taken, std::less<>> taken_;
    PendingSave::Outcomes leftOut_;
};

} // namespace editor::data
