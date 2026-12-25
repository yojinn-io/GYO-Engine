// SDL's log through Base::Log (plugins/sdl/Log.hpp; docs/architecture/target/v2/sdl.zh-Hant.md, SDL's global state).
// The counts of repeated messages last as long as the process, so each case sends texts of its own.
#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_log.h>

#include <doctest/doctest.h>

#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "CapturedLog.hpp"
#include "plugins/sdl/Log.hpp"

namespace GYO::Plugins::SDL {

namespace {

using Engine::Base::LogLevel;
using Lines = std::vector<CapturedLog::Line>;

// SDL's own output replaced by the forwarding one, every level let through.
struct ForwardedLog {
    CapturedLog log;
    ForwardedLog() {
        SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr);
        ForwardSDLLog();
        SDL_SetLogPriorities(SDL_LOG_PRIORITY_TRACE);
    }
    ~ForwardedLog() { SDL_ResetLogPriorities(); }
};

void Send(const int category, const SDL_LogPriority priority, const std::string& text, const int times = 1) {
    for (int i = 0; i < times; ++i) SDL_LogMessage(category, priority, "%s", text.c_str());
}

} // namespace

TEST_CASE("log: SDL's levels, categories and text in the Engine's words") {
    ForwardedLog forwarded;
    const std::pair<SDL_LogPriority, LogLevel> levels[] = {
        {SDL_LOG_PRIORITY_TRACE, LogLevel::Debug}, {SDL_LOG_PRIORITY_VERBOSE, LogLevel::Debug},
        {SDL_LOG_PRIORITY_DEBUG, LogLevel::Debug}, {SDL_LOG_PRIORITY_INFO, LogLevel::Info},
        {SDL_LOG_PRIORITY_WARN, LogLevel::Warning}, {SDL_LOG_PRIORITY_ERROR, LogLevel::Error},
        {SDL_LOG_PRIORITY_CRITICAL, LogLevel::Error}};
    const std::pair<int, std::string> categories[] = {
        {SDL_LOG_CATEGORY_APPLICATION, "sdl.app"}, {SDL_LOG_CATEGORY_ERROR, "sdl.error"}, {SDL_LOG_CATEGORY_ASSERT, "sdl.assert"},
        {SDL_LOG_CATEGORY_SYSTEM, "sdl.system"}, {SDL_LOG_CATEGORY_AUDIO, "sdl.audio"}, {SDL_LOG_CATEGORY_VIDEO, "sdl.video"},
        {SDL_LOG_CATEGORY_RENDER, "sdl.render"}, {SDL_LOG_CATEGORY_INPUT, "sdl.input"}, {SDL_LOG_CATEGORY_TEST, "sdl.test"},
        {SDL_LOG_CATEGORY_GPU, "sdl.gpu"}, {SDL_LOG_CATEGORY_CUSTOM, "sdl"}};
    for (const auto& [category, name] : categories) {
        for (const auto& [priority, level] : levels) {
            const std::string text = "words " + std::to_string(priority);
            Send(category, priority, text);
            // A failed assertion is an error whatever level SDL gives it.
            const LogLevel expected = category == SDL_LOG_CATEGORY_ASSERT ? LogLevel::Error : level;
            CHECK_MESSAGE((forwarded.log.Take() == Lines{{expected, name, text}}), "[sdl-log-words] " << name << ", priority " << int{priority});
        }
    }
    Send(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO, "\n\n50% of\nthis\n\n");
    CHECK_MESSAGE((forwarded.log.Take() == Lines{{LogLevel::Info, "sdl.gpu", "50% of\nthis"}}), "[sdl-log-text] outer newlines only");
}

TEST_CASE("log: an output function somebody gave SDL stays, and forwarding twice writes once") {
    ForwardedLog forwarded;
    ForwardSDLLog();
    Send(SDL_LOG_CATEGORY_VIDEO, SDL_LOG_PRIORITY_ERROR, "asked twice");
    CHECK_MESSAGE(forwarded.log.Take().size() == 1, "[sdl-log-once] one line");
    int own = 0;
    SDL_SetLogOutputFunction([](void* count, int, SDL_LogPriority, const char*) { ++*static_cast<int*>(count); }, &own);
    ForwardSDLLog();
    Send(SDL_LOG_CATEGORY_VIDEO, SDL_LOG_PRIORITY_ERROR, "somebody else's");
    CHECK_MESSAGE((own == 1 && forwarded.log.Take().empty()), "[sdl-log-custom-kept] the other function still gets the lines");
    SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr);
}

