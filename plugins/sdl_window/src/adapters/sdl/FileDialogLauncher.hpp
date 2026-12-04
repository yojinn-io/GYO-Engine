#pragma once

// The one step of a file dialog a test replaces (as master's PathDialogLauncher,
// engine/platform/sdl/native/include/engine/platform/sdl/SdlPlatformNative.hpp:57-82): handing the prepared request to
// SDL. The real launcher calls SDL's function for the kind; a test's launcher keeps the arguments and calls
// callback(userdata, ...) when and on which thread it likes, also twice, as SDL may. Adapter only (SDL-1).

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_video.h>

#include "engine/window/Window.hpp"

#include "../../FileDialogs.hpp"

namespace GYO::Plugins::SDLWindow::Adapter {

// SDL's dialog callback, noexcept: nothing may cross SDL's or the OS's stack, and a callback without noexcept does not
// convert to this type.
using FileDialogCallback = void(SDLCALL*)(void* userdata, const char* const* files, int filter) noexcept;

struct FileDialogLauncher final {
    void (*show)(FileDialogCallback callback, void* userdata, SDL_Window* window, Engine::Window::FileDialogKind kind,
                 const SDL_DialogFileFilter* filters, int filterCount, const char* defaultLocation) noexcept;
};

// The launcher over SDL's own functions: one call of the kind's function, one file at most, the window, the filters
// (not for a folder) and the location.
[[nodiscard]] FileDialogLauncher SDLFileDialogLauncher() noexcept;

// FileDialogs::Show through a given launcher (Show is this with SDLFileDialogLauncher()).
void ShowFileDialogWith(FileDialogs& dialogs, Engine::Window::ShowFileDialog request, SDL_Window* window,
                        const FileDialogLauncher& launcher);

} // namespace GYO::Plugins::SDLWindow::Adapter
