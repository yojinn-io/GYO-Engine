#pragma once

#include "editor/data/Operations.hpp"
#include "editor/data/gui/RecordTable.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <cstddef>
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

// The data's workspace: the kinds the game has, the records of each, and the one that is looked at. Every change goes
// through the workspace's operations. The editor's window gives each part its place.
namespace editor::data::gui {

class DataWindow final {
public:
    DataWindow(std::shared_ptr<const Project> project, Workspace workspace);

    // Once a frame, before what is drawn: what follows from the last changes.
    void Update(float seconds);

    // As the maps' (level/gui/LevelWindow.hpp).
    void AskAgain() noexcept { asked_ = 0; }
    [[nodiscard]] bool WantsCheck() const noexcept;
    [[nodiscard]] std::vector<Candidate> Asked();
    void Hear(const Result<CheckAnswer>& answer);
    [[nodiscard]] Savable& SaveBegins();
    [[nodiscard]] Savable& Part() noexcept { return session_.documents; }
    void NotSaved(const Error& error);
    void Saved(const PendingSave::Outcomes& outcomes);

    void DrawList(const editor::gui::Speech& speech);
    // Where the author clicked to go, if it is a map's: that is not this workspace's to show.
    [[nodiscard]] std::optional<Use> DrawPage(const editor::gui::Speech& speech);
    // The fields of the record of that file, to be changed beside what another workspace shows, and what refers to it; or
    // those of one row of a list in it, "spawns[2]". elsewhere: the fields of the record that have another place; its id is
    // never there. Where the author clicked to go; nothing is drawn for a file that is no record.
    [[nodiscard]] std::optional<Use> DrawFieldsOf(const editor::gui::Speech& speech, const std::string& path, const std::string& row = {},
                                                  std::vector<std::string> elsewhere = {});
    // For a workspace that shows a part of a file in its own way: one step of that file, or an error and nothing is changed.
    [[nodiscard]] Result<void> Change(const std::string& path, const std::function<Result<void>(Documents& documents)>& change);
    bool UndoIn(const std::string& path);
    bool RedoIn(const std::string& path);
    [[nodiscard]] bool IsEditing(const std::string_view path) const noexcept { return editing_ == path; }
    void EndEdit();
    // A sound the author asked for: which one of the catalogs, and how loud the game plays it.
    struct Sound final {
        std::string id;
        double gain = 1;
    };
    [[nodiscard]] std::optional<Sound> TakeSound() { return std::exchange(sound_, std::nullopt); }
    void NotHeard(std::string why) { notHeard_ = std::move(why); }
    // Whether there is something to hear one with.
    void CanListen(bool can) noexcept { canListen_ = can; }
    // The one the author clicked; none otherwise. Good until the next change. saysWhyNot: also why the game said nothing.
    [[nodiscard]] const Problem* DrawProblems(const editor::gui::Speech& speech, bool saysWhyNot) const;
    [[nodiscard]] std::vector<editor::gui::Hint> Hints(const editor::gui::Speech& speech) const;

    // Of what is looked at. A copy is a step of its kind's index: it is taken back where it is looked at, and brought
    // again from its kind's page. So is one that is removed, which is brought back from there. What was changed in a
    // kind's table is taken back there too, as long as the record was not changed on its own page since.
    void Undo();
    void Redo();
    [[nodiscard]] bool CanUndo() const { return !editing_.empty() || !UndoneIn().empty(); }
    [[nodiscard]] bool CanRedo() const { return !RedoneIn().empty(); }

    // Whether a file is one of this workspace: a record, or the index of a kind.
    [[nodiscard]] bool Has(std::string_view path) const;
    // Shows that record, at that member of it, or the kind of that index. False, and nothing is done, for another file.
    bool GoTo(std::string_view path, std::string member = {});
    // Its path, for GoTo.
    [[nodiscard]] const std::string& Place() const;
    // Else the records are only read, for what refers to them.
    [[nodiscard]] bool HasPages() const { return std::ranges::any_of(Document().All().Kinds().records, &RecordKind::hasPage); }
    // What people call the record or the kind whose file that is; empty for another file.
    [[nodiscard]] std::string NameAt(const editor::gui::Speech& speech, std::string_view path) const;
    // What was looked at before and after; one that is no more is left out.
    void GoBack() { Step(kBack); }
    void GoOn() { Step(kOn); }
    [[nodiscard]] bool CanGoBack() const { return Next(kBack).has_value(); }
    [[nodiscard]] bool CanGoOn() const { return Next(kOn).has_value(); }

    [[nodiscard]] const Documents& Document() const noexcept { return session_.documents; }
    void Follow(const Project& again, const std::span<const std::string> written = {}) {
        session_.documents.Follow(again, written);
        isNew_ = true;
    }
    // The records as they are here, for the fields that name them; good until the next change.
    [[nodiscard]] editor::gui::Referred Referred() const;
    // Where all of it is kept.
    [[nodiscard]] KeptIn WhereKept() const noexcept { return kept_; }
    // The editor's and the game's.
    [[nodiscard]] const Problems& Wrong() const noexcept { return problems_; }

private:
    static constexpr std::size_t kOn = 1;
    static constexpr std::size_t kBack = static_cast<std::size_t>(-1);

