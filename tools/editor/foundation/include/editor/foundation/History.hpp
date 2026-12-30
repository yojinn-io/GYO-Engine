#pragma once

#include "engine/base/Assert.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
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
    // Every step's number is its own in this history, also when a later one takes its place.
    struct Step final {
        std::uint64_t number = 0;
        State state;
    };

    // saved: the state is what the file holds; false: a draft or a backup taken up again.
    explicit History(State state, const bool saved = true) {
        steps_.push_back({next_++, std::move(state)});
        if (saved) saved_ = steps_.front().number;
    }

    // In a transaction, the transaction's.
    [[nodiscard]] const State& Current() const noexcept { return transaction_ ? *transaction_ : Last().state; }
    // The step an open transaction started from: what a save takes.
    [[nodiscard]] const Step& Last() const noexcept { return steps_[current_]; }

    // The step Redo goes to; 0: there is none.
    [[nodiscard]] std::uint64_t NextNumber() const noexcept { return CanRedo() ? steps_[current_ + 1].number : 0; }

    // The next step (the redo steps go), or in a transaction its new state. The same state again is no step.
    void Commit(State state) {
        if (transaction_) {
            transaction_ = std::move(state);
            return;
        }
        if (state == Last().state) return;
        steps_.erase(steps_.begin() + static_cast<std::ptrdiff_t>(current_) + 1, steps_.end());
        steps_.push_back({next_++, std::move(state)});
        ++current_;
    }

    // Beginning one while one is open is a Programmer Error.
    void BeginTransaction() {
        GYO_ASSERT(!transaction_);
        transaction_ = Last().state;
    }
    void EndTransaction() {
        if (!transaction_) return;
        State state = std::move(*transaction_);
        transaction_.reset();
        Commit(std::move(state));
    }
    void CancelTransaction() { transaction_.reset(); }

    [[nodiscard]] bool CanUndo() const noexcept { return !transaction_ && current_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return !transaction_ && current_ + 1 < steps_.size(); }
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

    // The file now holds the step of that number. A save ends later than it began: by then there may be other steps,
    // and the one saved may be gone.
    void MarkSaved(const std::uint64_t number) noexcept { saved_ = number; }
    [[nodiscard]] bool Unsaved() const { return !saved_ || !IsAt(*saved_); }
    // Whether the current state is the step of that number's.
    [[nodiscard]] bool IsAt(const std::uint64_t number) const {
        return number == Last().number && (!transaction_ || *transaction_ == Last().state);
    }

private:
    std::vector<Step> steps_;
    std::size_t current_ = 0;
    std::uint64_t next_ = 1;
    std::optional<std::uint64_t> saved_;
    std::optional<State> transaction_;
};

} // namespace editor
