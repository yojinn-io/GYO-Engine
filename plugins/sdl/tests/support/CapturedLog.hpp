#pragma once

// The lines Base::Log receives while one of these lives, for the tests of SDL's log (plugins/sdl/Log.hpp). They go
// nowhere else meanwhile. One at a time. In GYO's words: no SDL type here (SDL-1).
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "engine/base/Log.hpp"

namespace GYO::Plugins::SDL {

class CapturedLog final {
public:
    struct Line {
        Engine::Base::LogLevel level;
        std::string category;
        std::string text;
        bool operator==(const Line&) const = default;
    };

    CapturedLog() {
        static_cast<void>(Take());
        previous_ = Engine::Base::SetLogHandler(&Write);
    }
    CapturedLog(const CapturedLog&) = delete;
    CapturedLog& operator=(const CapturedLog&) = delete;
    ~CapturedLog() { static_cast<void>(Engine::Base::SetLogHandler(previous_)); }

    // The lines since the last call.
    [[nodiscard]] std::vector<Line> Take() {
        const std::lock_guard lock(mutex_);
        return std::exchange(lines_, {});
    }

private:
    static void Write(const Engine::Base::LogMessage& message) noexcept {
        const std::lock_guard lock(mutex_);
        lines_.push_back({message.level, std::string(message.category), std::string(message.text)});
    }

    static inline std::mutex mutex_;
    static inline std::vector<Line> lines_;
    Engine::Base::LogHandler previous_ = nullptr;
};

} // namespace GYO::Plugins::SDL
