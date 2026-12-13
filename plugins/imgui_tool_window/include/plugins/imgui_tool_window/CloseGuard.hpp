#pragma once

// The prompt before a tool's window closes with unsaved changes (docs/architecture/target/v2/tools-port-declaration
// .zh-Hant.md, section 4.2, point 8). imgui_tool_window's Resource: the tool says whether something is unsaved; imgui_tool_window's
// ClosePrompt System reads window's WindowCloseRequested (the window's close button, or the tool's own Quit, which
// sends one) and closes the window (WindowRequest::close) when nothing is unsaved; otherwise it asks with a Dear ImGui
// modal. imgui_tool_window turns the window Module's own closing off (WindowRequest::closeWhenRequested), so only this
// decides.

#include <cstdint>
#include <string>
#include <utility>

namespace GYO::Plugins::ImguiToolWindow {

enum class CloseAnswer : std::uint8_t {
    Discard,     // close and drop the changes
    KeepEditing, // stay open
};

class CloseGuard final {
public:
    static constexpr bool kInSummary = false;

    // The tool's: whether closing now would lose something, and what the prompt says about it.
    void SetUnsaved(const bool unsaved) noexcept { unsaved_ = unsaved; }
    [[nodiscard]] bool Unsaved() const noexcept { return unsaved_; }
    void SetMessage(std::string message) { message_ = std::move(message); }
    [[nodiscard]] const std::string& Message() const noexcept { return message_; }

    // The prompt is up: a close was asked for while something was unsaved, and not answered yet.
    [[nodiscard]] bool Asking() const noexcept { return state_ == State::Asking; }
    // The operator's answer while Asking (the prompt's buttons, or the tool's own). Without a question it does
    // nothing.
    void Answer(const CloseAnswer answer) noexcept {
        if (state_ != State::Asking) return;
        state_ = answer == CloseAnswer::Discard ? State::Closing : State::Idle;
    }

    // ClosePrompt's: a close was asked for. True when the window is to close now (nothing unsaved, even while a
    // question is up); otherwise the question is up.
    [[nodiscard]] bool CloseRequested() noexcept {
        state_ = unsaved_ ? State::Asking : State::Idle;
        return !unsaved_;
    }
    // ClosePrompt's: the answer that closes, taken once.
    [[nodiscard]] bool TakeClosing() noexcept {
        if (state_ != State::Closing) return false;
        state_ = State::Idle;
        return true;
    }

private:
    enum class State : std::uint8_t { Idle, Asking, Closing };
    bool unsaved_ = false;
    std::string message_ = "There are changes that are not saved.";
    State state_ = State::Idle;
};

} // namespace GYO::Plugins::ImguiToolWindow
