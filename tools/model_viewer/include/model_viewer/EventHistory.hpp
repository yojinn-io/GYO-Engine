#pragma once

#include "model_viewer/ModelEvents.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The document being edited, with Undo and Redo: each edit is one step, a step back gives the document exactly as it
// was before it, and the document is unsaved whenever it is not the state last saved. Every edit keeps the events of a
// clip in order of their seconds (equal seconds: the order they were added); a clip that loses its last event goes.
// What a value may be (CheckModelEvents) is checked when the document is saved, not here. A clip, an event index or a
// sound that is not in the document is a Programmer Error.
namespace model_viewer {

class EventHistory final {
public:
    // saved: the events are what a file holds (an opened file, or the empty document, which has nothing to lose);
    // false: events no file holds (unsaved in every state, the first one too).
    explicit EventHistory(ModelEvents events = {}, bool saved = true);

    [[nodiscard]] const ModelEvents& Events() const noexcept { return states_[current_]; }

    // Adds the event to the model's clip (the clip's entry is made with its first event); returns its index.
    std::size_t AddEvent(std::string_view model, std::string_view clip, Event event);
    // Moves the event to seconds; returns its new index. No step when the seconds do not change.
    std::size_t MoveEvent(std::string_view model, std::string_view clip, std::size_t index, double seconds);
    // No step when the name does not change.
    void RenameEvent(std::string_view model, std::string_view clip, std::size_t index, std::string name);
    void RemoveEvent(std::string_view model, std::string_view clip, std::size_t index);
    // Adds the event's sound or replaces it; no step when it does not change.
    void SetSound(std::string_view event, EventSound sound);
    void RemoveSound(std::string_view event);
    // No step when it does not change.
    void SetPreviewMesh(std::optional<std::string> path);

    [[nodiscard]] bool CanUndo() const noexcept { return current_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return current_ + 1 < states_.size(); }
    bool Undo();
    bool Redo();

    // The current state is what the file now holds.
    void MarkSaved() noexcept { saved_ = current_; }
    [[nodiscard]] bool Unsaved() const noexcept { return saved_ != current_; }

private:
    // A copy of the current state to change; becomes the next step when Commit keeps it.
    [[nodiscard]] ModelEvents Draft() const { return Events(); }
    // Keeps the draft as the next step (dropping the redo steps) unless it equals the current state.
    void Commit(ModelEvents draft);

    std::vector<ModelEvents> states_;
    std::size_t current_ = 0;
    // The state the file holds; none once that state is no longer in the history.
    std::optional<std::size_t> saved_;
};

// Where a dragged marker stops: inside [0, durationSeconds]. A number typed in is not clamped; the save refuses it
// (CheckModelEvents) when it is not a time a document holds.
[[nodiscard]] double DragSeconds(double seconds, double durationSeconds) noexcept;

} // namespace model_viewer
