// SDL's log output function, writing through Base::Log (Log.hpp). SDL prints a failed assertion through its log before
// it asks what to do (SDL_PromptAssertion, SDL_assert.c:175), so assertions arrive here too and their handling is
// left to SDL.
#include "plugins/sdl/Log.hpp"

#include <SDL3/SDL_log.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "../../RepeatedMessages.hpp"
#include "engine/base/Log.hpp"

namespace GYO::Plugins::SDL {

namespace {

using Engine::Base::LogLevel;

std::string_view CategoryName(const int category) noexcept {
    switch (category) {
    case SDL_LOG_CATEGORY_APPLICATION: return "sdl.app";
    case SDL_LOG_CATEGORY_ERROR: return "sdl.error";
    case SDL_LOG_CATEGORY_ASSERT: return "sdl.assert";
    case SDL_LOG_CATEGORY_SYSTEM: return "sdl.system";
    case SDL_LOG_CATEGORY_AUDIO: return "sdl.audio";
    case SDL_LOG_CATEGORY_VIDEO: return "sdl.video";
    case SDL_LOG_CATEGORY_RENDER: return "sdl.render";
    case SDL_LOG_CATEGORY_INPUT: return "sdl.input";
    case SDL_LOG_CATEGORY_TEST: return "sdl.test";
    case SDL_LOG_CATEGORY_GPU: return "sdl.gpu";
    default: return "sdl";
    }
}

LogLevel LevelOf(const int category, const SDL_LogPriority priority) noexcept {
    // SDL prints a failed assertion as a warning; it is a program's error.
    if (category == SDL_LOG_CATEGORY_ASSERT) return LogLevel::Error;
    switch (priority) {
    case SDL_LOG_PRIORITY_CRITICAL:
    case SDL_LOG_PRIORITY_ERROR: return LogLevel::Error;
    case SDL_LOG_PRIORITY_WARN: return LogLevel::Warning;
    case SDL_LOG_PRIORITY_INFO: return LogLevel::Info;
    default: return LogLevel::Debug;
    }
}

// An assertion's text comes between blank lines, which would part it from its category.
std::string_view WithoutOuterNewlines(std::string_view text) noexcept {
    const std::size_t first = text.find_first_not_of("\r\n");
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of("\r\n") - first + 1);
}

// Only used inside Forward, and SDL holds its own lock while it calls that (SDL_LogOutputFunction, SDL_log.h), so no
// lock here. Never destroyed: a line may still come while the process ends.
RepeatedMessages& Repeated() {
    static RepeatedMessages& repeated = *new RepeatedMessages;
    return repeated;
}

void SDLCALL Forward(void*, const int sdlCategory, const SDL_LogPriority priority, const char* message) noexcept {
    const std::string_view category = CategoryName(sdlCategory);
    const LogLevel level = LevelOf(sdlCategory, priority);
    const std::string_view text = WithoutOuterNewlines(message);
    std::string counted;
    // Not the info lines: they are few, and how many there are is read from them (one per GPU device made). Not the
    // assertions: SDL's text already numbers them.
    if (level >= LogLevel::Warning && sdlCategory != SDL_LOG_CATEGORY_ASSERT) {
        try {
            const std::uint64_t times =
                Repeated().Count(std::string(category).append(ToString(level)).append(" ").append(text));
            if (!RepeatedMessages::WorthALine(times)) return;
            if (times > 1) counted.append(text).append(" (logged ").append(std::to_string(times)).append(" times so far)");
        } catch (...) {
            // No memory to count with: written as it came.
            counted.clear();
        }
    }
    Engine::Base::Log(level, category, counted.empty() ? text : std::string_view(counted));
}

} // namespace

void ForwardSDLLog() noexcept {
    SDL_LogOutputFunction current = nullptr;
    SDL_GetLogOutputFunction(&current, nullptr);
    if (current == SDL_GetDefaultLogOutputFunction()) SDL_SetLogOutputFunction(&Forward, nullptr);
}

} // namespace GYO::Plugins::SDL
