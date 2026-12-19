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
namespace Adapter {
struct FileDialogLauncher;
}

class FileDialogs final {
public:
    // Over SDL's dialog functions.
    FileDialogs();
    // Over another launcher (a test's), which must outlive this.
    explicit FileDialogs(const Adapter::FileDialogLauncher& launcher);
    ~FileDialogs();
    FileDialogs(const FileDialogs&) = delete;
    FileDialogs& operator=(const FileDialogs&) = delete;

    // Hands the request to the OS over the window (on the main thread, as SDL asks). The answer comes through Take.
    void Show(Engine::Window::ShowFileDialog request, SDL::NativeWindow* window);
    // The answers that arrived since the last call, in the order they arrived, each stamped now.
    [[nodiscard]] std::vector<Engine::Window::FileDialogResult> Take(Engine::Time::TimePoint now);

private:
    const Adapter::FileDialogLauncher* launcher_;
    // The answers; shared with the requests SDL still holds, which outlive this when SDL answers late.
    std::shared_ptr<FileDialogMailbox> mailbox_;
};

} // namespace GYO::Plugins::SDLWindow
