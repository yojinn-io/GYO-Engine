#pragma once

// The prompt before a tool loses unsaved changes (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md,
// section 4.2, point 8, and section 7.8.6): before its window closes, and before it replaces the document (Open, New).
// imgui_tool_window's Resource: the tool says whether something is unsaved; imgui_tool_window's ClosePrompt System
// reads window's WindowCloseRequested (the window's close button, or the tool's own Quit, which sends one) and closes
// the window (WindowRequest::close) when nothing is unsaved; otherwise it asks with a Dear ImGui modal. A tool asks
// the same before a replacement (ReplaceRequested) and does it once the answer lets it (TakeReplace). imgui_tool_window
// turns the window Module's own closing off (WindowRequest::closeWhenRequested), so only this decides.
//
// The answers are Godot's (editor/editor_node.cpp: "Save & Close", "Don't Save", Cancel): Save is offered only by a
// tool that saves on it (OfferSave), and goes on only when the save succeeded (SaveDone).

#include <cstdint>
#include <string>
#include <utility>

namespace GYO::Plugins::ImguiToolWindow {

enum class CloseAnswer : std::uint8_t {
    Save,        // save, then go on once it is saved (a tool that offers it)
    Discard,     // go on and drop the changes ("Don't Save")
    KeepEditing, // do not go on ("Cancel")
};

// What the prompt says, for a tool in another language or in several.
struct PromptText final {
    std::string message = "There are changes that are not saved.";
    std::string title = "Unsaved changes";
    std::string save = "Save";
    std::string discard = "Don't Save";
    std::string cancel = "Cancel";
};

class CloseGuard final {
public:
    static constexpr bool kInSummary = false;

    // The tool's: whether going on now would lose something, and what the prompt says about it.
    void SetUnsaved(const bool unsaved) noexcept { unsaved_ = unsaved; }
    [[nodiscard]] bool Unsaved() const noexcept { return unsaved_; }
    void SetMessage(std::string message) { text_.message = std::move(message); }
    [[nodiscard]] const std::string& Message() const noexcept { return text_.message; }
    // The tool's, at any time: the prompt that is up changes with it.
    void SetText(PromptText text) { text_ = std::move(text); }
    [[nodiscard]] const PromptText& Text() const noexcept { return text_; }
    // The tool's: the prompt offers Save, and the tool saves when TakeSaveRequest says so.
    void OfferSave(const bool offered) noexcept { saveOffered_ = offered; }
    [[nodiscard]] bool SaveOffered() const noexcept { return saveOffered_; }

    // The prompt is up: a close or a replacement was asked for while something was unsaved, and not answered yet.
    [[nodiscard]] bool Asking() const noexcept { return state_ == State::Asking; }
    // What the prompt is up for.
    [[nodiscard]] bool AskingBeforeReplace() const noexcept { return Asking() && forReplace_; }
    // The operator's answer while Asking (the prompt's buttons, or the tool's own). Without a question, or Save when
    // the tool does not offer it, it does nothing.
    void Answer(const CloseAnswer answer) noexcept {
        if (state_ != State::Asking) return;
        switch (answer) {
        case CloseAnswer::Save:
            if (saveOffered_) state_ = State::Saving;
            break;
        case CloseAnswer::Discard: state_ = forReplace_ ? State::Replacing : State::Closing; break;
        case CloseAnswer::KeepEditing: state_ = State::Idle; break;
        }
    }

    // The tool's, after Save was answered: true once, when it is to save now (opening its own "save as" first when
    // the document has no file yet). It then tells the outcome with SaveDone.
    [[nodiscard]] bool TakeSaveRequest() noexcept {
        if (state_ != State::Saving || saving_) return false;
        saving_ = true;
        return true;
    }
    // The tool's: the save asked for by TakeSaveRequest is done. Saved: the close or the replacement goes on; not
    // saved (it failed, or the operator cancelled the "save as"): nothing goes on.
    void SaveDone(const bool saved) noexcept {
        if (state_ != State::Saving) return;
        saving_ = false;
        state_ = !saved ? State::Idle : forReplace_ ? State::Replacing : State::Closing;
    }
    // The save the prompt asked for is under way (between TakeSaveRequest and SaveDone).
    [[nodiscard]] bool Saving() const noexcept { return state_ == State::Saving; }

    // The tool's, before it replaces the document: true when it may now (nothing unsaved); otherwise the prompt is up
    // and the tool waits for TakeReplace. Ignored (false) while another question or save is under way.
    [[nodiscard]] bool ReplaceRequested() noexcept {
        if (!unsaved_) return true;
        if (state_ != State::Idle) return false;
        state_ = State::Asking;
        forReplace_ = true;
        return false;
    }
    // The tool's: the answer that lets the replacement go on, taken once.
    [[nodiscard]] bool TakeReplace() noexcept {
        if (state_ != State::Replacing) return false;
        state_ = State::Idle;
        return true;
    }

    // ClosePrompt's: a close was asked for. True when the window is to close now (nothing unsaved, even while a
    // question is up); otherwise the question is up.
    [[nodiscard]] bool CloseRequested() noexcept {
        state_ = unsaved_ ? State::Asking : State::Idle;
        forReplace_ = false;
        saving_ = false;
        return !unsaved_;
    }
    // ClosePrompt's: the answer that closes, taken once.
    [[nodiscard]] bool TakeClosing() noexcept {
        if (state_ != State::Closing) return false;
        state_ = State::Idle;
        return true;
    }

private:
    enum class State : std::uint8_t { Idle, Asking, Saving, Closing, Replacing };
    bool unsaved_ = false;
    bool saveOffered_ = false;
    PromptText text_;
    State state_ = State::Idle;
    // What the question is for: a replacement (true) or the window's close.
    bool forReplace_ = false;
    // TakeSaveRequest gave the save to the tool and SaveDone has not come.
    bool saving_ = false;
};

} // namespace GYO::Plugins::ImguiToolWindow
