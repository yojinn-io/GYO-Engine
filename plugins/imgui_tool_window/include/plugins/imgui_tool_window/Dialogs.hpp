#pragma once

// The tools' file dialog bookkeeping (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2,
// point 8): which request is open and whose its answer is. window's ShowFileDialog and FileDialogResult carry a tag;
// DialogTags (imgui_tool_window's Resource) hands out tags no other request of the World has, and each sender keeps a
// DialogBook of its own, which takes only the answer to its latest request. Two senders in one World (two panels,
// a tool and a plugin) never take each other's answers, and an answer to a request given up on is dropped.

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "engine/window/Window.hpp"

namespace GYO::Plugins::ImguiToolWindow {

// imgui_tool_window's Resource: the World's dialog tags, from 1, never twice.
class DialogTags final {
public:
    static constexpr bool kInSummary = false;

    [[nodiscard]] std::uint64_t Next() noexcept { return ++last_; }

private:
    std::uint64_t last_ = 0;
};

// The answer to a sender's latest request, with what it was asked for.
template <class Purpose>
struct DialogAnswer final {
    Purpose purpose;
    Engine::Window::FileDialogOutcome outcome = Engine::Window::FileDialogOutcome::Failed;
    // Chosen only: the chosen path, UTF-8.
    std::string path;
    // Failed only: the OS's text, may be empty.
    std::string error;
};

// One sender's requests. Purpose is the sender's own name for what the path is for.
template <class Purpose>
class DialogBook final {
public:
    // The request to send, under a new tag; the earlier request, if one is open, is given up on.
    [[nodiscard]] Engine::Window::ShowFileDialog Ask(DialogTags& tags, Purpose purpose,
                                                    Engine::Window::ShowFileDialog request) {
        request.tag = tags.Next();
        pending_ = Pending{request.tag, std::move(purpose)};
        return request;
    }

    // The answer, when it is to this book's open request; nullopt otherwise (another sender's, an earlier request's,
    // or one that came after StopWaiting). Chosen and Cancelled close the request. After Failed the book no longer
    // waits, but one more answer to the same tag is still taken: window's FileDialogResult may follow a failure with
    // the answer of a fallback dialog (sdl_window on Windows), and when none follows nothing waits for it.
    [[nodiscard]] std::optional<DialogAnswer<Purpose>> Take(const Engine::Window::FileDialogResult& result) {
        if (!pending_ || result.tag != pending_->tag) return std::nullopt;
        DialogAnswer<Purpose> answer{pending_->purpose, result.outcome, result.path, result.error};
        if (result.outcome == Engine::Window::FileDialogOutcome::Failed && !pending_->failed) {
            pending_->failed = true;
        } else {
            pending_.reset();
        }
        return answer;
    }

    // A request is open and has had no answer yet.
    [[nodiscard]] bool Waiting() const noexcept { return pending_.has_value() && !pending_->failed; }
    // Gives the open request up: its answer, when it comes, is dropped.
    void StopWaiting() noexcept { pending_.reset(); }

private:
    struct Pending final {
        std::uint64_t tag;
        Purpose purpose;
        bool failed = false;
    };
    std::optional<Pending> pending_;
};

} // namespace GYO::Plugins::ImguiToolWindow
