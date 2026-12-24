// The audio adapter has SDL's log written through Base::Log (plugins/sdl/Log.hpp). Its own CTest: another adapter
// started in the same process would do it too. It calls SDL, so it sits in adapters/sdl/ (SDL-1).
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_log.h>

#include <doctest/doctest.h>

#include "AudioDevice.hpp"
#include "CapturedLog.hpp"

namespace GYO::Plugins::SDLAudio {

TEST_CASE("log: opening the device sends SDL's log to the Engine's") {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    auto mixer = Engine::Audio::Mixer::Create({});
    REQUIRE(mixer.has_value());
    const auto device = AudioDevice::Open(*mixer, {});
    REQUIRE(device.has_value());
    SDL::CapturedLog log;
    SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "from the audio adapter");
    CHECK_MESSAGE(log.Take().size() == 1, "[sdl-log-audio] the line is in the Engine's log");
}

} // namespace GYO::Plugins::SDLAudio
