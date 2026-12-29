#pragma once

#include "editor/data/Chances.hpp"
#include "editor/data/FileContent.hpp"
#include "editor/foundation/History.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace editor::data {

struct Change final {
    // As a problem names it, "pools[0].entries[2].weight"; one after a list's last adds there.
    std::string member;
    // JSON; none to take it out. Any value is taken, and a check says what is wrong with it: what an author types is not
    // lost.
    std::optional<std::string> value;
};

// One file of a game's data open for changing, with its steps back. What the description does not know is kept as
// written.
class DataFile final {
public:
    [[nodiscard]] static Result<DataFile> Read(std::string text, std::string path);
    // One the game does not have yet.
    [[nodiscard]] static DataFile New(std::shared_ptr<const FileContent> content, std::string path);

    [[nodiscard]] const std::string& Path() const noexcept { return path_; }
    [[nodiscard]] const std::shared_ptr<const FileContent>& Now() const noexcept { return history_.Current().content; }

    // One after the other, as one step. When one cannot be made it is an error, and nothing changes.
    [[nodiscard]] Result<void> Set(std::span<const Change> changes, const std::map<std::string, Chances>& chances = {});
    [[nodiscard]] Result<void> Set(const Change& change) { return Set(std::span(&change, 1)); }

    [[nodiscard]] bool CanUndo() const noexcept { return history_.CanUndo(); }
    [[nodiscard]] bool CanRedo() const noexcept { return history_.CanRedo(); }
    bool Undo() { return history_.Undo(); }
    bool Redo() { return history_.Redo(); }
    // The step's own, also after Undo and Redo: what goes with a step is kept by it.
    [[nodiscard]] std::uint64_t StepNumber() const noexcept { return history_.Last().number; }
    // That Redo brings again; 0: none.
    [[nodiscard]] std::uint64_t NextStepNumber() const noexcept { return history_.NextNumber(); }
    // Whether it is as at that step: in a drag it may not be.
    [[nodiscard]] bool IsAt(const std::uint64_t step) const { return history_.IsAt(step); }
    // The changes from here to EndDrag are one step, or none after CancelDrag.
    void BeginDrag() { history_.BeginTransaction(); }
    void EndDrag() { history_.EndTransaction(); }
    void CancelDrag() { history_.CancelTransaction(); }

    // The chances of a list as they were set at this step or before it: Chances::scale is not in the file. The list may
    // say others by now.
    [[nodiscard]] const Chances* ChancesOf(const std::string& list) const;

    // The file with what is here now. While that is what the file said it is the file's own text, whatever its layout.
    [[nodiscard]] std::string Write() const;

private:
    struct State final {
        std::shared_ptr<const FileContent> content;
        std::map<std::string, Chances> chances{}; // by list
        // By what they say, not by which copy they are.
        friend bool operator==(const State& a, const State& b) {
            return a.content == b.content || a.content->Text() == b.content->Text();
        }
    };
    struct Held final {
        std::string text;
        State says;
    };

    DataFile(std::optional<Held> held, std::string path, State state)
        : held_(std::move(held)), path_(std::move(path)), history_(std::move(state), held_.has_value()) {}

    std::optional<Held> held_; // the file; none: there is none
    std::string path_;
    History<State> history_;
};

} // namespace editor::data
