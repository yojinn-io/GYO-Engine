#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Error.hpp"
#include "editor/foundation/GameProgram.hpp"

#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

// Playing a map from a place in it, in the game's own window (tools/editor/docs/game-contract.zh-Hant.md, section 4).
namespace editor {

struct PlayRequest final {
    std::string map;
    Three at{};     // the feet
    double yaw = 0; // the way one faces, 0: +Z
    std::optional<double> timeLeft{}; // the seconds left of the round's time limit; none: all of it
};
// answer: the file the game is to write its answer to.
[[nodiscard]] std::string WritePlayRequest(const PlayRequest& request, const std::string& answer);

struct PlayAnswer final {
    bool moved = false; // there was no room at the place: it began at one of the map's own
};
[[nodiscard]] Result<PlayAnswer> ParsePlayAnswer(std::string_view text);

// One game that is played, from bringing its content up to date to its end, on a thread of its own.
class Play final {
public:
    using Clock = std::chrono::steady_clock;
    // Finds the build to play; on that thread.
    using Build = std::function<Result<GameBuild>()>;

    Play(Build build, PlayRequest request, std::string workFolder);
    Play(const Play&) = delete;
    Play& operator=(const Play&) = delete;
    // Gives up, and waits for a game that is there: it writes what it prints to this program, and may end when nobody
    // reads it.
    ~Play();
    // One that is not there yet does not come any more.
    void GiveUp();

    // What happened since the last time.
    struct News final {
        std::optional<Error> notUpdated; // the content; the game comes with what it had
        std::optional<PlayAnswer> begun;
        // NotBuilt: there is no program to play. After it has begun: the game broke off.
        std::optional<Error> failed;
    };
    // To be called again and again until it is over.
    [[nodiscard]] News Hear(Clock::time_point now);
    [[nodiscard]] bool HasBegun() const noexcept { return hasBegun_; }
    // As Hear said last; one that was closed before it began is over without having begun.
    [[nodiscard]] bool IsOver() const noexcept { return isOver_; }

private:
    void Run(const Build& build, const PlayRequest& request, const std::string& workFolder);
    [[nodiscard]] Result<void> PlayToEnd(const Build& build, const PlayRequest& request, const std::string& question, const std::string& answer);

    [[nodiscard]] bool IsGivenUp();

    std::mutex mutex_; // of these
    bool isGivenUp_ = false;
    std::string answer_; // where it is looked for, while the game is there
    News news_;
    bool hasEnded_ = false;

    bool hasBegun_ = false;
    bool isOver_ = false;
    std::optional<Clock::time_point> looked_;
    std::thread thread_;
};

} // namespace editor
