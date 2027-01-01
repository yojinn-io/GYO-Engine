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
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace editor::data {

// A game's data open for changing: every record and index that was changed, each with its own steps back, over the files
// as they were read. The drafts there are taken up when it opens. That nobody else changes the files while it is open is
// taken for granted; a save that finds one has changed does not write over it, and says so. A place in a file is written
// as a problem names it, "pools[0].entries[2].weight".
class Documents final : public Savable {
public:
    [[nodiscard]] static Documents Open(std::shared_ptr<const Project> project, Workspace workspace);

    [[nodiscard]] const Records& All() const noexcept { return *all_; }
    // The same, to keep: another change makes another.
    [[nodiscard]] const std::shared_ptr<const Records>& AllAsNow() const noexcept { return all_; }
    // As the game's files have them.
    [[nodiscard]] const Records& OnDisk() const noexcept { return disk_; }
    // What the editor itself finds in them, a file no catalog has too.
    [[nodiscard]] Problems Check() const;
    // The drafts that were not taken up: one that cannot be read stays as it is, and one whose file has changed since is
    // set aside.
    [[nodiscard]] const Problems& DraftsLeft() const noexcept { return draftsLeft_; }
    // By its id, or by its file as the index writes it. Unknown when the kind or the record is not there.
    [[nodiscard]] Result<Entry> Find(std::string_view kind, std::string_view record) const;

    // value: JSON, null to take the member out. Any value is taken, and Check says what is wrong with it: what an author
    // types is not lost. Unknown for a field the editor only shows as written, and for the id: others refer to it.
    [[nodiscard]] Result<void> Set(const std::string& path, std::string_view member, std::string_view value);
    // One more at the end of a list: this value, or what a new one starts with. Where one is picked by chance it has the
    // chance asked for, and the others keep theirs to one another; the first has all of it. The place of the new one.
    static constexpr double kNewChance = 0.1;
    [[nodiscard]] Result<std::string> AddRow(const std::string& path, std::string_view list, std::optional<std::string> value = {},
                                             std::optional<double> chance = {});
    // Its chance goes to the others in proportion.
    [[nodiscard]] Result<void> RemoveRow(const std::string& path, std::string_view row);
    // 0 to 1; what the others have changes in proportion, or the payer's alone: one of the same list, by its number.
    [[nodiscard]] Result<void> SetChance(const std::string& path, std::string_view row, double chance, std::optional<std::size_t> payer = {});
    // Of each row; an error for a list none is picked from by chance, or with a weight that is not one.
    [[nodiscard]] Result<std::vector<double>> ChancesOf(const std::string& path, std::string_view list) const;
    // A new record that says what this one does, under an id of its own. It is a step of its kind's index: Undo there takes
    // it back, and Redo brings it again with what was changed in it since. Its content path.
    [[nodiscard]] Result<std::string> Copy(const Entry& from, std::string_view id);
    // Out of its index, and with the next save its file and its registration go. A step of the index as well: Undo there
    // brings it back as it was. Only one nothing uses, of a kind that takes new ones.
    [[nodiscard]] Result<void> Remove(const Entry& entry);

    // The changes of that file from here to EndDrag are one step, or none after CancelDrag. One at a time; it is not saved
    // before it has ended.
    [[nodiscard]] Result<void> BeginDrag(const std::string& path);
    void EndDrag();
    void CancelDrag();
    [[nodiscard]] bool IsDragged() const noexcept { return !dragged_.empty(); }

    // Of a record or an index, by its content path.
    [[nodiscard]] bool CanUndo(const std::string& path) const;
    [[nodiscard]] bool CanRedo(const std::string& path) const;
    bool Undo(const std::string& path);
    bool Redo(const std::string& path);
    // Which of its steps a file is at, and which one Redo brings again; 0: none. What a step was about is known by it.
    [[nodiscard]] std::uint64_t StepOf(const std::string& path) const;
    [[nodiscard]] std::uint64_t NextStepOf(const std::string& path) const;
    // The record that the last step of that index put in; empty: it put in none.
    [[nodiscard]] std::string LastIn(const std::string& index) const;

    // No file was changed here, and none had a draft: read again, all of it would be as it is.
    [[nodiscard]] bool IsUntouched() const noexcept { return documents_.empty(); }
    // What the game has besides the records was read again: the other lists, the maps, and which file each id is. written:
    // files that were changed by another way than a save. Nothing is left here of what they were, and no step leads there; nor
    // of a file that changed and has nothing here that is not saved.
    void Follow(const Project& again, std::span<const std::string> written = {});
    // The files with something that is kept nowhere yet, neither in the game's file nor as a draft.
    [[nodiscard]] std::vector<std::string> Unkept() const;
    // Those that are drafts, as they are here or as they were at some step.
    [[nodiscard]] std::vector<std::string> Drafted() const;
    // The files that are not as the disk has them, for asking the game about.
    [[nodiscard]] std::vector<Candidate> Changed() const;
    // The last step of every file.
    [[nodiscard]] Result<std::vector<SaveRequest>> BeginSave() override;
    void EndSave(const PendingSave::Outcomes* outcomes) override;

private:
    // A record or an index. One made here is in documents_ also when its index does not name it, and there may be no file.
    struct Document final {
        DataFile file;
        FileVersion base; // the version of the game's file it was made from
        std::optional<std::uint64_t> kept{}; // the step that is the draft there; none: there is none from here
    };
    struct IndexStep final {
        std::string path;
        // What the record said on the other side of the step, when this one took the place of another with its id.
        std::optional<DataFile> other{};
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
    void ReadDisk();
    void Derive(); // all_, from the disk's and the documents
    void TakeUp(SaveRequest draft);
    [[nodiscard]] const RecordKind* IndexOf(std::string_view path) const;
    // Its index does not name it at this step: it was made here and taken back, or taken out.
    [[nodiscard]] bool IsUnlisted(const std::string& path) const;
    // Nothing of it is still to go into the game's files.
    [[nodiscard]] bool IsDone(const std::string& path, const Document& document) const;
    [[nodiscard]] Result<Document*> OpenOne(const std::string& path);
    // The record a step of that index is about is as it was on the side the index has gone to.
    void Turn(const std::string& index, std::uint64_t step);
    // To put one in or take one out: each of its rows is one of the kind's entries then, in their order.
    [[nodiscard]] Result<Document*> OpenIndex(const RecordKind& kind);
    [[nodiscard]] Result<List> ListAt(const std::string& path, std::string_view place) const;
    [[nodiscard]] Result<std::pair<List, std::size_t>> RowAt(const std::string& path, std::string_view row) const;
    // As one step, with the new chances of a list.
    [[nodiscard]] Result<void> Commit(const std::string& path, const std::vector<Change>& changes, const std::map<std::string, Chances>& chances = {});
    [[nodiscard]] Result<void> Commit(const std::string& path, std::vector<Change> changes, const List& list, const Chances& chances);

    std::shared_ptr<const Project> project_;
    Workspace workspace_;
    Records disk_;
    std::shared_ptr<const Records> all_;
    std::optional<GYO::Engine::Asset::Content> catalogs_;
    std::map<std::string, Document, std::less<>> documents_;
    std::map<std::string, std::map<std::uint64_t, IndexStep>, std::less<>> indexSteps_; // by the index and the step's number
    Problems draftsLeft_;
    std::string dragged_; // the file; empty: none
};

} // namespace editor::data
