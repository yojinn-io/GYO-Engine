#include "ui_editor/DocumentHistory.hpp"

#include "engine/base/Assert.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

#include <utility>

namespace ui_editor {

bool SameState(const DocumentState& left, const DocumentState& right) {
    if (!(left.broken == right.broken)) return false;
    const auto leftText = GYO::Engine::Ui::UiDocumentCodec::Serialize(left.document);
    const auto rightText = GYO::Engine::Ui::UiDocumentCodec::Serialize(right.document);
    return leftText && rightText && *leftText == *rightText;
}

DocumentHistory::DocumentHistory(DocumentState state, const bool saved) {
    states_.push_back(std::move(state));
    if (saved) saved_ = 0;
}

const DocumentState& DocumentHistory::Current() const noexcept {
    return transaction_ ? *transaction_ : states_[current_];
}

void DocumentHistory::Push(DocumentState state) {
    if (SameState(state, states_[current_])) return;
    states_.resize(current_ + 1);
    if (saved_ && *saved_ > current_) saved_.reset();
    states_.push_back(std::move(state));
    ++current_;
    if (states_.size() > kCapacity) {
        // The oldest step goes; the state the file holds may go with it.
        states_.erase(states_.begin());
        --current_;
        if (saved_) {
            if (*saved_ == 0) {
                saved_.reset();
            } else {
                --*saved_;
            }
        }
    }
}

void DocumentHistory::Commit(DocumentState draft) {
    ++revision_;
    if (transaction_) {
        *transaction_ = std::move(draft);
        return;
    }
    Push(std::move(draft));
}

void DocumentHistory::BeginTransaction() {
    GYO_ASSERT(!transaction_);
    ++revision_;
    transaction_ = states_[current_];
}

void DocumentHistory::EndTransaction() {
    if (!transaction_) return;
    ++revision_;
    DocumentState state = std::move(*transaction_);
    transaction_.reset();
    Push(std::move(state));
}

void DocumentHistory::CancelTransaction() {
    ++revision_;
    transaction_.reset();
}

bool DocumentHistory::Undo() {
    if (!CanUndo()) return false;
    ++revision_;
    --current_;
    return true;
}

bool DocumentHistory::Redo() {
    if (!CanRedo()) return false;
    ++revision_;
    ++current_;
    return true;
}

bool DocumentHistory::Unsaved() const {
    if (saved_ != current_) return true;
    if (!transaction_) return false;
    if (!transactionUnsaved_ || transactionUnsaved_->first != revision_) {
        transactionUnsaved_.emplace(revision_, !SameState(*transaction_, states_[current_]));
    }
    return transactionUnsaved_->second;
}

} // namespace ui_editor
