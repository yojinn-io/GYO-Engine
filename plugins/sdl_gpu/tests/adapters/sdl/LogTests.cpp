// The GPU adapter has SDL's log written through Base::Log (plugins/sdl/Log.hpp), and a device asked to validate shows
// the validation's warnings and info lines, which SDL hides by default. A GPU device, no window (label gpu).
#include <SDL3/SDL_log.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

#include "CapturedLog.hpp"
#include "GPUDevice.hpp"

namespace GYO::Plugins::SDLGPU {

namespace {

// Makes a device while SDL's log shows the GPU's lines from this level up; the level afterwards.
SDL_LogPriority LevelAfterCreate(const SDL_LogPriority before, const bool validation) {
    SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, before);
    const auto device = GPUDevice::Create(nullptr, validation);
    const SDL_LogPriority after = SDL_GetLogPriority(SDL_LOG_CATEGORY_GPU);
    SDL_ResetLogPriorities(); // process-wide: the other cases start from SDL's own levels
    REQUIRE_MESSAGE(device.has_value(), (device ? std::string() : device.error().detail));
    return after;
}

} // namespace

TEST_CASE("sdl_gpu log: a device asked to validate writes SDL's info lines to the Engine's log") {
    SDL::CapturedLog log;
    CHECK(LevelAfterCreate(SDL_LOG_PRIORITY_ERROR, true) == SDL_LOG_PRIORITY_INFO);
    const auto lines = log.Take();
    CHECK_MESSAGE(std::ranges::any_of(lines, [](const auto& line) {
                      return line.category == "sdl.gpu" && line.level == Engine::Base::LogLevel::Info;
                  }), "[sdl-log-gpu] SDL's info lines about the device, " << lines.size() << " lines");
}

TEST_CASE("sdl_gpu log: SDL's level is only ever widened, and only for the validation") {
    CHECK_MESSAGE(LevelAfterCreate(SDL_LOG_PRIORITY_DEBUG, true) == SDL_LOG_PRIORITY_DEBUG, "[sdl-log-wider-kept] a wider level stays");
    CHECK_MESSAGE(LevelAfterCreate(SDL_LOG_PRIORITY_ERROR, false) == SDL_LOG_PRIORITY_ERROR, "[sdl-log-not-asked] no validation, no change");
}

} // namespace GYO::Plugins::SDLGPU
