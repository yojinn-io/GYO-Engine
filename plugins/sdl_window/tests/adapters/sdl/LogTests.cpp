// The window adapter has SDL's log written through Base::Log (plugins/sdl/Log.hpp). Its own CTest: another adapter
// started in the same process would do it too.
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_log.h>

#include <doctest/doctest.h>

#include "../../../src/WindowBackend.hpp"
#include "CapturedLog.hpp"

namespace GYO::Plugins::SDLWindow {

TEST_CASE("sdl_window_log: opening the window sends SDL's log to the Engine's") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    const auto backend = WindowBackend::Create({});
    REQUIRE(backend.has_value());
    SDL::CapturedLog log;
    SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "from the window adapter");
    CHECK_MESSAGE(log.Take().size() == 1, "[sdl-log-window] the line is in the Engine's log");
}

} // namespace GYO::Plugins::SDLWindow
