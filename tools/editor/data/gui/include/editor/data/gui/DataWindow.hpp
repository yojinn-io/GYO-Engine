#pragma once

#include "editor/data/Operations.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/json/Writer.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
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
    // The one the author clicked; none otherwise. Good until the next change. saysWhyNot: also why the game said nothing.
    [[nodiscard]] const Problem* DrawProblems(const editor::gui::Speech& speech, bool saysWhyNot) const;
    [[nodiscard]] static std::vector<editor::gui::Hint> Hints(const editor::gui::Speech& speech);

    // Of what is looked at. A copy is a step of its kind's index: it is taken back where it is looked at, and brought
    // again from its kind's page. So is one that is removed, which is brought back from there.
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
    // What was looked at before and after; one that is no more is left out.
    void GoBack() { Step(kBack); }
    void GoOn() { Step(kOn); }
    [[nodiscard]] bool CanGoBack() const { return Next(kBack).has_value(); }
    [[nodiscard]] bool CanGoOn() const { return Next(kOn).has_value(); }

    [[nodiscard]] const Documents& Document() const noexcept { return session_.documents; }
    // The records as they are here, for the fields that name them; good until the next change.
    [[nodiscard]] editor::gui::Referred Referred() const;
    // Where all of it is kept.
    [[nodiscard]] KeptIn WhereKept() const noexcept { return kept_; }
    // The editor's and the game's.
    [[nodiscard]] const Problems& Wrong() const noexcept { return problems_; }

private:
    static constexpr std::size_t kOn = 1;
    static constexpr std::size_t kBack = static_cast<std::size_t>(-1);

    // The steps of a kind's index made here: the record that was made or removed in each.
    struct IndexSteps final {
        std::vector<std::string> paths;
        std::size_t made = 0; // those that are not taken back
    };

    void Changed();
    // Changes the record by an operation. Why it could not; empty: it is changed.
    [[nodiscard]] std::string Do(std::string_view operation, const Entry& entry, const std::function<void(GYO::Engine::Json::Writer&)>& arguments);
    // The entry is a copy: a change makes others in its place.
    void Apply(Entry entry, const editor::gui::FieldEdits& edits);
    void EndEdit();
    void GiveUpEdit(); // as it was before it
    [[nodiscard]] const RecordKind* IndexOf(std::string_view path) const;
    [[nodiscard]] const Entry* Shown() const { return Document().All().EntryAt(visited_[at_].path); }
    [[nodiscard]] const RecordKind& ShownKind() const { return *Document().All().Kinds().FindRecord(visited_[at_].kind); }
    // The file whose step is taken back or brought again; empty: there is none.
    [[nodiscard]] std::string UndoneIn() const;
    [[nodiscard]] std::string RedoneIn() const;
    [[nodiscard]] std::optional<std::size_t> Next(std::size_t step) const;
    void Step(std::size_t step);
    [[nodiscard]] const char* StateOf(const std::string& path) const;
    [[nodiscard]] bool IsFound(const Entry& entry) const;

    void DrawNotice(const editor::gui::Speech& speech);
    [[nodiscard]] std::optional<Use> DrawRecord(const editor::gui::Speech& speech, const Entry& entry);
    // The one that is clicked.
    [[nodiscard]] std::optional<Use> DrawUses(const editor::gui::Speech& speech, const Entry& entry) const;
    void DrawKind(const editor::gui::Speech& speech, const RecordKind& kind);
    // Whether one was made: the entry is no more then.
    [[nodiscard]] bool DrawCopy(const editor::gui::Speech& speech, const Entry& entry);
    [[nodiscard]] bool Copy(const Entry& entry);
    // Whether it was: the entry is no more then. used: where the author clicked to go, of those that keep it.
    [[nodiscard]] bool DrawRemove(const editor::gui::Speech& speech, const Entry& entry, std::optional<Use>& used);
    // The change that was just made is one of that index.
    void NoteIndexStep(const std::string& index);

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

    // Where one was: a record, or a kind's page when the path is its index's or the record is no more.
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
    std::map<std::string, IndexSteps, std::less<>> indexSteps_; // by the index
    std::string filter_;
    std::string newId_;
    std::string notCopied_; // why
    std::string notRemoved_; // why

    // Said until the next change.
    std::optional<PendingSave::Outcomes> saved_;
    std::string notSaved_; // why
    std::string notChanged_; // why
};

} // namespace editor::data::gui
