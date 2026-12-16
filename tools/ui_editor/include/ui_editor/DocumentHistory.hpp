#pragma once

#include "ui_editor/UiSource.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

// The document being edited, with Undo and Redo, by whole snapshots (master's UndoStack: a UI document is a small
// authoring file, and a whole snapshot makes a reparent or a removal exactly undoable). Each change is one step and a
// step back gives the document exactly as it was before it; which members hold a broken reference is part of each
// step, so Undo gives it back. A continuous edit (a drag) is a transaction: the changes made in it show at once and
// become one step when it ends. The history keeps the newest kCapacity states (master's 256); the document is unsaved
// whenever it is not the state last saved.
namespace ui_editor {

struct DocumentState final {
    UiDocument document;
    BrokenFields broken;
};

// Whether two states are the same: their broken members, and their documents as the codec writes them (a document the
// codec does not write is the same as none: what cannot be compared is a change).
[[nodiscard]] bool SameState(const DocumentState& left, const DocumentState& right);

class DocumentHistory final {
public:
    static constexpr std::size_t kCapacity = 256;

    // saved: the state is what a file holds, or has nothing to lose (a new document); false: what no file holds (an
    // imported document, unsaved in every state, the first one too).
    explicit DocumentHistory(DocumentState state, bool saved = true);

    // The current state; in a transaction, the transaction's.
    [[nodiscard]] const DocumentState& Current() const noexcept;
    [[nodiscard]] const UiDocument& Document() const noexcept { return Current().document; }
    [[nodiscard]] const BrokenFields& Broken() const noexcept { return Current().broken; }

    // A copy of the current state to change and Commit.
    [[nodiscard]] DocumentState Draft() const { return Current(); }
    // Keeps the draft: in a transaction as the transaction's state; otherwise as the next step (dropping the redo
    // steps, and the oldest step past kCapacity) unless it is the same as the current state (SameState).
    void Commit(DocumentState draft);

    // A transaction from the current state. Beginning one while one is open is a Programmer Error.
    void BeginTransaction();
    // The transaction's state becomes one step, unless it is the same as the state it began from.
    void EndTransaction();
    // The state the transaction began from is current again.
    void CancelTransaction();
    [[nodiscard]] bool InTransaction() const noexcept { return transaction_.has_value(); }

    // Not in a transaction.
    [[nodiscard]] bool CanUndo() const noexcept { return !transaction_ && current_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return !transaction_ && current_ + 1 < states_.size(); }
    bool Undo();
    bool Redo();
    // The states kept, the current one included.
    [[nodiscard]] std::size_t Steps() const noexcept { return states_.size(); }
    // Grows whenever the current state may have changed (a commit, a transaction begun, ended or cancelled, an undo or
    // a redo): what a view of the document compares to know whether to read it again.
    [[nodiscard]] std::uint64_t Revision() const noexcept { return revision_; }

    // The current state is what the file now holds (outside a transaction).
    void MarkSaved() noexcept { saved_ = current_; }
    // Whether the current state, a transaction's too, is not what the file holds. A transaction's state is compared
    // (SameState) once per Revision().
    [[nodiscard]] bool Unsaved() const;

private:
    void Push(DocumentState state);

    std::vector<DocumentState> states_;
    std::size_t current_ = 0;
    // The state the file holds; none once that state is no longer in the history.
    std::optional<std::size_t> saved_;
    std::optional<DocumentState> transaction_;
    std::uint64_t revision_ = 0;
    // Unsaved() of the transaction's state, at a revision.
    mutable std::optional<std::pair<std::uint64_t, bool>> transactionUnsaved_;
};

} // namespace ui_editor
