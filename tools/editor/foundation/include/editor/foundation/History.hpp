#pragma once

#include "engine/base/Assert.hpp"

#include <concepts>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

// Undo and Redo of one document, by whole states: a step back gives the document exactly as it was. State is cheap to
// copy (a document of shared, unchanged parts) and compares by value. There is no limit on the steps. A drag is a
// transaction: what it changes shows at once and becomes one step when it ends. After tools/ui_editor's DocumentHistory.
namespace editor {

template <std::copyable State>
    requires std::equality_comparable<State>
class History final {
public:
    // saved: the state is what the file holds; false: a draft or a backup taken up again.
    explicit History(State state, const bool saved = true) {
        states_.push_back(std::move(state));
        if (saved) saved_ = 0;
    }

    // In a transaction, the transaction's.
    [[nodiscard]] const State& Current() const noexcept { return transaction_ ? *transaction_ : states_[current_]; }

    // The next step (the redo steps go), or in a transaction its new state. The same state again is no step.
    void Commit(State state) {
        if (transaction_) {
            transaction_ = std::move(state);
            return;
        }
        if (state == states_[current_]) return;
        states_.resize(current_ + 1, states_[current_]);
        if (saved_ && *saved_ > current_) saved_.reset();
        states_.push_back(std::move(state));
        ++current_;
    }

    // Beginning one while one is open is a Programmer Error.
    void BeginTransaction() {
        GYO_ASSERT(!transaction_);
        transaction_ = states_[current_];
    }
    void EndTransaction() {
        if (!transaction_) return;
        State state = std::move(*transaction_);
        transaction_.reset();
        Commit(std::move(state));
    }
    void CancelTransaction() { transaction_.reset(); }

    [[nodiscard]] bool CanUndo() const noexcept { return !transaction_ && current_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return !transaction_ && current_ + 1 < states_.size(); }
    bool Undo() {
        if (!CanUndo()) return false;
        --current_;
        return true;
    }
    bool Redo() {
        if (!CanRedo()) return false;
        ++current_;
        return true;
    }

    void MarkSaved() noexcept { saved_ = current_; }
    // The file now holds this state, taken from the history a while ago; the latest one like it.
    void MarkSaved(const State& state) {
        saved_.reset();
        for (std::size_t at = states_.size(); at-- > 0 && !saved_;) {
            if (states_[at] == state) saved_ = at;
        }
    }
    [[nodiscard]] bool Unsaved() const {
        return saved_ != current_ || (transaction_ && !(*transaction_ == states_[current_]));
    }

private:
    std::vector<State> states_;
    std::size_t current_ = 0;
    // The state the file holds; none once it is no longer in the history.
    std::optional<std::size_t> saved_;
    std::optional<State> transaction_;
};

} // namespace editor
