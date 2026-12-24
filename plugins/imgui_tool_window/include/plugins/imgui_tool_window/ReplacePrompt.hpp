#pragma once

// A tool's side of the unsaved prompt before it replaces its document (CloseGuard.hpp): the replacement asked for kept
// until the prompt's answer lets it go on, and the prompt's Save done by the tool, through its own "save as" when the
// document has no file yet. Each tool kept the same few members and turns for it; they are here, in the order they are
// called each frame:
//
//   prompt.Begin(guard, unsaved)               // the tool's System starts: the prompt offers Save, knows what is unsaved
//   prompt.SaveAsAnswered(guard, saved)        // the tool's "save as" was answered (chosen and saved, or not)
//   if (auto r = prompt.Ask(guard, request))   // New or Open asked for (a menu, a dialog's answer): done now when the
//       Replace(*r);                           //   answer is there
//   if (auto r = prompt.Turn(guard, saveNow))  // the prompt's answers: Save saved by saveNow, the replacement let go on
//       Replace(*r);
//   prompt.End(guard, unsaved)                 // the tool drew: what ClosePrompt, after the tool, reads
//
// Request is the tool's own: what replaces the document (for example std::variant<NewDocument, OpenDocument>).

#include "plugins/imgui_tool_window/CloseGuard.hpp"

#include <concepts>
#include <optional>
#include <type_traits>
#include <utility>

namespace GYO::Plugins::ImguiToolWindow {

template <class Request>
class ReplacePrompt final {
public:
    // The frame's first turn, before anything asks for a replacement: the prompt offers Save (the tool saves on it, in
    // Turn) and knows whether something is unsaved.
    void Begin(CloseGuard& guard, const bool unsaved) const noexcept {
        guard.OfferSave(true);
        guard.SetUnsaved(unsaved);
    }

    // A replacement asked for: returned when it is to be done now (nothing unsaved). Otherwise it is kept, the last one
    // asked for, until the prompt's answer lets it go on (Turn).
    [[nodiscard]] std::optional<Request> Ask(CloseGuard& guard, Request request) {
        pending_ = std::move(request);
        if (!guard.ReplaceRequested()) return std::nullopt;
        return std::exchange(pending_, std::nullopt);
    }

    // The prompt's turns, each frame. When its Save was answered, saveNow() saves: true when it saved, false when it
    // failed, none when it opened the tool's "save as" instead (its outcome then told by SaveAsAnswered). Returns the
    // replacement the answer let go on.
    template <class SaveNow>
        requires std::same_as<std::invoke_result_t<SaveNow&>, std::optional<bool>>
    [[nodiscard]] std::optional<Request> Turn(CloseGuard& guard, SaveNow&& saveNow) {
        if (guard.TakeSaveRequest()) {
            if (const std::optional<bool> saved = saveNow()) {
                guard.SaveDone(*saved);
            } else {
                savingAs_ = true;
            }
        }
        if (!guard.TakeReplace()) return std::nullopt;
        return std::exchange(pending_, std::nullopt);
    }

    // The tool's "save as" answered, whoever opened it: saved when a path was chosen and the save succeeded. When Turn
    // opened it for the prompt, the outcome is the prompt's.
    void SaveAsAnswered(CloseGuard& guard, const bool saved) noexcept {
        if (std::exchange(savingAs_, false)) guard.SaveDone(saved);
    }

    // The frame's last turn, after the tool changed its document: what ClosePrompt (after the tool) reads.
    void End(CloseGuard& guard, const bool unsaved) const noexcept { guard.SetUnsaved(unsaved); }

private:
    std::optional<Request> pending_;
    // Turn opened the tool's "save as" for the prompt's Save.
    bool savingAs_ = false;
};

} // namespace GYO::Plugins::ImguiToolWindow