    void Changed();
    // Changes the record by an operation. Why it could not; empty: it is changed.
    [[nodiscard]] std::string Do(std::string_view operation, const Entry& entry, const std::function<void(GYO::Engine::Json::Writer&)>& arguments);
    [[nodiscard]] std::string Do(const Entry& entry, const editor::gui::FieldEdits::Edit& edit);
    // In place of the last change of a chance: one alone pays for it.
    void HavePay(const Entry& entry, const editor::gui::FieldEdits::Edit& edit);
    // Whether there is a page for what a list names.
    [[nodiscard]] std::function<bool(const std::string& list)> Goes() const;
    // Why what a field of the entry names is not heard; empty: it is.
    [[nodiscard]] std::function<std::string(std::string_view member, const Field& field)> NotHeardIn(const Entry& entry) const;
    // A sound is played; the file to go to is returned, when one was clicked.
    [[nodiscard]] std::string AskedIn(const Entry& entry, const editor::gui::FieldEdits& edits);
    // The entry is a copy: a change makes others in its place. place: the page it is changed on; empty: none of these.
    void Apply(Entry entry, const editor::gui::FieldEdits& edits, std::string place);
    void GiveUpEdit(); // as it was before it
    [[nodiscard]] const RecordKind* IndexOf(std::string_view path) const;
    [[nodiscard]] const Entry* Shown() const { return Document().All().EntryAt(visited_[at_].path); }
    // Of a file that is none of these records' it is not known here.
    [[nodiscard]] bool MayLead(std::string_view path) const;
    [[nodiscard]] const RecordKind& ShownKind() const { return *Document().All().Kinds().FindRecord(visited_[at_].kind); }
    // The file whose step is taken back or brought again; empty: there is none.
    [[nodiscard]] std::string UndoneIn() const;
    void DoneOnPage(const std::string& index, const std::string& path); // that file's last step, on the page of that index
    [[nodiscard]] std::string RedoneIn() const;
    [[nodiscard]] std::optional<std::size_t> Next(std::size_t step) const;
    void Step(std::size_t step);
    [[nodiscard]] const char* StateOf(const std::string& path) const;
    // For people: the one file of a kind is called what the kind is.
    [[nodiscard]] std::string NameOf(const editor::gui::Speech& speech, const Entry& entry) const;
    [[nodiscard]] std::string NameWithKind(const editor::gui::Speech& speech, const Entry& entry, std::string_view between) const;
    [[nodiscard]] bool IsFound(const editor::gui::Speech& speech, const Entry& entry) const;
    // Beside what was drawn, where that file is not saved.
    void DrawState(const editor::gui::Speech& speech, const std::string& path) const;


    void DrawNotice(const editor::gui::Speech& speech);
    // Why something was not changed or not heard.
    void DrawRefused(const editor::gui::Speech& speech) const;
    [[nodiscard]] std::optional<Use> DrawRecord(const editor::gui::Speech& speech, const Entry& entry);
    // The one that is clicked.
    [[nodiscard]] std::optional<Use> DrawUses(const editor::gui::Speech& speech, const Entry& entry) const;
    void DrawKind(const editor::gui::Speech& speech, const RecordKind& kind);
    // Those of a kind without a number of its own.
    void DrawNames(const editor::gui::Speech& speech, const RecordKind& kind);
    // Whether one was made: the entry is no more then.
    [[nodiscard]] bool DrawCopy(const editor::gui::Speech& speech, const Entry& entry);
    [[nodiscard]] bool Copy(const Entry& entry);
    // Whether it was: the entry is no more then. used: where the author clicked to go, of those that keep it.
    [[nodiscard]] bool DrawRemove(const editor::gui::Speech& speech, const Entry& entry, std::optional<Use>& used);

    Session session_;
    std::uint64_t step_ = 1; // of all files together
    std::uint64_t asked_ = 0; // the game was, about that step
    std::uint64_t saving_ = 0;
    float still_ = 0; // seconds since the last change
    bool hears_ = false; // what the game is asked is about this
    bool isNew_ = true; // what follows from the files is to be found again

    Problems own_;
    Problems games_;
    Problems problems_;
    std::optional<Phrase> unheard_; // why the game said nothing
    KeptIn kept_ = KeptIn::File;
    std::map<std::string, KeptIn, std::less<>> notInFile_; // and where they are

    // Where one was: a record, or a kind's page when the path is its index's or the record is no more. Of a kind that is one
    // file that is its page.
    struct Visit final {
        std::string kind;
        std::string path;
    };
    std::vector<Visit> visited_;
    std::size_t at_ = 0;
    bool reveal_ = true; // in the list
    std::string revealField_; // on the page
    std::string drawn_; // the place the page was of
    std::string editing_; // the file whose value is being typed or dragged; empty: none
    std::string editingAt_; // and the place where
    // What was done on each kind's page, by its index, in that order; those that were taken back too.
    struct PageStep final {
        std::string path;
        std::uint64_t step;
    };
    std::map<std::string, std::vector<PageStep>, std::less<>> pageSteps_;
    RecordTable table_;
    // The chance that was changed last: said of while that is the file's last step.
    struct Chance final {
        std::string path;
        std::uint64_t step = 0;
        editor::gui::ChancesShown::Change change;
    };
    std::optional<Chance> chance_;
    std::optional<editor::gui::ChancesShown::Refused> refused_; // on the page that is shown; until the next change
    std::string filter_;
    std::string newId_;
    std::string notCopied_; // why
    std::string notRemoved_; // why

    // Said until the next change.
    std::optional<PendingSave::Outcomes> saved_;
    std::string notSaved_; // why
    std::string notChanged_; // why
    std::string notHeard_; // why

    std::optional<Sound> sound_;
    bool canListen_ = false;
};

} // namespace editor::data::gui