TEST_CASE("log: a repeated warning is written the 1st, 10th, 100th... time") {
    ForwardedLog forwarded;
    constexpr int kGPU = SDL_LOG_CATEGORY_GPU;
    for (int i = 0; i < 1000; ++i) {
        Send(kGPU, SDL_LOG_PRIORITY_WARN, "each frame");
        if (i < 10) Send(kGPU, SDL_LOG_PRIORITY_WARN, "in between");
    }
    const auto line = [](const std::string& text) { return CapturedLog::Line{LogLevel::Warning, "sdl.gpu", text}; };
    CHECK_MESSAGE((forwarded.log.Take() == Lines{line("each frame"), line("in between"),
                                                line("each frame (logged 10 times so far)"), line("in between (logged 10 times so far)"),
                                                line("each frame (logged 100 times so far)"), line("each frame (logged 1000 times so far)")}),
                  "[sdl-log-repeats] each message counted for itself, the first one as it came");

    // The same text of another level or category is another message.
    Send(kGPU, SDL_LOG_PRIORITY_ERROR, "each frame");
    Send(SDL_LOG_CATEGORY_RENDER, SDL_LOG_PRIORITY_WARN, "each frame");
    CHECK_MESSAGE((forwarded.log.Take() == Lines{{LogLevel::Error, "sdl.gpu", "each frame"}, {LogLevel::Warning, "sdl.render", "each frame"}}),
                  "[sdl-log-same-text] a new level or category is written");

    Send(kGPU, SDL_LOG_PRIORITY_INFO, "a device made", 20);
    Send(SDL_LOG_CATEGORY_ASSERT, SDL_LOG_PRIORITY_WARN, "failed", 20);
    CHECK_MESSAGE(forwarded.log.Take().size() == 40, "[sdl-log-info-all] info lines and assertions are all written");
}

TEST_CASE("log: a message never seen before is written however many came before it") {
    ForwardedLog forwarded;
    constexpr int kMany = 3000; // more than the counts kept (RepeatedMessages::kMostMessages)
    for (int i = 0; i < kMany; ++i) Send(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_WARN, "object " + std::to_string(i));
    CHECK_MESSAGE(forwarded.log.Take().size() == kMany, "[sdl-log-new-written] every new message is written");
}

TEST_CASE("log: messages from two threads are counted together") {
    ForwardedLog forwarded;
    const auto send = [] { Send(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_WARN, "from two threads", 500); };
    std::thread other(send);
    send();
    other.join();
    CHECK_MESSAGE(forwarded.log.Take().size() == 4, "[sdl-log-threads] the 1st, 10th, 100th and 1000th");
}

// Its own CTest: it puts back SDL's own assertion handler, which this executable replaces before main
// (UnattendedAssertions.hpp). The hint answers in the place of a person, so no dialog opens.
TEST_CASE("log_assertion: a failed SDL assertion is in the log and its handling is SDL's" * doctest::skip()) {
    ForwardedLog forwarded;
    SDL_SetHint(SDL_HINT_ASSERT, "ignore");
    SDL_SetAssertionHandler(SDL_GetDefaultAssertionHandler(), nullptr);
    const bool holds = false;
    SDL_assert_always(holds && "gyo's own check");
    const Lines lines = forwarded.log.Take();
    REQUIRE_MESSAGE(lines.size() == 1, "[sdl-log-assert] one line, and the program went on as the hint said");
    CHECK_MESSAGE((lines[0].level == LogLevel::Error && lines[0].category == "sdl.assert"), "[sdl-log-assert] an error of sdl.assert");
    CHECK_MESSAGE(lines[0].text.find("gyo's own check") != std::string::npos, "[sdl-log-assert] names the condition: " << lines[0].text);
    CHECK_MESSAGE(SDL_GetAssertionHandler(nullptr) == SDL_GetDefaultAssertionHandler(), "[sdl-log-assert] the handler is SDL's");
}

// Printed, not captured: d3d12_judge_check.py reads the lines SDL's Direct3D 12 backend writes (SDL_gpu_d3d12.c) as a
// product on Windows prints them.
TEST_CASE("log_d3d12: twelve devices, a warning each frame and an error" * doctest::skip()) {
    ForwardSDLLog();
    SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO);
    Send(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO, "D3D12 Adapter: Microsoft Basic Render Driver", 12);
    Send(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO, "Validation layers enabled, expect debug level performance!", 12);
    Send(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_WARN, "D3D12 WARNING: The clear values do not match. [RESOURCE_MANIPULATION WARNING #821]", 100);
    Send(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_ERROR, "D3D12 ERROR: Signatures are incompatible. [STATE_CREATION ERROR #660]");
}

} // namespace GYO::Plugins::SDL
