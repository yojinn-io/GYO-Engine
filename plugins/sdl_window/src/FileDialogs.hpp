#pragma once

// The OS's file dialogs (window's ShowFileDialog and FileDialogResult; tools-port declaration section 4.2, point 9),
// in GYO's words. Implemented in src/adapters/sdl/FileDialogs.cpp over SDL's dialog functions (SDL-1). SDL answers a
// request later, on any thread, maybe twice: an answer goes into a mailbox the requests share, and Take hands what
// arrived to the frame that writes the Messages. Which answer is a choice, a cancel or a failure is decided in the
// adapter, from what SDL handed back.

#include <memory>
#include <vector>

#include "engine/time/MonotonicClock.hpp"
#include "engine/window/Window.hpp"
#include "plugins/sdl/NativeWindow.hpp"

namespace GYO::Plugins::SDLWindow {

struct FileDialogMailbox;

class FileDialogs final {
public:
    FileDialogs();
    ~FileDialogs();
    FileDialogs(const FileDialogs&) = delete;
    FileDialogs& operator=(const FileDialogs&) = delete;

    // Hands the request to the OS over the window (on the main thread, as SDL asks). The answer comes through Take.
    void Show(Engine::Window::ShowFileDialog request, SDL::NativeWindow* window);
    // The answers that arrived since the last call, in the order they arrived, each stamped now.
    [[nodiscard]] std::vector<Engine::Window::FileDialogResult> Take(Engine::Time::TimePoint now);

    // The mailbox the adapter's requests answer into (they outlive this when SDL answers late).
    [[nodiscard]] const std::shared_ptr<FileDialogMailbox>& Mailbox() const noexcept { return mailbox_; }

private:
    std::shared_ptr<FileDialogMailbox> mailbox_;
};

} // namespace GYO::Plugins::SDLWindow
