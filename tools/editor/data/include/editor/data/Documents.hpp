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

    // As they are here.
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
    // chance asked for, and the others keep theirs to one another. The place of the new one.
    static constexpr double kFirstChance = 0.1;
    [[nodiscard]] Result<std::string> AddRow(const std::string& path, std::string_view list, std::optional<std::string> value = {},
                                             double chance = kFirstChance);
    // Its chance goes to the others in proportion, or to the payer alone: one of the same list, by its number.
    [[nodiscard]] Result<void> RemoveRow(const std::string& path, std::string_view row, std::optional<std::size_t> payer = {});
    // 0 to 1; what the others have changes in proportion, or the payer's alone.
    [[nodiscard]] Result<void> SetChance(const std::string& path, std::string_view row, double chance, std::optional<std::size_t> payer = {});
    // None for one that is not picked by chance.
    [[nodiscard]] std::optional<double> ChanceAt(const std::string& path, std::string_view row) const;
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
    // The files that are not as the disk has them, for asking the game about.
    [[nodiscard]] std::vector<Candidate> Changed() const;
    // Begins to save the last step of every file; the other drafts there go along. Busy while the save before it goes on.
    // ChangedOutside when a draft there is another's: nothing is written then.
    [[nodiscard]] Result<void> Save(PendingSave::Plan plan, PendingSave::Ask ask, PendingSave::Clock::time_point now);
    [[nodiscard]] bool Saving() const noexcept { return saving_.has_value(); }
    // How it ended, once.
    [[nodiscard]] std::optional<PendingSave::Outcomes> PollSave(PendingSave::Clock::time_point now);

private:
    // A step, and the version of the text it was kept as.
    struct Drafted final {
        std::uint64_t step;
        FileVersion version;
    };
    struct Document final {
        DataFile file;
        FileVersion base; // the version of the game's file it was made from
        // An index's: what it said of what is here when it was last read or saved, to tell what was put in and taken out.
        std::optional<std::string> was{};
        std::optional<Drafted> draft{};
        bool isCopy = false; // made here
        // The chances of the lists as they were set here, by step and list: Chances::scale is not in the file.
        std::map<std::pair<std::uint64_t, std::string>, Chances> chances{};
    };
    struct Taken final {
        std::uint64_t step;
        std::string text;
    };
    struct List final {
        std::string place;
        const Field* field;
        std::size_t size = 0;
        bool isThere = false; // one that need not be there
        Chances chances{};      // no weights: none is picked by chance
        std::uint64_t most = 0; // a weight can be

        [[nodiscard]] std::string WeightAt(std::size_t row) const { return place + "[" + std::to_string(row) + "]." + field->chances; }
        [[nodiscard]] bool IsPayerOf(std::size_t row, std::size_t payer) const { return !chances.weights.empty() && payer < size && payer != row; }
    };

    Documents(std::shared_ptr<const Project> project, Workspace workspace);
    void ReadDisk();
    // Everything as it is here, from the disk's and the documents.
    void Derive();
    [[nodiscard]] const RecordKind* IndexOf(std::string_view path) const;
    [[nodiscard]] std::vector<std::string> NamesOf(const RecordKind& kind, const Document& index) const;
    // None for one no index names here.
    [[nodiscard]] const Entry* EntryAt(std::string_view path) const;
    [[nodiscard]] bool IsTakenBack(const std::string& path) const;
    [[nodiscard]] Result<Document*> OpenOne(const std::string& path);
    [[nodiscard]] Result<List> ListAt(const std::string& path, std::string_view place) const;
    [[nodiscard]] Result<std::pair<List, std::size_t>> RowAt(const std::string& path, std::string_view row) const;
    // As one step, the list's new chances with them.
    [[nodiscard]] Result<void> Commit(const std::string& path, std::vector<Change> changes, const List* list = nullptr, const Chances* chances = nullptr);

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    Records disk_;
    Records all_;
    std::optional<GYO::Engine::Asset::Content> catalogs_;
    std::map<std::string, Document, std::less<>> documents_;
    Problems unread_;
    std::optional<PendingSave> saving_;
    std::map<std::string, Taken, std::less<>> taken_;
};

} // namespace editor::data
