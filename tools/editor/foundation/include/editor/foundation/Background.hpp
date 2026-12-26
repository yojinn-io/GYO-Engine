#pragma once

#include "editor/foundation/Error.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <system_error>
#include <thread>
#include <utility>

namespace editor {

// Work on a thread of its own, for asking the game's program. The program cannot be stopped, so nothing waits for it:
// past the limit the answer is TimedOut and a later one is dropped, and destroying this leaves the program to end by
// itself.
template <class T>
class Background final {
public:
    using Clock = std::chrono::steady_clock;

    Background(std::function<Result<T>()> work, const Clock::duration limit, const Clock::time_point now)
        : shared_(std::make_shared<Shared>()), until_(now + limit) {
        try {
            std::thread([to = shared_, work = std::move(work)] { to->Put(work()); }).detach();
        } catch (const std::system_error& error) {
            shared_->Put(GYO::Engine::Base::Err(Error::Make(ErrorCode::ProgramFailed, "no thread to ask the game on", error.what())));
        }
    }
    Background(const Background&) = delete;
    Background& operator=(const Background&) = delete;
    Background(Background&&) noexcept = default;
    Background& operator=(Background&&) noexcept = default;

    // None while it runs; the answer once, and none after it.
    [[nodiscard]] std::optional<Result<T>> Poll(const Clock::time_point now) {
        if (told_) return std::nullopt;
        std::optional<Result<T>> answer;
        {
            const std::scoped_lock lock(shared_->mutex);
            answer.swap(shared_->answer);
        }
        if (!answer && now >= until_) {
            answer.emplace(GYO::Engine::Base::Err(Error::Make(ErrorCode::TimedOut, "the game's program did not answer in time")));
        }
        told_ = answer.has_value();
        return answer;
    }

    // Whether the work still goes on, also after its time: a program that hangs is not to be started again and again.
    [[nodiscard]] bool Running() const {
        const std::scoped_lock lock(shared_->mutex);
        return !shared_->ended;
    }

private:
    struct Shared final {
        std::mutex mutex;
        bool ended = false;
        std::optional<Result<T>> answer;

        void Put(Result<T> value) {
            const std::scoped_lock lock(mutex);
            ended = true;
            answer.emplace(std::move(value));
        }
    };
    std::shared_ptr<Shared> shared_;
    Clock::time_point until_;
    bool told_ = false;
};

} // namespace editor
